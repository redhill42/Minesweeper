#include "game_engine.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <random>
#include <stdexcept>

namespace minesweeper {

// ── Helper: bit operations on Cell ────────────────────────────────
// (Cell::pack/unpack are in cell.hpp, but we also need inline pack for
//  the solver's internal maps; Cell already provides pack())

// ── Construction ──────────────────────────────────────────────────

GameEngine::GameEngine() {
    reset(16, 16, 40);
}

GameEngine::GameEngine(int rows, int cols, int mines) {
    reset(rows, cols, mines);
}

// ── Board: queries ────────────────────────────────────────────────

int  GameEngine::rows() const            { return rows_; }
int  GameEngine::cols() const            { return cols_; }
int  GameEngine::mines() const           { return totalMines_; }
bool GameEngine::started() const         { return started_; }
bool GameEngine::stopped() const         { return boomed_ || success(); }
bool GameEngine::boomed() const          { return boomed_; }
bool GameEngine::success() const         { return remaining() == 0 && !boomed_; }

int GameEngine::remaining() const {
    return remainingSafe_;
}

int GameEngine::minesRemaining() const {
    return totalMines_ - countFlags();
}

double GameEngine::timeUsed() const {
    if (!started_) return 0.0;
    long long end = (stopTimeMillis_ != 0)
        ? stopTimeMillis_
        : std::chrono::duration_cast<std::chrono::milliseconds>(
              std::chrono::system_clock::now().time_since_epoch()).count();
    return std::max(0.0, (end - startTimeMillis_) / 1000.0);
}

// ── Board: mutations ──────────────────────────────────────────────

void GameEngine::reset(int rows, int cols, int mines) {
    rows_ = rows;
    cols_ = cols;
    totalMines_ = std::min(mines, rows * cols - 9);

    mineMap_.assign(rows_, std::vector<bool>(cols_, false));
    clicked_.assign(rows_, std::vector<bool>(cols_, false));
    flagged_.assign(rows_, std::vector<bool>(cols_, false));
    neighborCount_.assign(rows_, std::vector<int>(cols_, 0));

    started_        = false;
    boomed_         = false;
    startTimeMillis_ = 0;
    stopTimeMillis_  = 0;
    remainingSafe_  = rows_ * cols_ - totalMines_;
    notifyDepth_    = 0;
    dirty_          = false;

    notifyListeners();
}

void GameEngine::restart(bool keep) {
    if (!keep) {
        reset(rows_, cols_, totalMines_);
    } else {
        mineMap_.assign(rows_, std::vector<bool>(cols_, false));
        for (int r = 0; r < rows_; r++) {
            std::fill(clicked_[r].begin(), clicked_[r].end(), false);
            std::fill(flagged_[r].begin(), flagged_[r].end(), false);
        }
        started_         = false;
        boomed_          = false;
        startTimeMillis_  = 0;
        stopTimeMillis_   = 0;
        remainingSafe_   = rows_ * cols_ - totalMines_;
        notifyDepth_     = 0;
        dirty_           = false;
        notifyListeners();
    }
}

void GameEngine::setListener(Listener listener) {
    listener_ = std::move(listener);
}

// ── BoardData ─────────────────────────────────────────────────────

std::vector<std::vector<int>> GameEngine::getField() const {
    return show();
}

std::vector<std::pair<QColor, std::vector<Cell>>> GameEngine::getColorMap() const {
    return {};
}

// ── Display ───────────────────────────────────────────────────────

std::vector<std::vector<int>> GameEngine::show() const {
    std::vector<std::vector<int>> display(rows_, std::vector<int>(cols_));
    bool stopped = this->stopped();
    bool won     = success();

    for (int r = 0; r < rows_; r++) {
        for (int c = 0; c < cols_; c++) {
            if (clicked_[r][c]) {
                if (mineMap_[r][c]) {
                    display[r][c] = 'X';
                } else {
                    display[r][c] = '0' + neighborCount_[r][c];
                }
            } else if (flagged_[r][c]) {
                if (mineMap_[r][c] || !stopped) {
                    display[r][c] = 'm';
                } else {
                    display[r][c] = 'w';
                }
            } else if (mineMap_[r][c]) {
                if (boomed_) {
                    display[r][c] = 'x';
                } else if (won) {
                    display[r][c] = 'm';
                } else {
                    display[r][c] = ' ';
                }
            } else {
                display[r][c] = ' ';
            }
        }
    }
    return display;
}

// ── Player actions ────────────────────────────────────────────────

Cell GameEngine::click(int row, int col, bool cheat) {
    if (row < 0 || row >= rows_ || col < 0 || col >= cols_) return Cell(-1, -1);
    if (boomed_ || success()) return Cell(-1, -1);

    Cell result(-1, -1);
    withBatch([&]() {
        if (cheat && flagged_[row][col]) {
            if (mineMap_[row][col]) {
                boomed_ = true;
                dirty_ = true;
                stopTimeMillis_ = std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::system_clock::now().time_since_epoch()).count();
            }
            result = Cell(row, col);
            return;
        }

        switch (cellState(row, col)) {
            case CellState::UNCLICKED:
                result = clickUnclicked(row, col);
                break;
            case CellState::REVEALED:
                result = chord(row, col);
                break;
            default:
                break;
        }
    });
    return result;
}

