#pragma once
#include "../core/Editor.h"
#include <QDialog>
#include <optional>

class EditorBar;
class Overlay final : public QDialog {
    Q_OBJECT
public:
    explicit Overlay(QImage image, bool quick=false);
    QImage selection() const { return doc.render(frame); }
    QSize selectionSize() const { return doc.crop.size(); }
    void copyFailed();
signals:
    void copyRequested();
private:
    enum class Drag { None, Initial, Move, Resize, Draw };
    void edit();
    void sync();
    void abortDrag();
    void dragTo(QPointF pos);

    void copyNow();
    QRectF displayBox() const;
    QRect badge(const QRectF &box, QString *text = nullptr) const;
    void changeSelection(const QRect &next);
    QPoint pixel(QPointF point) const;
    QPoint handleAt(QPointF point) const;
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    QImage frame;
    Editor doc;
    EditorBar *bar = nullptr;
    QRect selected;
    QPointF anchor;
    QPoint handle;
    Drag drag=Drag::None;
    std::optional<Mark> preview;
    bool quick;
    bool failed = false;
    bool writing = false;
    bool toolbarFlipped = false;
};
