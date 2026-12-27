#pragma once
#include <QImage>
#include <QPainter>
#include <QUndoStack>

enum class Tool { Move, Rect, Ellipse, Line, Arrow };
struct Mark {
    Tool tool;
    QPoint a, b;
    QColor color;
    int width;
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
    void paint(QPainter &p) const;
    QImage render(const QImage &frame) const;
};