Cell GameEngine::mark(int row, int col) {
    if (row < 0 || row >= rows_ || col < 0 || col >= cols_) return Cell(-1, -1);
    if (boomed_ || success() || clicked_[row][col]) return Cell(-1, -1);

    Cell result(-1, -1);
    withBatch([&]() {
        flagged_[row][col] = !flagged_[row][col];
        dirty_ = true;
        result = Cell(row, col);
    });
    return result;
}

Cell GameEngine::randomClick(bool cheat) {
    if (boomed_ || success()) return Cell(-1, -1);

    static std::mt19937 rng(std::random_device{}());

    std::vector<Cell> choices;
    std::vector<Cell> preferred;

    for (int r = 0; r < rows_; r++) {
        for (int c = 0; c < cols_; c++) {
            if (clicked_[r][c] || flagged_[r][c]) continue;
            if (cheat && mineMap_[r][c]) continue;

            choices.emplace_back(r, c);

            if (cheat) {
                if (hasMarkRemainsOneNeighbor(r, c)) {
                    preferred.emplace_back(r, c);
                }
            } else {
                if (hasUncertainNeighbor(r, c)) {
                    preferred.emplace_back(r, c);
                }
            }
        }
    }

    if (choices.empty()) return Cell(-1, -1);

    Cell pick;
    if (!preferred.empty()) {
        std::uniform_int_distribution<size_t> dist(0, preferred.size() - 1);
        pick = preferred[dist(rng)];
    } else {
        std::uniform_int_distribution<size_t> dist(0, choices.size() - 1);
        pick = choices[dist(rng)];
    }

    return click(pick.row, pick.col, false);
}

// ── Solver ────────────────────────────────────────────────────────

bool GameEngine::solve(bool greedy, bool clickOnly, std::vector<Cell>* solved) {
    if (boomed_ || success()) return false;

    bool noAction = (solved != nullptr);
    bool anyAction = false;

    if (greedy) {
        std::unordered_map<Cell, int> accumulated;

        for (int r = 0; r < rows_; r++) {
            for (int c = 0; c < cols_; c++) {
                if (!clicked_[r][c]) continue;
                auto result = solveForCell(r, c, clickOnly, -1);
                accumulated.insert(result.begin(), result.end());
            }
        }

        if (!accumulated.empty()) {
            anyAction = applySolveResult(accumulated, clickOnly, noAction, solved);
        }
    } else {
        for (int r = 0; r < rows_; r++) {
            for (int c = 0; c < cols_; c++) {
                if (!clicked_[r][c]) continue;
                auto result = solveForCell(r, c, clickOnly, -1);
                if (!result.empty()) {
                    anyAction = applySolveResult(result, clickOnly, noAction, solved);
                    break;
                }
            }
            if (anyAction) break;
        }
    }

    // Fallback: global constraint when few mines remain
    if (!anyAction && minesRemaining() < 5 && minesRemaining() >= 0) {
        auto globalResult = solveGlobal(clickOnly);
        if (!globalResult.empty()) {
            anyAction = applySolveResult(globalResult, clickOnly, noAction, solved);
        }
    }

    // In collect mode, notify listeners so the board repaints with highlights
    if (anyAction && noAction) {
        notifyListeners();
    }

    return anyAction;
}

