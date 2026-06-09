#pragma once

#include <QWidget>
#include <QPixmap>
#include <array>

namespace minesweeper {

// LED-style 7-segment digit display (ports DigitPane.java)
class DigitPane : public QWidget {
    Q_OBJECT
public:
    explicit DigitPane(QWidget* parent = nullptr);
    void setValue(int value);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void loadImages();
    std::array<QPixmap, 11> images_; // d0..d10
    QString digits_ = "000";
    static constexpr int DIGIT_WIDTH = 16;
    static constexpr int DIGIT_HEIGHT = 28;
};

} // namespace minesweeper
