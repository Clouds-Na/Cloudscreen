#pragma once
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QSet>
#include <QUndoStack>

enum class Tool { Move, Rect, Ellipse, Line, Arrow, Mosaic, Text, Pen, Eraser, Number, Callout };
struct Mark {
    Tool tool;
    QPoint a, b;
    QColor color;
    int width;
    QPolygon points;
    QString text;
    bool solid = false;
    QImage tiles;
    int id=0, number=0;
    QPainterPath holes;
    qreal strokePixels=0;
    int wrapWidth=300;
    bool hasNote() const {return tool==Tool::Number && !text.isEmpty();}
    QRect bubble() const;
    void fitNote(QRect crop,bool place);
    qreal penWidth() const {return strokePixels>0?strokePixels:width;}
    bool ordinary() const { return tool!=Tool::Mosaic && tool!=Tool::Eraser; }
    QRect bounds() const;
    QRect inkBounds() const;
    void translate(QPoint delta);
    bool hit(QPoint point,int radius) const;
    void drawInk(QPainter &p) const;
    void prepareMask(const QImage &frame);
    QFont font() const;
    QRect textBounds() const;
    bool valid() const;
    void draw(QPainter &p) const;
};

// A pin stores replayable data, never commands referencing a destroyed editor.
struct PinDocument {
    struct Slot { int index; Mark mark; };
    struct Step { QList<Slot> before,after; };
    QImage base, image;
    QList<Step> steps;
    int cursor=0;
    static PinDocument fromImage(const QImage &image);
};

class Editor {
    mutable QImage cachedInk;
    bool cacheEnabled=false;
    bool croppedBase=false;
    int nextId=1;
public:
    QRect crop;
    QList<Mark> marks;
    QUndoStack history;

    void add(Mark mark);
    void change(QList<Mark> next);
    int nextNumber() const;
    int hit(QPoint pos,int radius) const;
    void invalidate() { cachedInk={}; }
    void adjust(QRect next);
    void replaceText(int index, const Mark &mark);
    int textAt(QPoint pos) const;
    QImage layer(QRect region, const Mark *preview=nullptr, int hidden=-1, bool masksOnly=false) const;
    QImage render(const QImage &frame) const;
    PinDocument pinDocument(const QImage &frame) const;
    void restore(const PinDocument &pin);
    bool covered(QRect area) const;
    void enablePreviewCache();
};
