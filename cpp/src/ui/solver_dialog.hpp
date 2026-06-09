#pragma once

#include <QFrame>
#include <QTimer>
#include <QCheckBox>
#include <QRadioButton>
#include <QButtonGroup>
#include <QLabel>
#include <vector>
#include "core/cell.hpp"

namespace minesweeper {

class Board;

// Solver control panel (ports SolverDialog.java)
class SolverDialog : public QFrame {
    Q_OBJECT
public:
    enum class Uncertain { Guess, Cheat, Pause };

    SolverDialog(Board* board, QWidget* parent);

    bool isSolving() const;
    const std::vector<Cell>& guesses() const { return guesses_; }
    const std::vector<Cell>& solved() const { return solved_; }

    void reset();
    void toggle();
    void stick();

signals:
    void visibilityChanged();

protected:
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    bool eventFilter(QObject* obj, QEvent* event) override;

private slots:
    void solve();
    void step();

private:
    void updateSolveResult();
    QWidget* createUncertainPane();

    Board* board_;
    QTimer* timer_;
    Uncertain uncertain_ = Uncertain::Guess;
    bool greedy_   = false;
    bool clickOnly_ = false;
    bool alwaysRun_ = false;

    QLabel* solveResult_;
    std::vector<Cell> guesses_;
    std::vector<Cell> solved_;
};

} // namespace minesweeper
