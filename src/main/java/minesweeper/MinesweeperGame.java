package minesweeper;

import java.awt.Color;
import java.util.*;

/**
 * Pure-Java Minesweeper game engine implementing {@link Board} and {@link BoardData}.
 *
 * <p>Ports the Wolfram Language game logic from {@code Minesweeper.m}:
 * <ul>
 *   <li>Mine placement on first click (excluding the clicked cell and its neighbors)</li>
 *   <li>Cascading flood-fill reveal</li>
 *   <li>Right-click flag toggling</li>
 *   <li>Chord (double-click) on revealed numbered cells</li>
 *   <li>Constraint-based solver via connected-component decomposition and backtracking</li>
 * </ul>
 */
public class MinesweeperGame implements Board, BoardData {

    // ── Grid dimensions & mine count ──────────────────────────────
    private int rows;
    private int cols;
    private int totalMines;

    // ── Internal cell state (all 0-based) ─────────────────────────
    private boolean[][] mineMap;       // true = cell contains a mine
    private boolean[][] clicked;       // true = cell has been revealed
    private boolean[][] flagged;       // true = cell is flagged by player
    private int[][]     neighborCount; // 0–8 = adjacent mine count (valid for all cells after mine placement)

    // ── Game lifecycle ────────────────────────────────────────────
    private boolean started;
    private boolean boomed;
    private long    startTimeMillis;   // System.currentTimeMillis when first click happens
    private long    stopTimeMillis;    // set when game ends (boom or success)
    private boolean minesPlaced;       // true after first click places mines
    private int     remainingSafe;     // count of safe cells not yet revealed

    // ── Observer machinery ────────────────────────────────────────
    private final List<BoardListener> listeners = new ArrayList<>();
    private int     notifyDepth;       // > 0 → inside batch; notify deferred until 0
    private boolean dirty;             // true if state changed inside current batch

    // ── Solver colour overlay (exposed via BoardData) ─────────────
    private final Map<Color, List<Cell>> colorOverlay = new LinkedHashMap<>();

    // ── Construction / reset ──────────────────────────────────────

    public MinesweeperGame() {
        reset(16, 16, 40);
    }

    public MinesweeperGame(int rows, int cols, int mines) {
        reset(rows, cols, mines);
    }

    // ── Test support (package-private) ───────────────────────────

    /** Set up board with known mines. Call revealTestCell to reveal cells. */
    void setupTestBoard(int rows, int cols, boolean[][] mines) {
        this.rows = rows;
        this.cols = cols;
        this.totalMines = 0;
        this.mineMap = new boolean[rows][cols];
        this.clicked = new boolean[rows][cols];
        this.flagged = new boolean[rows][cols];
        this.neighborCount = new int[rows][cols];
        this.started = true;
        this.startTimeMillis = System.currentTimeMillis();
        this.boomed = false;
        this.minesPlaced = true;

        for (int r = 0; r < rows; r++)
            for (int c = 0; c < cols; c++)
                if (mines[r][c]) { this.mineMap[r][c] = true; this.totalMines++; }

        for (int r = 0; r < rows; r++)
            for (int c = 0; c < cols; c++) {
                int cnt = 0;
                for (int[] n : neighborCoords(r, c))
                    if (mineMap[n[0]][n[1]]) cnt++;
                neighborCount[r][c] = cnt;
            }

        this.remainingSafe = rows * cols - totalMines;
    }

    /** Reveal a single cell without cascade (for test setup). 0-based coords. */
    void revealTestCell(int r, int c) {
        if (clicked[r][c] || flagged[r][c]) return;
        clicked[r][c] = true;
        if (!mineMap[r][c]) remainingSafe--;
    }

    // ── Board: queries ────────────────────────────────────────────

    @Override public int     rows()            { return rows; }
    @Override public int     cols()            { return cols; }
    @Override public int     mines()           { return totalMines; }
    @Override public boolean started()         { return started; }
    @Override public boolean stopped()         { return boomed || success(); }
    @Override public boolean boomed()          { return boomed; }
    @Override public boolean success()         { return remaining() == 0 && !boomed; }

    @Override
    public int remaining() {
        return remainingSafe;
    }

    @Override
    public int minesRemaining() {
        return totalMines - countFlags();
    }

    @Override
    public double timeUsed() {
        if (!started) return 0.0;
        long end = (stopTimeMillis != 0) ? stopTimeMillis : System.currentTimeMillis();
        return Math.max(0, (end - startTimeMillis) / 1000.0);
    }

