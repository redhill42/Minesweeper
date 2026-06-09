#include "board_pane.hpp"
#include "core/board_data.hpp"
#include <QPainter>

namespace minesweeper {

BoardPane::BoardPane(QWidget* parent)
    : QWidget(parent)
{
    // Load tile images by character code
    for (int i = 0; i <= 8; i++) {
        loadImage('0' + i, QString::number(i));
    }
    loadImage(' ', "blank");
    loadImage('x', "mine");
    loadImage('X', "boomed");
    loadImage('m', "flag");
    loadImage('w', "strike");

    setMinimumSize(CELL_SIZE * 9, CELL_SIZE * 9);
}

QSize BoardPane::sizeHint() const {
    if (data_) {
        auto field = data_->getField();
        if (!field.empty()) {
            int rows = static_cast<int>(field.size());
            int cols = static_cast<int>(field[0].size());
            return {CELL_SIZE * cols, CELL_SIZE * rows};
        }
    }
    return {CELL_SIZE * 9, CELL_SIZE * 9};
}

void BoardPane::loadImage(int id, const QString& name) {
    // Try gif first, then png
    QString path = ":/images/" + name + ".gif";
    QPixmap pm(path);
    if (pm.isNull()) {
        path = ":/images/" + name + ".png";
        pm = QPixmap(path);
    }
    if (!pm.isNull()) {
        images_[id].pixmap = pm.scaled(CELL_SIZE, CELL_SIZE,
                                        Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        images_[id].loaded = true;
    }
}

void BoardPane::setData(const BoardData* data) {
    data_ = data;
    update();
}

void BoardPane::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    if (!data_) return;

    const auto& field = data_->getField();
    if (field.empty()) return;

    int rows = static_cast<int>(field.size());
    int cols = static_cast<int>(field[0].size());
    int startx = (width() - cols * CELL_SIZE) / 2;
    int starty = (height() - rows * CELL_SIZE) / 2;

    // Draw tiles
    for (int i = 0; i < rows; i++) {
        for (int j = 0; j < cols; j++) {
            int code = field[i][j];
            if (images_[code].loaded) {
                painter.drawPixmap(startx + j * CELL_SIZE,
                                   starty + i * CELL_SIZE,
                                   images_[code].pixmap);
            }
        }
    }

    // Draw color overlays (solver highlights)
    const auto& colorMap = data_->getColorMap();
    for (const auto& entry : colorMap) {
        painter.setBrush(entry.first);
        painter.setPen(Qt::NoPen);
        for (const auto& cell : entry.second) {
            painter.drawRect(startx + cell.col * CELL_SIZE,
                            starty + cell.row * CELL_SIZE,
                            CELL_SIZE, CELL_SIZE);
        }
    }
}

} // namespace minesweeper
