#pragma once
#include <QWidget>
#include <QImage>

class PinWindow final : public QWidget {
    Q_OBJECT
public:
    explicit PinWindow(QImage image);
    const QImage &image() const { return source; }
    void present(QRect area, QPoint origin, bool center);
    void saveFinished(const QString &error);
    void setBehavior(int opacity,int step,bool copyOnDouble);
signals:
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
    const QImage source;
    QPoint offset;
    qreal zoom=1;
    qreal zoomStep=.2;
    bool doubleCopies=false;
    bool saving=false;
};