    // ── Board: mutations ──────────────────────────────────────────

    @Override
    public void reset(int rows, int cols, int mines) {
        this.rows = rows;
        this.cols = cols;
        this.totalMines = Math.min(mines, rows * cols - 9); // ensure at least 9 safe cells

        mineMap       = new boolean[rows][cols];
        clicked       = new boolean[rows][cols];
        flagged       = new boolean[rows][cols];
        neighborCount = new int[rows][cols];

        started        = false;
        boomed         = false;
        startTimeMillis = 0;
        stopTimeMillis  = 0;
        minesPlaced    = false;
        remainingSafe  = rows * cols - totalMines;
        notifyDepth    = 0;
        dirty          = false;
        colorOverlay.clear();

        notifyListeners();
    }

    @Override
    public void restart(boolean keep) {
        if (!keep) {
            reset(rows, cols, totalMines);
        } else {
            // Keep dimensions but clear mine map
            mineMap = new boolean[rows][cols];
            for (int r = 0; r < rows; r++) {
                Arrays.fill(clicked[r], false);
                Arrays.fill(flagged[r], false);
            }
            started         = false;
            boomed          = false;
            startTimeMillis  = 0;
            stopTimeMillis   = 0;
            minesPlaced     = false;
            remainingSafe   = rows * cols - totalMines;
            notifyDepth     = 0;
            dirty           = false;
            colorOverlay.clear();
            notifyListeners();
        }
    }

    @Override
    public void attach(BoardListener listener) {
        if (!listeners.contains(listener))
            listeners.add(listener);
    }

    // ── Display ───────────────────────────────────────────────────

