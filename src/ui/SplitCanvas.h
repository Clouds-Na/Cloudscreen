#pragma once
#include "../core/SplitGrid.h"
#include <QWidget>
#include <QImage>

class SplitCanvas final : public QWidget {
    Q_OBJECT
public:
    explicit SplitCanvas(QImage image);
    const SplitGrid &grid() const {return history.at(current);}
    bool canUndo() const {return current>0;}
    bool canRedo() const {return current+1<history.size();}
    void setDirection(Qt::Orientation d);
    void select(int index){selected=index;update();}
    void divide(int rows,int columns);
    void step(int delta);
    bool cancelDrag();
    QRect displayRect(QRect pixels) const;
signals:
    void changed();
    void warn(QString message);
private:
    void commit(const SplitGrid &next);
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;
    void updatePointer(QPoint point);
    int pixel(Qt::Orientation d,QPoint point) const;
    int screenAt(Qt::Orientation d,int position) const;
    struct Hit {Qt::Orientation direction=Qt::Horizontal;int index=-1;};
    Hit hitAt(QPoint point) const;
    QImage image;
    QList<SplitGrid> history;
    int current=0,selected=-1,preview=-1;
    Qt::Orientation direction=Qt::Horizontal;
    Hit hovered,drag;
    SplitGrid draft;
    QPoint anchor;
};
