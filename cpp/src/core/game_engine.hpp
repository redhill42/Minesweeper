#pragma once

#include "board.hpp"
#include "board_data.hpp"
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <deque>
#include <QColor>
#include <utility>

namespace minesweeper {

class GameEngine : public Board, public BoardData {
public:
    GameEngine();
    GameEngine(int rows, int cols, int mines);

    // Board queries
    int rows() const override;
    int cols() const override;
    int mines() const override;
    bool started() const override;
    bool stopped() const override;
    bool boomed() const override;
    bool success() const override;
    int remaining() const override;
    int minesRemaining() const override;
    double timeUsed() const override;

    // Board mutations
    void reset(int rows, int cols, int mines) override;
    void restart(bool keep) override;
    Cell click(int row, int col, bool cheat) override;
    Cell randomClick(bool cheat) override;
    Cell mark(int row, int col) override;
    bool solve(bool greedy, bool clickOnly, std::vector<Cell>* solved) override;
    void setListener(Listener listener) override;

    // BoardData
    std::vector<std::vector<int>> getField() const override;
    std::vector<std::pair<QColor, std::vector<Cell>>> getColorMap() const override;

    // Display grid (character codes)
    std::vector<std::vector<int>> show() const;

private:
    // ── Grid dimensions ──────────────────────────────
    int rows_ = 16;
    int cols_ = 16;
    int totalMines_ = 40;

    // ── Internal cell state (all 0-based) ─────────────
    std::vector<std::vector<bool>> mineMap_;
    std::vector<std::vector<bool>> clicked_;
    std::vector<std::vector<bool>> flagged_;
    std::vector<std::vector<int>>  neighborCount_;

    // ── Game lifecycle ────────────────────────────────
    bool started_      = false;
    bool boomed_       = false;
    long long startTimeMillis_ = 0;
    long long stopTimeMillis_  = 0;
    int  remainingSafe_ = 0;

    // ── Observer ──────────────────────────────────────
    Listener listener_;
    int  notifyDepth_ = 0;
    bool dirty_       = false;

    // ── Internal helpers ──────────────────────────────
    enum class CellState { UNCLICKED, REVEALED, FLAGGED };
    CellState cellState(int r, int c) const;
    int countFlags() const;
    int freeNeighborCount(int r, int c) const;
    int markRemains(int r, int c) const;
    std::vector<Cell> neighborCoords(int r, int c) const;

    // ── Click internals ───────────────────────────────
    void placeMines(int excludeR, int excludeC);
    Cell clickUnclicked(int r, int c);
    Cell reveal(int r, int c);
    Cell chord(int r, int c);

    // ── Random-click heuristics ──────────────────────
    bool hasMarkRemainsOneNeighbor(int r, int c) const;
    bool hasUncertainNeighbor(int r, int c) const;

    // ── Batch notification ───────────────────────────
    void notifyListeners();
    void withBatch(std::function<void()> action);
    Cell withBatchReturn(std::function<Cell()> action);

    // ── Solver ─────────────────────────────────────────
    std::unordered_map<Cell, int> solveForCell(int r, int c, bool clickOnly, int globalMines) const;
    std::unordered_map<Cell, int> solveGlobal(bool clickOnly) const;
    std::unordered_map<Cell, int> solveConstraint(
        const std::vector<Cell>& seedVars, int globalMines, bool clickOnly) const;
    bool applySolveResult(const std::unordered_map<Cell, int>& result,
                          bool clickOnly, bool noAction, std::vector<Cell>* solvedOut);

    // ── Solver data classes ────────────────────────────
    struct Equation {
        std::vector<Cell> vars;  // cells this equation constrains
        int target;
    };

    struct CompEquation {
        std::vector<int> varIndices;
        int target;
    };

    bool validAssignment(const std::vector<CompEquation>& eqs, uint64_t mask, int globalMines) const;
};

} // namespace minesweeper
