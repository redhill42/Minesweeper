#pragma once

#include <QWidget>
#include <QPixmap>
#include <QColor>
#include <map>
#include <vector>
#include <array>

namespace minesweeper {

class BoardData;

// Renders the minefield grid (ports BoardPane.java)
class BoardPane : public QWidget {
    Q_OBJECT
public:
    static constexpr int CELL_SIZE = 22;

    explicit BoardPane(QWidget* parent = nullptr);
    void setData(const BoardData* data);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    struct ImageEntry {
        QPixmap pixmap;
        bool loaded = false;
    };

    void loadImage(int id, const QString& name);
    std::array<ImageEntry, 128> images_;
    const BoardData* data_ = nullptr;
};

} // namespace minesweeper
