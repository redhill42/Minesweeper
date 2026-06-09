# Minesweeper

Classic Windows-style Minesweeper with a built-in constraint solver. Two implementations: Java (Swing) and C++ (Qt6).

## Features

- Classic 3-level difficulty: Beginner (9×9, 10 mines), Intermediate (16×16, 40), Expert (16×30, 99)
- Left-click reveal, right-click flag, Alt+click flagged cell, double-click chord
- LED-style mine counter and elapsed-time display
- Chinese / English interface (auto-detected from system locale)
- Built-in constraint solver with full control panel

## Solver

The solver formulates a constraint satisfaction problem: for each revealed numbered cell,
`sum(adjacent unrevealed cells) = remaining mines`. The equation system is decomposed into
connected components, each solved independently via backtracking enumeration (up to 2^24
assignments per component). Variables with uniform values across all valid solutions are
determined — always 0 means safe to click, always 1 means a mine to flag.

| Option | Description |
|--------|-------------|
| Solve | Continuous auto-solve until game ends |
| Step | Single-step: execute one deduction then pause |
| Greedy | Accumulate all deductions before executing (batch mode) |
| No Flags | Click-only mode: never place flags |
| When uncertain | Guess (random), Cheat (avoid mines), or Pause |

## Project Structure

```
Minesweeper/
├── java/                     # Java (Swing) implementation
│   ├── pom.xml
│   ├── minesweeper.sh
│   ├── docs/summary.md
│   └── src/main/java/minesweeper/
│       ├── GameEngine.java   # Game logic + solver
│       ├── Minesweeper.java  # Main window
│       ├── BoardPane.java    # Minefield renderer
│       └── ...
├── cpp/                      # C++ (Qt6) implementation
│   ├── CMakeLists.txt
│   └── src/
│       ├── core/             # Game engine + solver
│       └── ui/               # Qt GUI
├── web/                      # Web version (pure JS + Canvas)
│   ├── index.html            # Single-file, zero dependencies
│   └── images/               # Classic tile images
├── README.md
└── CLAUDE.md
```

## Quick Start

**Web** — open `web/index.html` in any browser. No build step.

**Java** — `cd java && mvn package && ./minesweeper.sh`

**C++** — `cd cpp && mkdir build && cd build && cmake .. && make && ./minesweeper`

## Build & Run

### Java

```bash
cd java
mvn package
./minesweeper.sh
```

Requires JDK 8+. Zero external dependencies.

### C++

```bash
cd cpp
mkdir -p build && cd build
cmake .. -DCMAKE_PREFIX_PATH=$(brew --prefix qt)/lib/cmake
make
./minesweeper
```

Requires Qt 6.x, CMake 3.16+, C++17.

## License

Copyright (c) 2012-2016 Cloudway Technology, Inc.