// ── Internal helpers ──────────────────────────────────────────────

GameEngine::CellState GameEngine::cellState(int r, int c) const {
    if (clicked_[r][c])  return CellState::REVEALED;
    if (flagged_[r][c])  return CellState::FLAGGED;
    return CellState::UNCLICKED;
}

int GameEngine::countFlags() const {
    int cnt = 0;
    for (int r = 0; r < rows_; r++)
        for (int c = 0; c < cols_; c++)
            if (flagged_[r][c]) cnt++;
    return cnt;
}

int GameEngine::freeNeighborCount(int r, int c) const {
    int cnt = 0;
    for (const auto& n : neighborCoords(r, c))
        if (!clicked_[n.row][n.col] && !flagged_[n.row][n.col]) cnt++;
    return cnt;
}

int GameEngine::markRemains(int r, int c) const {
    if (!clicked_[r][c]) return -1;
    int val = neighborCount_[r][c];
    int flaggedCnt = 0;
    for (const auto& n : neighborCoords(r, c))
        if (flagged_[n.row][n.col]) flaggedCnt++;
    return val - flaggedCnt;
}

std::vector<Cell> GameEngine::neighborCoords(int r, int c) const {
    std::vector<Cell> result;
    result.reserve(8);
    for (int dr = -1; dr <= 1; dr++) {
        for (int dc = -1; dc <= 1; dc++) {
            if (dr == 0 && dc == 0) continue;
            int nr = r + dr, nc = c + dc;
            if (nr >= 0 && nr < rows_ && nc >= 0 && nc < cols_)
                result.emplace_back(nr, nc);
        }
    }
    return result;
}

// ── Click internals ───────────────────────────────────────────────

void GameEngine::placeMines(int excludeR, int excludeC) {
    static std::mt19937 rng(std::random_device{}());

    // Collect all cells except the clicked cell and its neighbors
    std::vector<Cell> candidates;
    for (int r = 0; r < rows_; r++) {
        for (int c = 0; c < cols_; c++) {
            if (r == excludeR && c == excludeC) continue;
            if (std::abs(r - excludeR) <= 1 && std::abs(c - excludeC) <= 1) continue;
            candidates.emplace_back(r, c);
        }
    }

    std::shuffle(candidates.begin(), candidates.end(), rng);
    int placed = 0;
    for (const auto& pos : candidates) {
        if (placed >= totalMines_) break;
        mineMap_[pos.row][pos.col] = true;
        placed++;
    }

    // If not enough candidates (very small board), fill remaining in safe zone
    if (placed < totalMines_) {
        std::vector<Cell> safeZone;
        for (int dr = -1; dr <= 1; dr++) {
            for (int dc = -1; dc <= 1; dc++) {
                int nr = excludeR + dr, nc = excludeC + dc;
                if (nr >= 0 && nr < rows_ && nc >= 0 && nc < cols_
                        && !(nr == excludeR && nc == excludeC))
                    if (!mineMap_[nr][nc]) safeZone.emplace_back(nr, nc);
            }
        }
        std::shuffle(safeZone.begin(), safeZone.end(), rng);
        for (const auto& pos : safeZone) {
            if (placed >= totalMines_) break;
            mineMap_[pos.row][pos.col] = true;
            placed++;
        }
    }

    // Compute neighbor counts
    for (int r = 0; r < rows_; r++) {
        for (int c = 0; c < cols_; c++) {
            if (mineMap_[r][c]) continue;
            int cnt = 0;
            for (const auto& n : neighborCoords(r, c))
                if (mineMap_[n.row][n.col]) cnt++;
            neighborCount_[r][c] = cnt;
        }
    }
}