    /**
     * Returns the display grid as character codes.
     * BoardPane indexes its image array by these codes:
     *   '0'–'8' = revealed digit, ' ' = blank, 'x' = hidden mine,
     *   'X' = boomed mine, 'm' = flag, 'w' = wrong flag.
     */
    @Override
    public int[][] show() {
        int[][] display = new int[rows][cols];
        boolean stopped = stopped();
        boolean won     = success();

        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                if (clicked[r][c]) {
                    // Revealed cell
                    if (mineMap[r][c]) {
                        display[r][c] = 'X';                 // boomed mine
                    } else {
                        display[r][c] = '0' + neighborCount[r][c];
                    }
                } else if (flagged[r][c]) {
                    // Flagged cell
                    if (mineMap[r][c] || !stopped) {
                        display[r][c] = 'm';                 // normal flag
                    } else {
                        display[r][c] = 'w';                 // wrong flag (shown on game over)
                    }
                } else if (mineMap[r][c]) {
                    // Unrevealed mine
                    if (boomed) {
                        display[r][c] = 'x';                 // reveal all mines on boom
                    } else if (won) {
                        display[r][c] = 'm';                 // auto-flag mines on win
                    } else {
                        display[r][c] = ' ';                 // hidden
                    }
                } else {
                    display[r][c] = ' ';                     // blank
                }
            }
        }
        return display;
    }

    // ── BoardData ─────────────────────────────────────────────────

    @Override
    public int[][] getField() {
        return show();
    }

    @Override
    public Map<Color, List<Cell>> getColorMap() {
        return new LinkedHashMap<>(colorOverlay);
    }

    // ── Player actions ────────────────────────────────────────────

    @Override
    public Cell click(int row, int col, boolean cheat) {
        if (row < 1 || row > rows || col < 1 || col > cols) return null;
        int r = row - 1, c = col - 1;
        if (boomed || success()) return null;

        return withBatch(() -> {
            if (cheat && flagged[r][c]) {
                // Alt+click a flagged cell: boom if it's a mine, otherwise nothing
                if (mineMap[r][c]) {
                    boomed = true;
                    dirty = true;
                    endGame();
                }
                return new Cell(row, col);
            }

            switch (cellState(r, c)) {
                case UNCLICKED:
                    return clickUnclicked(r, c, row, col);
                case REVEALED:
                    return chord(r, c, row, col);
                default:
                    return null; // flagged or already handled
            }
        });
    }

    @Override
    public Cell mark(int row, int col) {
        if (row < 1 || row > rows || col < 1 || col > cols) return null;
        int r = row - 1, c = col - 1;
        if (boomed || success() || clicked[r][c]) return null;

        return withBatch(() -> {
            flagged[r][c] = !flagged[r][c];
            dirty = true;
            return new Cell(row, col);
        });
    }

    @Override
    public Cell randomClick(boolean cheat) {
        if (boomed || success()) return null;

        // Collect all eligible free cells
        List<int[]> choices = new ArrayList<>();
        List<int[]> preferred = new ArrayList<>();

        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                if (clicked[r][c] || flagged[r][c]) continue;
                if (cheat && mineMap[r][c]) continue; // cheat skips mines

                choices.add(new int[]{r, c});

                // Preference heuristic (from WL randomClick)
                if (cheat) {
                    // Prefer cells where some neighbor has markRemains==1 and exactly 2 free neighbors
                    if (hasMarkRemainsOneNeighbor(r, c)) {
                        preferred.add(new int[]{r, c});
                    }
                } else {
                    // Prefer cells where some neighbor has markRemains != number of free neighbors
                    if (hasUncertainNeighbor(r, c)) {
                        preferred.add(new int[]{r, c});
                    }
                }
            }
        }

        if (choices.isEmpty()) return null;

        int[] pick;
        if (!preferred.isEmpty()) {
            pick = preferred.get((int)(Math.random() * preferred.size()));
        } else {
            pick = choices.get((int)(Math.random() * choices.size()));
        }

        return click(pick[0] + 1, pick[1] + 1, false);
    }

    // ── Solver ────────────────────────────────────────────────────

    @Override
    public boolean solve(boolean greedy, boolean clickOnly, List<Cell> solved) {
        if (boomed || success()) return false;

        boolean noAction = (solved != null);
        boolean anyAction = false;

        if (greedy) {
            // Greedy: accumulate results from all cells into a map
            Map<Long, Integer> accumulated = new LinkedHashMap<>(); // packedPos -> 0 or 1

            for (int r = 0; r < rows; r++) {
                for (int c = 0; c < cols; c++) {
                    if (!clicked[r][c]) continue;
                    Map<Long, Integer> result = solveForCell(r, c, clickOnly, -1);
                    accumulated.putAll(result);
                }
            }

            if (!accumulated.isEmpty()) {
                anyAction = applySolveResult(accumulated, clickOnly, noAction, solved);
            }
        } else {
            // Non-greedy: stop at first cell that yields a result
            for (int r = 0; r < rows; r++) {
                for (int c = 0; c < cols; c++) {
                    if (!clicked[r][c]) continue;
                    Map<Long, Integer> result = solveForCell(r, c, clickOnly, -1);
                    if (!result.isEmpty()) {
                        anyAction = applySolveResult(result, clickOnly, noAction, solved);
                        break;
                    }
                }
                if (anyAction) break;
            }
        }

        // Fallback: if nothing found and few mines remain, try global constraint
        if (!anyAction && minesRemaining() < 5 && minesRemaining() >= 0) {
            Map<Long, Integer> globalResult = solveGlobal(clickOnly);
            if (!globalResult.isEmpty()) {
                anyAction = applySolveResult(globalResult, clickOnly, noAction, solved);
            }
        }

        // In collect mode, notify listeners so the board repaints with highlights
        if (anyAction && noAction) {
            notifyListeners();
        }

        return anyAction;
    }

    // ── Internal helpers ──────────────────────────────────────────

    private enum CellState { UNCLICKED, REVEALED, FLAGGED }

    private CellState cellState(int r, int c) {
        if (clicked[r][c])  return CellState.REVEALED;
        if (flagged[r][c])  return CellState.FLAGGED;
        return CellState.UNCLICKED;
    }

    private int countFlags() {
        int cnt = 0;
        for (int r = 0; r < rows; r++)
            for (int c = 0; c < cols; c++)
                if (flagged[r][c]) cnt++;
        return cnt;
    }

    /** Number of free (unclicked, unflagged) neighbors of a cell */
    private int freeNeighborCount(int r, int c) {
        int cnt = 0;
        for (int[] n : neighborCoords(r, c))
            if (!clicked[n[0]][n[1]] && !flagged[n[0]][n[1]]) cnt++;
        return cnt;
    }

    /** markRemains = neighborCount - flaggedNeighbors */
    private int markRemains(int r, int c) {
        if (!clicked[r][c]) return -1;
        int val = neighborCount[r][c];
        int flaggedCnt = 0;
        for (int[] n : neighborCoords(r, c))
            if (flagged[n[0]][n[1]]) flaggedCnt++;
        return val - flaggedCnt;
    }

    /** 8-directional neighbor coordinates within bounds */
    private List<int[]> neighborCoords(int r, int c) {
        List<int[]> result = new ArrayList<>(8);
        for (int dr = -1; dr <= 1; dr++) {
            for (int dc = -1; dc <= 1; dc++) {
                if (dr == 0 && dc == 0) continue;
                int nr = r + dr, nc = c + dc;
                if (nr >= 0 && nr < rows && nc >= 0 && nc < cols)
                    result.add(new int[]{nr, nc});
            }
        }
        return result;
    }

    /** Pack (r,c) into a single long for map keys */
    private static long pack(int r, int c) { return ((long)r << 32) | (c & 0xFFFFFFFFL); }
    private static int unpackRow(long k) { return (int)(k >>> 32); }
    private static int unpackCol(long k) { return (int)k; }

    // ── Click internals ───────────────────────────────────────────

    private void placeMines(int excludeR, int excludeC) {
        // Collect all cells except the clicked cell and its neighbors
        List<int[]> candidates = new ArrayList<>();
        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                if (r == excludeR && c == excludeC) continue;
                // Also exclude neighbors of the first click (safe zone)
                if (Math.abs(r - excludeR) <= 1 && Math.abs(c - excludeC) <= 1) continue;
                candidates.add(new int[]{r, c});
            }
        }

        // Randomly select mine positions
        Collections.shuffle(candidates);
        int placed = 0;
        for (int[] pos : candidates) {
            if (placed >= totalMines) break;
            mineMap[pos[0]][pos[1]] = true;
            placed++;
        }
        // If not enough candidates (very small board), fill remaining mines anywhere safe
        if (placed < totalMines) {
            List<int[]> safeZone = new ArrayList<>();
            for (int dr = -1; dr <= 1; dr++) {
                for (int dc = -1; dc <= 1; dc++) {
                    int nr = excludeR + dr, nc = excludeC + dc;
                    if (nr >= 0 && nr < rows && nc >= 0 && nc < cols && !(nr == excludeR && nc == excludeC))
                        if (!mineMap[nr][nc]) safeZone.add(new int[]{nr, nc});
                }
            }
            Collections.shuffle(safeZone);
            for (int[] pos : safeZone) {
                if (placed >= totalMines) break;
                mineMap[pos[0]][pos[1]] = true;
                placed++;
            }
        }

        // Compute neighbor counts
        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                if (mineMap[r][c]) continue;
                int cnt = 0;
                for (int[] n : neighborCoords(r, c))
                    if (mineMap[n[0]][n[1]]) cnt++;
                neighborCount[r][c] = cnt;
            }
        }
        minesPlaced = true;
    }

    /** Click an unclicked cell. Returns the Cell that was acted on. */
    private Cell clickUnclicked(int r, int c, int row1, int col1) {
        if (!started) {
            started = true;
            startTimeMillis = System.currentTimeMillis();
            placeMines(r, c);
        }
        return reveal(r, c, row1, col1);
    }

    /** Reveal a cell and cascade. */
    private Cell reveal(int r, int c, int row1, int col1) {
        if (clicked[r][c] || flagged[r][c]) return new Cell(row1, col1);

        clicked[r][c] = true;
        dirty = true;

        if (mineMap[r][c]) {
            boomed = true;
            endGame();
            return new Cell(row1, col1);
        }

        remainingSafe--;

        // Flood-fill: if neighbor count is 0, cascade to neighbors
        if (neighborCount[r][c] == 0) {
            for (int[] n : neighborCoords(r, c)) {
                if (!clicked[n[0]][n[1]] && !flagged[n[0]][n[1]]) {
                    reveal(n[0], n[1], row1, col1);
                }
            }
        }
        return new Cell(row1, col1);
    }

    /** Chord (double-click) on a revealed numbered cell. */
    private Cell chord(int r, int c, int row1, int col1) {
        if (markRemains(r, c) != 0) return new Cell(row1, col1);

        // All mines around this cell are flagged — click remaining free neighbors
        for (int[] n : neighborCoords(r, c)) {
            if (!clicked[n[0]][n[1]] && !flagged[n[0]][n[1]]) {
                reveal(n[0], n[1], row1, col1);
            }
        }
        return new Cell(row1, col1);
    }

    private void endGame() {
        stopTimeMillis = System.currentTimeMillis();
    }

    // ── Random-click heuristics ───────────────────────────────────

    private boolean hasMarkRemainsOneNeighbor(int r, int c) {
        for (int[] n : neighborCoords(r, c)) {
            if (clicked[n[0]][n[1]] && markRemains(n[0], n[1]) == 1
                    && freeNeighborCount(n[0], n[1]) == 2) {
                return true;
            }
        }
        return false;
    }

    private boolean hasUncertainNeighbor(int r, int c) {
        for (int[] n : neighborCoords(r, c)) {
            if (clicked[n[0]][n[1]] && markRemains(n[0], n[1]) != freeNeighborCount(n[0], n[1])) {
                return true;
            }
        }
        return false;
    }

    // ── Batch notification ────────────────────────────────────────

    /**
     * Wraps an action with batch semantics:
     * notifications are deferred until the outermost batch completes.
     */
    private <T> T withBatch(java.util.function.Supplier<T> action) {
        notifyDepth++;
        try {
            T result = action.get();
            if (stopTimeMillis == 0 && (boomed || success())) {
                stopTimeMillis = System.currentTimeMillis();
            }
            return result;
        } finally {
            if (--notifyDepth == 0 && dirty) {
                dirty = false;
                notifyListeners();
            }
        }
    }

    private void notifyListeners() {
        for (BoardListener l : listeners) {
            try { l.update(); } catch (Exception ignored) { }
        }
    }

    // ═══════════════════════════════════════════════════════════════
    //  CONSTRAINT SOLVER  (ported from WL AbstractSolver)
    // ═══════════════════════════════════════════════════════════════

    /**
     * Try to solve using the neighborhood of a single revealed cell.
     *
     * @param r, c         the revealed cell to start from
     * @param clickOnly    if true, only identify safe cells (ignore mines)
     * @param globalMines  if >= 0, add a global sum constraint
     * @return map from packed position to 0 (safe) or 1 (mine)
     */
    private Map<Long, Integer> solveForCell(int r, int c, boolean clickOnly, int globalMines) {
        // Collect free neighbors of this cell
        List<int[]> freeNeighbors = new ArrayList<>();
        for (int[] n : neighborCoords(r, c)) {
            if (!clicked[n[0]][n[1]] && !flagged[n[0]][n[1]]) {
                freeNeighbors.add(n);
            }
        }

        if (freeNeighbors.isEmpty()) return Collections.emptyMap();

        // Fast priori checks
        int mr = markRemains(r, c);
        Map<Long, Integer> priori = new LinkedHashMap<>();
        if (mr == 0) {
            // All free neighbors are safe
            for (int[] n : freeNeighbors) priori.put(pack(n[0], n[1]), 0);
            return priori;
        }
        if (mr == freeNeighbors.size() && !clickOnly) {
            // All free neighbors are mines
            for (int[] n : freeNeighbors) priori.put(pack(n[0], n[1]), 1);
            return priori;
        }

        // Full constraint solving on this neighborhood
        return solveConstraint(freeNeighbors, globalMines, clickOnly);
    }

    /**
     * Global solve: consider all free cells with the global mine count constraint.
     */
    private Map<Long, Integer> solveGlobal(boolean clickOnly) {
        List<int[]> allFree = new ArrayList<>();
        for (int r = 0; r < rows; r++)
            for (int c = 0; c < cols; c++)
                if (!clicked[r][c] && !flagged[r][c])
                    allFree.add(new int[]{r, c});

        if (allFree.isEmpty()) return Collections.emptyMap();
        return solveConstraint(allFree, minesRemaining(), clickOnly);
    }

    /**
     * Main constraint solver.
     * <ol>
     *   <li>Collect all equations from revealed numbered cells whose free neighbors
     *       intersect the given variable set.</li>
     *   <li>Decompose the equation-variable graph into connected components.</li>
     *   <li>For each component, enumerate all assignments via backtracking.</li>
     *   <li>Unify: a variable whose value is the same in all solutions is determined.</li>
     * </ol>
     *
     * @param seedVars    initial set of free cells to consider
     * @param globalMines if >= 0, add constraint sum(all vars) == globalMines
     * @param clickOnly   if true, only return safe cells (0), not mines
     * @return map of packedPos → value for determined variables
     */
    private Map<Long, Integer> solveConstraint(List<int[]> seedVars, int globalMines, boolean clickOnly) {
        Set<Long> seedSet = new HashSet<>();
        for (int[] v : seedVars) seedSet.add(pack(v[0], v[1]));

        // ── Step 1: Find "involved" clicked cells ──
        // A clicked cell is involved if any of its free neighbors is in seedSet
        Set<Long> involvedSet = new LinkedHashSet<>();
        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                if (!clicked[r][c]) continue;
                int mr = markRemains(r, c);
                if (mr < 0) continue;
                for (int[] n : neighborCoords(r, c)) {
                    if (!clicked[n[0]][n[1]] && !flagged[n[0]][n[1]]) {
                        if (seedSet.contains(pack(n[0], n[1]))) {
                            involvedSet.add(pack(r, c));
                            break;
                        }
                    }
                }
            }
        }

        if (involvedSet.isEmpty()) return Collections.emptyMap();

        // ── Step 2: Build full variable set ──
        // vars = all free neighbors of involved cells ∪ seedVars
        Set<Long> allVarSet = new LinkedHashSet<>(seedSet);
        for (long pos : involvedSet) {
            int r = unpackRow(pos), c = unpackCol(pos);
            for (int[] n : neighborCoords(r, c)) {
                if (!clicked[n[0]][n[1]] && !flagged[n[0]][n[1]]) {
                    allVarSet.add(pack(n[0], n[1]));
                }
            }
        }

        // ── Step 3: Build complete equations ──
        // For each involved cell: sum(ALL its free neighbors) == markRemains
        List<Equation> equations = new ArrayList<>();
        for (long pos : involvedSet) {
            int r = unpackRow(pos), c = unpackCol(pos);
            int mr = markRemains(r, c);
            List<Long> eqVars = new ArrayList<>();
            for (int[] n : neighborCoords(r, c)) {
                if (!clicked[n[0]][n[1]] && !flagged[n[0]][n[1]]) {
                    eqVars.add(pack(n[0], n[1]));
                }
            }
            if (!eqVars.isEmpty()) {
                equations.add(new Equation(eqVars, mr));
            }
        }

        if (equations.isEmpty()) return Collections.emptyMap();

        // ── Step 2: Decompose into connected components ──
        List<Long> allVars = new ArrayList<>(allVarSet);
        int n = allVars.size();

        // Map var index → set of equation indices it appears in
        Map<Integer, Set<Integer>> varToEqs = new HashMap<>();
        for (int i = 0; i < n; i++) {
            varToEqs.put(i, new HashSet<>());
        }
        Map<Long, Integer> varIndex = new HashMap<>();
        for (int i = 0; i < n; i++) varIndex.put(allVars.get(i), i);

        for (int ei = 0; ei < equations.size(); ei++) {
            for (long vp : equations.get(ei).vars) {
                Integer vi = varIndex.get(vp);
                if (vi != null) varToEqs.get(vi).add(ei);
            }
        }

        // Find components via BFS on variable graph
        boolean[] visited = new boolean[n];
        Map<Long, Integer> result = new LinkedHashMap<>();
        final int MAX_COMPONENT_SIZE = 24; // 2^24 = 16M, acceptable

        for (int start = 0; start < n; start++) {
            if (visited[start]) continue;

            // BFS to find component
            Set<Integer> compVars = new LinkedHashSet<>();
            Set<Integer> compEqs = new HashSet<>();
            Deque<Integer> queue = new ArrayDeque<>();
            queue.add(start);
            visited[start] = true;

            while (!queue.isEmpty()) {
                int vi = queue.poll();
                compVars.add(vi);
                for (int ei : varToEqs.get(vi)) {
                    if (compEqs.add(ei)) {
                        // Add all variables in this equation
                        for (long vp : equations.get(ei).vars) {
                            Integer ni = varIndex.get(vp);
                            if (ni != null && !visited[ni]) {
                                visited[ni] = true;
                                queue.add(ni);
                            }
                        }
                    }
                }
            }

            if (compVars.size() > MAX_COMPONENT_SIZE) continue;

            // Build component variable list and equation list
            List<Long> compVarList = new ArrayList<>();
            Map<Long, Integer> compVarIdx = new HashMap<>();
            int ci = 0;
            for (int vi : compVars) {
                long vp = allVars.get(vi);
                compVarList.add(vp);
                compVarIdx.put(vp, ci++);
            }

            List<CompEquation> compEqList = new ArrayList<>();
            int usedGlobalMines = -1;
            for (int ei : compEqs) {
                Equation eq = equations.get(ei);
                int[] varIdxs = new int[eq.vars.size()];
                int j = 0;
                for (long vp : eq.vars) {
                    Integer idx = compVarIdx.get(vp);
                    if (idx != null) varIdxs[j++] = idx;
                }
                if (j < varIdxs.length) {
                    varIdxs = Arrays.copyOf(varIdxs, j);
                }
                if (varIdxs.length > 0) {
                    compEqList.add(new CompEquation(varIdxs, eq.target));
                }
            }

            // Check if global constraint should be added to this component
            if (globalMines >= 0 && compVars.size() == n) {
                usedGlobalMines = globalMines;
            }

            if (compEqList.isEmpty()) continue;

            // ── Step 3: Backtracking enumeration ──
            int m = compVarList.size();
            // possible[i]: bit 0 set = can be 0, bit 1 set = can be 1
            int[] possible = new int[m]; // initialized to 0

            long maxMask = (m < 63) ? (1L << m) : Long.MAX_VALUE;
            for (long mask = 0; mask < maxMask; mask++) {
                if (!validAssignment(compEqList, mask, usedGlobalMines)) continue;

                for (int i = 0; i < m; i++) {
                    if (((mask >> i) & 1) != 0) {
                        possible[i] |= 2; // can be 1
                    } else {
                        possible[i] |= 1; // can be 0
                    }
                }
            }

            // ── Step 4: Unify ──
            for (int i = 0; i < m; i++) {
                if (possible[i] == 1) {
                    // Always 0 → safe
                    result.put(compVarList.get(i), 0);
                } else if (possible[i] == 2 && !clickOnly) {
                    // Always 1 → mine
                    result.put(compVarList.get(i), 1);
                }
            }
        }

        return result;
    }

    /** Check if an assignment satisfies all equations. */
    private boolean validAssignment(List<CompEquation> eqs, long mask, int globalMines) {
        for (CompEquation eq : eqs) {
            int sum = 0;
            for (int idx : eq.varIndices) {
                sum += (int)((mask >> idx) & 1);
            }
            if (sum != eq.target) return false;
        }
        if (globalMines >= 0) {
            int total = Long.bitCount(mask);
            if (total != globalMines) return false;
        }
        return true;
    }

    /**
     * Apply solve results: either execute actions (click/mark) or collect into solved list.
     */
    private boolean applySolveResult(Map<Long, Integer> result, boolean clickOnly,
                                     boolean noAction, List<Cell> solvedOut) {
        if (result.isEmpty()) return false;

        if (noAction) {
            // Collect mode: add cells to the solved list
            for (Map.Entry<Long, Integer> e : result.entrySet()) {
                int r = unpackRow(e.getKey());
                int c = unpackCol(e.getKey());
                if (clickOnly && e.getValue() != 0) continue;
                solvedOut.add(new Cell(r + 1, c + 1)); // 1-based for client
            }
            return !solvedOut.isEmpty();
        } else {
            // Apply mode: execute clicks/marks
            // Use withBatch to wrap all actions in a single notification
            notifyDepth++;
            try {
                boolean acted = false;
                for (Map.Entry<Long, Integer> e : result.entrySet()) {
                    int r = unpackRow(e.getKey());
                    int c = unpackCol(e.getKey());
                    if (e.getValue() == 0) {
                        // Safe cell → click it
                        if (!clicked[r][c] && !flagged[r][c]) {
                            clickUnclicked(r, c, r + 1, c + 1);
                            acted = true;
                        }
                    } else if (!clickOnly) {
                        // Mine → mark it
                        if (!flagged[r][c] && !clicked[r][c]) {
                            flagged[r][c] = true;
                            dirty = true;
                            acted = true;
                        }
                    }
                }
                return acted;
            } finally {
                if (--notifyDepth == 0 && dirty) {
                    dirty = false;
                    notifyListeners();
                }
            }
        }
    }

    // ── Solver data classes ───────────────────────────────────────

    private static class Equation {
        final List<Long> vars;  // packed positions
        final int target;
        Equation(List<Long> vars, int target) { this.vars = vars; this.target = target; }
    }

    private static class CompEquation {
        final int[] varIndices; // indices into component variable list
        final int target;
        CompEquation(int[] varIndices, int target) { this.varIndices = varIndices; this.target = target; }
    }
}
