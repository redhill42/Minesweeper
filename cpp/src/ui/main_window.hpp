#pragma once

#include <QMainWindow>
#include <QPushButton>
#include <QTimer>
#include <QIcon>
#include <QColor>
#include <utility>
#include <vector>
#include "core/cell.hpp"
#include "core/board_data.hpp"

namespace minesweeper {

class Board;
class GameEngine;
class BoardPane;
class DigitPane;
class SolverDialog;

class MainWindow : public QMainWindow, public BoardData {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

    // BoardData
    std::vector<std::vector<int>> getField() const override;
    std::vector<std::pair<QColor, std::vector<Cell>>> getColorMap() const override;

protected:
    bool eventFilter(QObject* obj, QEvent* event) override;

private slots:
    void update();
    void restartGame();

private:
    void setupUI();
    void setupMouseTracking();
    void resetDifficulty(int rows, int cols, int mines);
    Cell translateCoords(int x, int y);
    void highlightSafe(Cell pos);

    // Colors for solver overlay
    static const QColor GUESSES_COLOR;
    static const QColor SOLVED_COLOR;

    GameEngine* engine_;
    Board* board_; // shortcut to engine_ as Board interface

    BoardPane*   minefield_;
    DigitPane*   remainsPane_;
    DigitPane*   timePane_;
    SolverDialog* solver_;

    QPushButton* smileyBtn_;
    QPushButton* robotBtn_;
    QTimer*      uiTimer_;

    QIcon smileIcon_, nervousIcon_, sadIcon_, happyIcon_, surpriseIcon_;
    QIcon robotLIcon_, robotRIcon_;

    int rows_ = 16, cols_ = 16;
    std::vector<std::vector<int>> field_;
    std::vector<Cell> safe_; // highlighted cells during drag
};

} // namespace minesweeper