Cell GameEngine::clickUnclicked(int r, int c) {
    if (!started_) {
        started_ = true;
        startTimeMillis_ = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        placeMines(r, c);
    }
    return reveal(r, c);
}

Cell GameEngine::reveal(int r, int c) {
    if (clicked_[r][c] || flagged_[r][c]) return Cell(r, c);

    clicked_[r][c] = true;
    dirty_ = true;

    if (mineMap_[r][c]) {
        boomed_ = true;
        stopTimeMillis_ = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        return Cell(r, c);
    }

    remainingSafe_--;

    // Flood-fill: if neighbor count is 0, cascade to neighbors
    if (neighborCount_[r][c] == 0) {
        for (const auto& n : neighborCoords(r, c)) {
            if (!clicked_[n.row][n.col] && !flagged_[n.row][n.col]) {
                reveal(n.row, n.col);
            }
        }
    }
    return Cell(r, c);
}

Cell GameEngine::chord(int r, int c) {
    if (markRemains(r, c) != 0) return Cell(r, c);

    // All mines around this cell are flagged — click remaining free neighbors
    for (const auto& n : neighborCoords(r, c)) {
        if (!clicked_[n.row][n.col] && !flagged_[n.row][n.col]) {
            reveal(n.row, n.col);
        }
    }
    return Cell(r, c);
}

// ── Random-click heuristics ───────────────────────────────────────

bool GameEngine::hasMarkRemainsOneNeighbor(int r, int c) const {
    for (const auto& n : neighborCoords(r, c)) {
        if (clicked_[n.row][n.col] && markRemains(n.row, n.col) == 1
                && freeNeighborCount(n.row, n.col) == 2) {
            return true;
        }
    }
    return false;
}

bool GameEngine::hasUncertainNeighbor(int r, int c) const {
    for (const auto& n : neighborCoords(r, c)) {
        if (clicked_[n.row][n.col]
                && markRemains(n.row, n.col) != freeNeighborCount(n.row, n.col)) {
            return true;
        }
    }
    return false;
}

// ── Batch notification ────────────────────────────────────────────

void GameEngine::notifyListeners() {
    if (listener_) listener_();
}

void GameEngine::withBatch(std::function<void()> action) {
    notifyDepth_++;
    try {
        action();
        if (stopTimeMillis_ == 0 && (boomed_ || success())) {
            stopTimeMillis_ = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();
        }
    } catch (...) {
        if (--notifyDepth_ == 0 && dirty_) {
            dirty_ = false;
            notifyListeners();
        }
        throw;
    }
    if (--notifyDepth_ == 0 && dirty_) {
        dirty_ = false;
        notifyListeners();
    }
}

// ═══════════════════════════════════════════════════════════════════
//  CONSTRAINT SOLVER
// ═══════════════════════════════════════════════════════════════════

std::unordered_map<Cell, int> GameEngine::solveForCell(
        int r, int c, bool clickOnly, int globalMines) const {
    // Collect free neighbors of this cell
    std::vector<Cell> freeNeighbors;
    for (const auto& n : neighborCoords(r, c)) {
        if (!clicked_[n.row][n.col] && !flagged_[n.row][n.col]) {
            freeNeighbors.push_back(n);
        }
    }

    if (freeNeighbors.empty()) return {};

    // Fast priori checks
    int mr = markRemains(r, c);
    std::unordered_map<Cell, int> priori;

    if (mr == 0) {
        for (const auto& n : freeNeighbors) priori[n] = 0;
        return priori;
    }
    if (mr == static_cast<int>(freeNeighbors.size()) && !clickOnly) {
        for (const auto& n : freeNeighbors) priori[n] = 1;
        return priori;
    }

    return solveConstraint(freeNeighbors, globalMines, clickOnly);
}

