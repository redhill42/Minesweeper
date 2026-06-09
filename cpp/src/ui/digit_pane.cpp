#include "digit_pane.hpp"
#include <QPainter>

namespace minesweeper {

DigitPane::DigitPane(QWidget* parent)
    : QWidget(parent)
{
    loadImages();
    setFixedSize(3 * DIGIT_WIDTH, DIGIT_HEIGHT);
}

QSize DigitPane::sizeHint() const {
    return {3 * DIGIT_WIDTH, DIGIT_HEIGHT};
}

void DigitPane::loadImages() {
    for (int i = 0; i <= 10; i++) {
        QString path = QString(":/images/d%1.gif").arg(i);
        images_[i] = QPixmap(path).scaled(DIGIT_WIDTH, DIGIT_HEIGHT,
                                           Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }
}

void DigitPane::setValue(int value) {
    if (value < 0) {
        int absVal = std::min(-value, 99);
        digits_ = QString::number(absVal);
        if (digits_.length() == 1) digits_ = "0" + digits_;
        digits_ = ":" + digits_; // ':' = '9'+1, corresponds to minus sign image d10
    } else {
        int val = std::min(value, 999);
        digits_ = QString::number(val);
        while (digits_.length() < 3)
            digits_ = "0" + digits_;
    }
    update();
}

void DigitPane::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    for (int i = 0; i < digits_.length(); i++) {
        int idx = digits_[i].unicode() - '0';
        if (idx >= 0 && idx <= 10) {
            painter.drawPixmap(i * DIGIT_WIDTH + 1, 1, images_[idx]);
        }
    }
}

} // namespace minesweeper
