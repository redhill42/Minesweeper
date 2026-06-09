# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Structure

```
Minesweeper/
├── java/              # Original Java (Swing) implementation
│   ├── pom.xml
│   ├── minesweeper.sh
│   └── src/main/java/minesweeper/ ...
├── cpp/               # C++ (Qt6) port
│   ├── CMakeLists.txt
│   └── src/
│       ├── core/       # Game engine + solver
│       └── ui/         # Qt GUI
└── CLAUDE.md
```

## Build & Run (Java)

```bash
cd java
mvn package              # compiles and produces target/minesweeper-1.0.jar
./minesweeper.sh         # launches the Swing GUI
```

Java 8+, zero external dependencies, Maven-based. Entry point: `minesweeper.Minesweeper.main()`.

There are no tests in this repository.

## Build & Run (C++)

```bash
cd cpp
mkdir -p build && cd build
cmake .. -DCMAKE_PREFIX_PATH=$(brew --prefix qt)/lib/cmake
make
./minesweeper
```

Requires Qt 6.x. C++17, CMake 3.16+.

## Architecture (Java)

The project is a classic Minesweeper game with a built-in constraint solver, ported from Wolfram Language to pure Java.

**Three interfaces define the separation of concerns:**

- `Board` — game engine contract. All queries (`rows()`, `started()`, `boomed()`, `success()`, `remaining()`, `timeUsed()`) and mutations (`click()`, `mark()`, `reset()`, `solve()`). This is the single source of truth for game state.
- `BoardData` — what the renderer needs: a 2D int array of display character codes plus an optional color overlay map for solver highlights.
- `BoardListener` — single-method observer (`update()`). Fires whenever game state changes.

**Core classes:**

- `GameEngine` (~870 lines) — implements both `Board` and `BoardData`. Contains all game logic (mine placement on first click, cascade flood-fill, chord/double-click, flagging) AND the full constraint solver. This is the only class that mutates game state.
- `Minesweeper` (~390 lines) — Swing `JFrame` owner, implements `BoardData` (decorates the game's field with solver color overlays) and `BoardListener` (updates display widgets on state change). Owns the `BoardPane`, two `DigitPane` counters (mines remaining, timer), the smiley face button, and the solver Robot button. Contains the `main()` entry point.
- `SolverDialog` (~240 lines) — solver control panel with Solve/Step buttons, mode toggles (Greedy, ClickOnly/NoFlags, AlwaysRun), and "When uncertain" radio group (Guess/Cheat/Pause). Uses a `javax.swing.Timer` for the continuous solve loop.
- `BoardPane` (~100 lines) — renders the minefield by mapping character codes to images, then paints translucent color rectangles for solver highlights.
- `DigitPane` (~70 lines) — LED-style 7-segment display for the mine counter and timer.
- `Cell` — immutable `(row, col)` data class with proper `equals`/`hashCode`. Serializable.
- `LocalStrings` — thin wrapper around `ResourceBundle` for i18n (English + zh_CN).

## Key Design Details

### Coordinate systems

`GameEngine` uses **0-based** row/col internally (arrays). The `Board` interface and everything in the UI layer (`Minesweeper`, `BoardPane`, solver results) use **1-based** coordinates. Conversions happen at the boundary inside `GameEngine.click()` and `mark()`.

### Display encoding

`Board.show()` returns `int[][]` where each cell is a character code:

| Code | Meaning |
|------|---------|
| `'0'`–`'8'` | Revealed digit (neighbor mine count) |
| `' '` | Unrevealed blank |
| `'x'` | Hidden mine (shown on boom) |
| `'X'` | Boomed mine |
| `'m'` | Flagged |
| `'w'` | Wrong flag (shown on game over) |

`BoardPane` indexes its `Image[]` array directly by these character codes.

### Batch notifications

`GameEngine` uses a `notifyDepth` counter. `withBatch()` increments it, runs the action, then decrements. Notifications fire only when depth returns to 0 AND state changed (`dirty` flag). This prevents redundant repaints during cascading reveals or solver batch applies.

### Solver algorithm

1. **Build equations**: For each revealed numbered cell, `sum(all free neighbor cells) = markRemains` (neighbor count minus already-flagged neighbors).
2. **Component decomposition**: BFS on the variable-equation bipartite graph to find independent connected components (max 24 variables each; 2^24 ≈ 16M enumerations is the cutoff).
3. **Backtrack enumeration**: For each component, enumerate all bitmask assignments. Prune those that violate any equation. Track which variables are always 0 or always 1 across all valid assignments.
4. **Unify**: Always-0 → safe click; always-1 → flag (unless in ClickOnly mode).
5. **Global constraint**: When `minesRemaining < 5`, an additional equation `sum(all free cells) = minesRemaining` can be added if a component covers all variables.

**Greedy vs non-greedy**: Greedy iterates all revealed cells, accumulates results into a map, then applies them all at once. Non-greedy stops at the first cell that yields a result — used by Step mode so the user can observe each deduction individually.

**When uncertain**: If the solver produces no deterministic results, the fallback is either a random guess (possibly cheating by avoiding known mines), or pause the solver.
