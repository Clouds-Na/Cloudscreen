#pragma once
#include <QDialog>
#include <QImage>

class Overlay final : public QDialog {
public:
    explicit Overlay(QImage image);
    QImage selection() const { return frame.copy(selected); }

private:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    QImage frame;
    QRect selected;
    QPointF anchor;
    bool dragging = false;
};
