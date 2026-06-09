#pragma once

#include "cell.hpp"
#include <vector>
#include <functional>

namespace minesweeper {

class Board {
public:
    virtual ~Board() = default;

    virtual int rows() const = 0;
    virtual int cols() const = 0;
    virtual int mines() const = 0;

    virtual bool started() const = 0;
    virtual bool stopped() const = 0;
    virtual bool boomed() const = 0;
    virtual bool success() const = 0;

    virtual int remaining() const = 0;
    virtual int minesRemaining() const = 0;
    virtual double timeUsed() const = 0;

    virtual void reset(int rows, int cols, int mines) = 0;
    virtual void restart(bool keep) = 0;

    virtual Cell click(int row, int col, bool cheat) = 0;
    virtual Cell randomClick(bool cheat) = 0;
    virtual Cell mark(int row, int col) = 0;

    virtual bool solve(bool greedy, bool clickOnly, std::vector<Cell>* solved) = 0;

    // Observer: callback invoked on any state change
    using Listener = std::function<void()>;
    virtual void setListener(Listener listener) = 0;
};

} // namespace minesweeper