std::unordered_map<Cell, int> GameEngine::solveGlobal(bool clickOnly) const {
    std::vector<Cell> allFree;
    for (int r = 0; r < rows_; r++)
        for (int c = 0; c < cols_; c++)
            if (!clicked_[r][c] && !flagged_[r][c])
                allFree.emplace_back(r, c);

    if (allFree.empty()) return {};
    return solveConstraint(allFree, minesRemaining(), clickOnly);
}

std::unordered_map<Cell, int> GameEngine::solveConstraint(
        const std::vector<Cell>& seedVars, int globalMines, bool clickOnly) const {
    std::unordered_set<Cell> seedSet(seedVars.begin(), seedVars.end());

    // ── Step 1: Find "involved" clicked cells ──
    std::unordered_set<Cell> involvedSet;
    for (int r = 0; r < rows_; r++) {
        for (int c = 0; c < cols_; c++) {
            if (!clicked_[r][c]) continue;
            int mr = markRemains(r, c);
            if (mr < 0) continue;
            for (const auto& n : neighborCoords(r, c)) {
                if (!clicked_[n.row][n.col] && !flagged_[n.row][n.col]) {
                    if (seedSet.count(n)) {
                        involvedSet.emplace(r, c);
                        break;
                    }
                }
            }
        }
    }

    if (involvedSet.empty()) return {};

    // ── Step 2: Build full variable set ──
    std::unordered_set<Cell> allVarSet(seedSet);
    for (const auto& pos : involvedSet) {
        int r = pos.row, c = pos.col;
        for (const auto& n : neighborCoords(r, c)) {
            if (!clicked_[n.row][n.col] && !flagged_[n.row][n.col]) {
                allVarSet.insert(n);
            }
        }
    }

    // ── Step 3: Build complete equations ──
    std::vector<Equation> equations;
    for (const auto& pos : involvedSet) {
        int r = pos.row, c = pos.col;
        int mr = markRemains(r, c);
        Equation eq;
        eq.target = mr;
        for (const auto& n : neighborCoords(r, c)) {
            if (!clicked_[n.row][n.col] && !flagged_[n.row][n.col]) {
                eq.vars.push_back(n);
            }
        }
        if (!eq.vars.empty()) {
            equations.push_back(std::move(eq));
        }
    }

    if (equations.empty()) return {};

    // ── Decompose into connected components ──
    std::vector<Cell> allVars(allVarSet.begin(), allVarSet.end());
    int n = static_cast<int>(allVars.size());

    // Map var → index, var → set of equation indices
    std::unordered_map<Cell, int> varIndex;
    for (int i = 0; i < n; i++) varIndex[allVars[i]] = i;

    std::vector<std::unordered_set<int>> varToEqs(n);
    for (int ei = 0; ei < static_cast<int>(equations.size()); ei++) {
        for (const auto& v : equations[ei].vars) {
            auto it = varIndex.find(v);
            if (it != varIndex.end()) varToEqs[it->second].insert(ei);
        }
    }

    // Find components via BFS on variable graph
    std::vector<bool> visited(n, false);
    std::unordered_map<Cell, int> result;
    const int MAX_COMPONENT_SIZE = 24;

    for (int start = 0; start < n; start++) {
        if (visited[start]) continue;

        // BFS to find component
        std::unordered_set<int> compVars;
        std::unordered_set<int> compEqs;
        std::deque<int> queue;
        queue.push_back(start);
        visited[start] = true;

        while (!queue.empty()) {
            int vi = queue.front(); queue.pop_front();
            compVars.insert(vi);
            for (int ei : varToEqs[vi]) {
                if (compEqs.insert(ei).second) {
                    for (const auto& v : equations[ei].vars) {
                        auto it = varIndex.find(v);
                        if (it != varIndex.end()) {
                            int ni = it->second;
                            if (!visited[ni]) {
                                visited[ni] = true;
                                queue.push_back(ni);
                            }
                        }
                    }
                }
            }
        }

        if (static_cast<int>(compVars.size()) > MAX_COMPONENT_SIZE) continue;

        // Build component variable list and equation list
        std::vector<Cell> compVarList;
        std::unordered_map<Cell, int> compVarIdx;
        int ci = 0;
        for (int vi : compVars) {
            compVarList.push_back(allVars[vi]);
            compVarIdx[allVars[vi]] = ci++;
        }

        std::vector<CompEquation> compEqList;
        int usedGlobalMines = -1;
        for (int ei : compEqs) {
            const auto& eq = equations[ei];
            CompEquation ceq;
            ceq.target = eq.target;
            for (const auto& v : eq.vars) {
                auto it = compVarIdx.find(v);
                if (it != compVarIdx.end()) ceq.varIndices.push_back(it->second);
            }
            if (!ceq.varIndices.empty()) {
                compEqList.push_back(std::move(ceq));
            }
        }

        // Check if global constraint should be added to this component
        if (globalMines >= 0 && static_cast<int>(compVars.size()) == n) {
            usedGlobalMines = globalMines;
        }

        if (compEqList.empty()) continue;

        // ── Backtracking enumeration ──
        int m = static_cast<int>(compVarList.size());
        // possible[i]: bit 0 set = can be 0, bit 1 set = can be 1
        std::vector<int> possible(m, 0);

        uint64_t maxMask = (m < 63) ? (1ULL << m) : UINT64_MAX;
        for (uint64_t mask = 0; mask < maxMask; mask++) {
            if (!validAssignment(compEqList, mask, usedGlobalMines)) continue;

            for (int i = 0; i < m; i++) {
                if (((mask >> i) & 1) != 0) {
                    possible[i] |= 2; // can be 1
                } else {
                    possible[i] |= 1; // can be 0
                }
            }
        }

        // ── Unify ──
        for (int i = 0; i < m; i++) {
            if (possible[i] == 1) {
                result[compVarList[i]] = 0;
            } else if (possible[i] == 2 && !clickOnly) {
                result[compVarList[i]] = 1;
            }
        }
    }

    return result;
}

