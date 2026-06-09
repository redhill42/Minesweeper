#include "main_window.hpp"
#include "board_pane.hpp"
#include "digit_pane.hpp"
#include "solver_dialog.hpp"
#include "core/game_engine.hpp"
#include "core/board.hpp"
#include "core/i18n.hpp"

#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QGridLayout>
#include <QApplication>
#include <QMouseEvent>
#include <algorithm>
#include <cmath>

namespace minesweeper {

const QColor MainWindow::GUESSES_COLOR = QColor(255, 0, 0, 96);
const QColor MainWindow::SOLVED_COLOR  = QColor(0, 255, 0, 64);

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    engine_ = new GameEngine();
    board_  = engine_;

    // Load icons
    smileIcon_    = QIcon(":/images/face1.png");
    nervousIcon_  = QIcon(":/images/face2.png");
    sadIcon_      = QIcon(":/images/face3.png");
    happyIcon_    = QIcon(":/images/face4.png");
    surpriseIcon_ = QIcon(":/images/face5.png");
    robotLIcon_   = QIcon(":/images/robot_l.png");
    robotRIcon_   = QIcon(":/images/robot_r.png");

    // 1-second timer for elapsed-time display (created before setupUI()
    // because setupUI() calls update() which accesses uiTimer_)
    uiTimer_ = new QTimer(this);
    uiTimer_->setInterval(1000);
    connect(uiTimer_, &QTimer::timeout, this, [this]() {
        timePane_->setValue(static_cast<int>(std::round(board_->timeUsed())));
    });

    setupUI();

    // Listen for engine state changes
    engine_->setListener([this]() { update(); });

    // Solver visibility tracking for robot icon
    connect(solver_, &SolverDialog::visibilityChanged, this, [this]() {
        update();
    });

    update();
}

void MainWindow::setupUI() {
    setWindowTitle(_LS("Minesweeper"));

    auto* central = new QWidget;
    setCentralWidget(central);
    auto* mainLayout = new QVBoxLayout(central);
    mainLayout->setContentsMargins(2, 2, 2, 2);
    mainLayout->setSpacing(2);

    // ── Toolbar: mine-counter | smiley + robot | timer ──
    auto* toolbar = new QHBoxLayout();
    remainsPane_ = new DigitPane();
    timePane_    = new DigitPane();

    smileyBtn_ = new QPushButton();
    smileyBtn_->setIcon(smileIcon_);
    smileyBtn_->setFixedSize(40, 40);
    smileyBtn_->setIconSize({32, 32});
    connect(smileyBtn_, &QPushButton::clicked, this, &MainWindow::restartGame);

    robotBtn_ = new QPushButton();
    robotBtn_->setIcon(robotLIcon_);
    robotBtn_->setFixedSize(40, 40);
    robotBtn_->setIconSize({32, 32});
    connect(robotBtn_, &QPushButton::clicked, this, [this]() {
        solver_->toggle();
    });
    solver_ = new SolverDialog(board_, this);

    toolbar->addWidget(remainsPane_, 0, Qt::AlignLeft);
    toolbar->addStretch(1);
    toolbar->addWidget(smileyBtn_);
    toolbar->addWidget(robotBtn_);
    toolbar->addStretch(1);
    toolbar->addWidget(timePane_, 0, Qt::AlignRight);
    mainLayout->addLayout(toolbar);

    // ── Minefield ──
    minefield_ = new BoardPane();
    minefield_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    mainLayout->addWidget(minefield_, 0, Qt::AlignCenter);
    setupMouseTracking();

    // ── Difficulty buttons ──
    auto* resetBar = new QHBoxLayout();
    resetBar->setSpacing(5);
    resetBar->addStretch();
    auto addDifficultyBtn = [&](const QString& label, int rows, int cols, int mines) {
        auto* btn = new QPushButton(label);
        connect(btn, &QPushButton::clicked, this, [this, rows, cols, mines]() {
            resetDifficulty(rows, cols, mines);
        });
        resetBar->addWidget(btn);
    };
    addDifficultyBtn(_LS("Beginner"), 9, 9, 10);
    addDifficultyBtn(_LS("Intermediate"), 16, 16, 40);
    addDifficultyBtn(_LS("Expert"), 16, 30, 99);
    resetBar->addStretch();
    mainLayout->addLayout(resetBar);

    // Let layout compute the correct size after update() sets minefield dimensions
    update();
    setFixedSize(central->sizeHint());
}

void MainWindow::setupMouseTracking() {
    minefield_->setMouseTracking(true);

    // We use event filters or install on a subclass; for simplicity,
    // we install an event filter on minefield_
    minefield_->installEventFilter(this);
}

