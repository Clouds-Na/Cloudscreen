#pragma once
#include "../core/Editor.h"
#include <QDialog>
#include <optional>

class EditorBar;
class QPlainTextEdit;
class QShortcut;
class Overlay final : public QDialog {
    Q_OBJECT
public:
    explicit Overlay(QImage image, bool quick=false);
    QImage selection() const { return doc.render(frame); }
    QSize selectionSize() const { return doc.crop.size(); }
    void copyFailed();
    void outputFailed(QString message);
    QPoint selectionOrigin() const { return mapToGlobal(displayBox().topLeft().toPoint()); }
signals:
    void copyRequested();
    void saveRequested();
    void pinRequested();
private:
    enum class Drag { None, Initial, Move, Resize, Draw, TextMove };
    void edit();
    void sync();
    void abortDrag();
    void dragTo(QPointF pos);

    enum class Output { Copy, Save, Pin };
    void submit(Output output);
    void copyNow() { submit(Output::Copy); }
    void beginText(QPoint pos, int index=-1);
    void finishText(bool commit);
    void updateTextStyle();
    bool eventFilter(QObject *obj,QEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void refreshCursor();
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
    QPlainTextEdit *input = nullptr;
    QShortcut *flip = nullptr;
    int textIndex = -1;
    QPoint textAnchor;
    QRect selected;
    QPointF anchor;
    QPoint handle;
    Drag drag=Drag::None;
    std::optional<Mark> preview;
    bool quick;
    QString error;
    bool writing = false;
    bool toolbarFlipped = false;
};