bool GameEngine::validAssignment(const std::vector<CompEquation>& eqs,
                                  uint64_t mask, int globalMines) const {
    for (const auto& eq : eqs) {
        int sum = 0;
        for (int idx : eq.varIndices) {
            sum += static_cast<int>((mask >> idx) & 1);
        }
        if (sum != eq.target) return false;
    }
    if (globalMines >= 0) {
        int total = __builtin_popcountll(mask);
        if (total != globalMines) return false;
    }
    return true;
}

bool GameEngine::applySolveResult(const std::unordered_map<Cell, int>& result,
                                   bool clickOnly, bool noAction,
                                   std::vector<Cell>* solvedOut) {
    if (result.empty()) return false;

    if (noAction) {
        // Collect mode: add cells to the solved list
        for (const auto& e : result) {
            if (clickOnly && e.second != 0) continue;
            solvedOut->push_back(e.first);
        }
        return !solvedOut->empty();
    } else {
        // Apply mode: execute clicks/marks, wrapped in batch
        bool acted = false;
        withBatch([&]() {
            for (const auto& e : result) {
                int r = e.first.row, c = e.first.col;
                if (e.second == 0) {
                    if (!clicked_[r][c] && !flagged_[r][c]) {
                        clickUnclicked(r, c);
                        acted = true;
                        if (boomed_) break;
                    }
                } else if (!clickOnly) {
                    if (!flagged_[r][c] && !clicked_[r][c]) {
                        flagged_[r][c] = true;
                        dirty_ = true;
                        acted = true;
                    }
                }
            }
        });
        return acted;
    }
}

} // namespace minesweeper
