#pragma once
#include <QImage>
#include <QPainter>
#include <QUndoStack>

enum class Tool { Move, Rect, Ellipse, Line, Arrow, Mosaic, Text, Pen, Eraser };
struct Mark {
    Tool tool;
    QPoint a, b;
    QColor color;
    int width;
    QPolygon points;
    QString text;
    bool solid = false;
    QImage tiles;
    void prepareMask(const QImage &frame);
    QFont font() const;
    QRect textBounds() const;
    bool valid() const;
    void draw(QPainter &p) const;
};

class Editor {
public:
    QRect crop;
    QList<Mark> marks;
    QUndoStack history;

    void add(Mark mark);
    void adjust(QRect next);
    void replaceText(int index, const Mark &mark);
    int textAt(QPoint pos) const;
    QImage layer(QRect region, const Mark *preview=nullptr, int hidden=-1) const;
    QImage render(const QImage &frame) const;
};
