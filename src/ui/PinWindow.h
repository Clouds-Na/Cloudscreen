#pragma once
#include <QWidget>
#include "../core/Editor.h"

class PinWindow final : public QWidget {
    Q_OBJECT
public:
    explicit PinWindow(QImage image);
    explicit PinWindow(PinDocument document);
    const QImage &image() const { return document.image; }
    const PinDocument &content() const { return document; }
    void commit(PinDocument next);
    void setLongForm(bool on){longForm=on;}
    bool isLongForm() const {return longForm;}
    double scrollRatio() const;

    void present(QRect area, QPoint origin, bool center);
    void saveFinished(const QString &error);
    void setBehavior(int opacity,int step,bool copyOnDouble,bool editOnDouble=false);
    ~PinWindow() override;
    void setInputOptions(bool allow,bool right);
    void setThrough(bool enabled);
    bool through() const {return windowFlags().testFlag(Qt::WindowTransparentForInput);}
signals:
    void editRequested();
    void throughChanged();
    void saveRequested();
    void copyRequested();
private:
    void save();
    void scaleAt(qreal factor, QPointF anchor);
    void place(QPoint origin);
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    void contextMenuEvent(QContextMenuEvent *) override;
    void closeEvent(QCloseEvent *) override;
    PinDocument document;
    QPoint offset;
    qreal zoom=1;
    qreal zoomStep=.2;
    bool doubleCopies=false,doubleEdits=false;
    bool allowThrough=false, rightRestore=true;
    bool saving=false,longForm=false;
    int scrollY=0;
    int scrollRange() const;
    void fitLong(qreal factor);
};
