#pragma once
#include <QList>
#include <QRect>

// Cuts are interior boundaries in source pixels. The pixel at x belongs
// to the piece on its right, the pixel at y to the piece below.
class SplitGrid {
public:
    static constexpr int maxPieces=400;
    explicit SplitGrid(QSize size): pixels(size) {}
    int rows() const { return int(ys.size())+1; }
    int columns() const { return int(xs.size())+1; }
    int count() const { return rows()*columns(); }
    QSize size() const { return pixels; }
    const QList<int> &cuts(Qt::Orientation direction) const {
        return direction==Qt::Horizontal ? ys : xs;
    }
    bool divide(int rows,int columns);
    bool insert(Qt::Orientation direction,int position);
    bool move(Qt::Orientation direction,int index,int position);
    bool remove(Qt::Orientation direction,int index);
    QRect piece(int index) const;
    bool operator==(const SplitGrid &other) const {
        return pixels==other.pixels && xs==other.xs && ys==other.ys;
    }
private:
    int extent(Qt::Orientation direction) const {
        return direction==Qt::Horizontal ? pixels.height() : pixels.width();
    }
    QSize pixels;
    QList<int> xs,ys;
};
