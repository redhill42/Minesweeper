#include "solver_dialog.hpp"
#include "core/board.hpp"
#include "core/i18n.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QGroupBox>
#include <QButtonGroup>
#include <QRadioButton>
#include <QCheckBox>
#include <QLabel>
#include <QEvent>

namespace minesweeper {

SolverDialog::SolverDialog(Board* board, QWidget* parent)
    : QFrame(parent, Qt::Window)
    , board_(board)
{
    setWindowTitle(_LS("Solver"));
    setWindowFlags(Qt::Window | Qt::WindowCloseButtonHint);

    timer_ = new QTimer(this);
    timer_->setInterval(100);
    connect(timer_, &QTimer::timeout, this, &SolverDialog::solve);

    auto* solveBtn = new QPushButton(_LS("Solve"));
    auto* stepBtn  = new QPushButton(_LS("Step"));

    connect(solveBtn, &QPushButton::clicked, this, [this]() {
        if (!isSolving()) {
            timer_->stop();
            timer_->setProperty("action", "solve");
            timer_->start();
        }
    });

    connect(stepBtn, &QPushButton::clicked, this, &SolverDialog::step);

    auto* uncertainPane = createUncertainPane();
    auto* greedyBox   = new QCheckBox(_LS("Greedy"));
    greedyBox->setChecked(greedy_);
    auto* clickOnlyBox = new QCheckBox(_LS("ClickOnly"));
    clickOnlyBox->setChecked(clickOnly_);
    auto* alwaysRunBox = new QCheckBox(_LS("AlwaysRun"));
    alwaysRunBox->setChecked(alwaysRun_);

    connect(greedyBox, &QCheckBox::toggled, this, [this](bool v) { greedy_ = v; });
    connect(clickOnlyBox, &QCheckBox::toggled, this, [this](bool v) { clickOnly_ = v; });
    connect(alwaysRunBox, &QCheckBox::toggled, this, [this](bool v) { alwaysRun_ = v; });

    solveResult_ = new QLabel(" ");

    auto* layout = new QVBoxLayout(this);
    auto* btnRow = new QHBoxLayout();
    btnRow->addWidget(solveBtn);
    btnRow->addWidget(stepBtn);
    layout->addLayout(btnRow);
    layout->addWidget(uncertainPane);
    layout->addWidget(greedyBox);
    layout->addWidget(clickOnlyBox);
    layout->addWidget(alwaysRunBox);
    layout->addSpacing(10);
    layout->addWidget(solveResult_);

    setFixedSize(sizeHint());

    // Follow parent window movements
    if (parent) {
        parent->installEventFilter(this);
    }
}

QWidget* SolverDialog::createUncertainPane() {
    auto* group = new QGroupBox(_LS("Uncertain"));
    auto* layout = new QVBoxLayout(group);
    auto* btnGroup = new QButtonGroup(this);

    struct Entry { Uncertain mode; QString label; };
    std::vector<Entry> entries = {
        {Uncertain::Guess, _LS("Guess")},
        {Uncertain::Cheat, _LS("Cheat")},
        {Uncertain::Pause, _LS("Pause")},
    };

    for (const auto& e : entries) {
        auto* radio = new QRadioButton(e.label);
        radio->setChecked(uncertain_ == e.mode);
        btnGroup->addButton(radio);
        layout->addWidget(radio);
        connect(radio, &QRadioButton::toggled, this, [this, e](bool checked) {
            if (checked) uncertain_ = e.mode;
        });
    }

    return group;
}

void SolverDialog::showEvent(QShowEvent* event) {
    QFrame::showEvent(event);
    stick();
    emit visibilityChanged();
}

void SolverDialog::hideEvent(QHideEvent* event) {
    QFrame::hideEvent(event);
    emit visibilityChanged();
}

bool SolverDialog::eventFilter(QObject* obj, QEvent* event) {
    if (obj == parentWidget() && event->type() == QEvent::Move) {
        if (isVisible()) stick();
    }
    return QFrame::eventFilter(obj, event);
}

bool SolverDialog::isSolving() const {
    return timer_->isActive() && timer_->property("action").toString() == "solve";
}

void SolverDialog::toggle() {
    setVisible(!isVisible());
}

void SolverDialog::stick() {
    if (parentWidget()) {
        QPoint pos = parentWidget()->pos();
        pos.setX(pos.x() + parentWidget()->frameGeometry().width() + 20);
        pos.setY(pos.y());
        move(pos);
    }
}

void SolverDialog::reset() {
    timer_->stop();
    guesses_.clear();
    solved_.clear();
    updateSolveResult();
}

void SolverDialog::solve() {
    solved_.clear();

    QString action = timer_->property("action").toString();
    if (action == "again") {
        if (alwaysRun_) {
            board_->restart(false);
            guesses_.clear();
            solved_.clear();
            timer_->stop();
            timer_->setProperty("action", "solve");
            timer_->start();
        } else {
            timer_->stop();
        }
    } else if (board_->stopped()) {
        updateSolveResult();
        if (alwaysRun_) {
            timer_->stop();
            timer_->setProperty("action", "again");
            timer_->start();
        } else {
            timer_->stop();
        }
    } else if (!board_->started()) {
        board_->randomClick(false);
    } else if (board_->solve(greedy_, clickOnly_, nullptr)) {
        // solver found a move
    } else if (uncertain_ == Uncertain::Pause) {
        timer_->stop();
    } else {
        Cell guess = board_->randomClick(uncertain_ == Uncertain::Cheat);
        if (guess.row >= 0) {
            guesses_.push_back(guess);
        }
    }
}

void SolverDialog::step() {
    solved_.clear();
    if (board_->stopped()) {
        updateSolveResult();
    } else if (!board_->started()) {
        board_->randomClick(false);
    } else if (board_->solve(greedy_, clickOnly_, nullptr)) {
        updateSolveResult();
    } else {
        Cell guess = board_->randomClick(true); // step always cheats
        if (guess.row >= 0) {
            guesses_.push_back(guess);
        }
        updateSolveResult();
    }
}

void SolverDialog::updateSolveResult() {
    if (board_->stopped()) {
        solveResult_->setText(
            QString::fromStdString(_L("SolveResult"))
                .arg(guesses_.size())
                .arg(board_->timeUsed(), 0, 'f', 2));
    } else {
        solveResult_->setText(" ");
    }
}

} // namespace minesweeper