// Override eventFilter for mouse handling on minefield
bool MainWindow::eventFilter(QObject* obj, QEvent* event) {
    if (obj == minefield_) {
        if (event->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(event);
            Cell pos = translateCoords(static_cast<int>(me->position().x()),
                                       static_cast<int>(me->position().y()));
            if (me->button() == Qt::LeftButton) {
                highlightSafe(pos);
                update();
            } else if (me->button() == Qt::RightButton && pos.row >= 0) {
                board_->mark(pos.row, pos.col);
            }
        } else if (event->type() == QEvent::MouseButtonRelease) {
            auto* me = static_cast<QMouseEvent*>(event);
            Cell pos = translateCoords(static_cast<int>(me->position().x()),
                                       static_cast<int>(me->position().y()));
            if (pos.row >= 0 && me->button() == Qt::LeftButton) {
                safe_.clear();
                update();
                bool altDown = (me->modifiers() & Qt::AltModifier);
                board_->click(pos.row, pos.col, altDown);
            }
        } else if (event->type() == QEvent::MouseMove) {
            auto* me = static_cast<QMouseEvent*>(event);
            if (me->buttons() & Qt::LeftButton) {
                Cell pos = translateCoords(static_cast<int>(me->position().x()),
                                           static_cast<int>(me->position().y()));
                highlightSafe(pos);
                update();
            }
        }
    }
    return QMainWindow::eventFilter(obj, event);
}

Cell MainWindow::translateCoords(int x, int y) {
    int cols = board_->cols();
    int rows = board_->rows();
    int startx = (minefield_->width() - cols * BoardPane::CELL_SIZE) / 2;
    int starty = (minefield_->height() - rows * BoardPane::CELL_SIZE) / 2;
    int row = (y - starty) / BoardPane::CELL_SIZE;
    int col = (x - startx) / BoardPane::CELL_SIZE;
    if (row < 0 || row >= rows || col < 0 || col >= cols) {
        return Cell(-1, -1);
    }
    return Cell(row, col);
}

void MainWindow::highlightSafe(Cell pos) {
    safe_.clear();
    if (pos.row < 0 || board_->stopped()) return;

    const auto& f = field_;
    if (f.empty()) return;

    int ch = f[pos.row][pos.col];
    switch (ch) {
    case 'm':
        break;
    case ' ':
        safe_.push_back(pos);
        break;
    default: // revealed digit '0'-'8'
        for (int dr = -1; dr <= 1; dr++) {
            for (int dc = -1; dc <= 1; dc++) {
                int r = pos.row + dr, c = pos.col + dc;
                if (r >= 0 && r < rows_ && c >= 0 && c < cols_) {
                    if (f[r][c] == ' ') {
                        safe_.emplace_back(r, c);
                    }
                }
            }
        }
        break;
    }
}

// ── BoardData ─────────────────────────────────────────────────────

std::vector<std::vector<int>> MainWindow::getField() const {
    auto data = field_;
    if (!safe_.empty()) {
        // Make a copy and overlay safe highlights
        for (const auto& p : safe_) {
            data[p.row][p.col] = '0';
        }
    }
    return data;
}

std::vector<std::pair<QColor, std::vector<Cell>>> MainWindow::getColorMap() const {
    std::vector<std::pair<QColor, std::vector<Cell>>> colorMap;
    const auto& guesses = solver_->guesses();
    const auto& solved  = solver_->solved();
    if (!guesses.empty()) colorMap.emplace_back(GUESSES_COLOR, guesses);
    if (!solved.empty())  colorMap.emplace_back(SOLVED_COLOR,  solved);
    return colorMap;
}

// ── State update ──────────────────────────────────────────────────

void MainWindow::update() {
    rows_  = board_->rows();
    cols_  = board_->cols();
    field_ = engine_->show();

    int w = BoardPane::CELL_SIZE * cols_;
    int h = BoardPane::CELL_SIZE * rows_;
    minefield_->setFixedSize(w, h);
    minefield_->setData(this);

    remainsPane_->setValue(board_->minesRemaining());

    // Smiley icon
    if (board_->boomed()) {
        smileyBtn_->setIcon(sadIcon_);
    } else if (board_->success()) {
        smileyBtn_->setIcon(happyIcon_);
    } else if (solver_->isSolving()) {
        smileyBtn_->setIcon(surpriseIcon_);
    } else {
        smileyBtn_->setIcon(smileIcon_);
    }

    // Robot icon
    if (solver_->isVisible()) {
        robotBtn_->setIcon(board_->stopped() ? robotRIcon_ : robotRIcon_);
    } else {
        robotBtn_->setIcon(robotLIcon_);
    }

    // Timer control
    if (!uiTimer_->isActive() && board_->started()) {
        uiTimer_->start();
    } else if (uiTimer_->isActive() && board_->stopped()) {
        uiTimer_->stop();
        timePane_->setValue(static_cast<int>(std::round(board_->timeUsed())));
    }

    // Recalculate window size when board dimensions change
    setFixedSize(centralWidget()->sizeHint());
}

void MainWindow::restartGame() {
    board_->restart(false);
    solver_->reset();
}

void MainWindow::resetDifficulty(int rows, int cols, int mines) {
    board_->reset(rows, cols, mines);
    solver_->reset();
}

} // namespace minesweeper
