#pragma once
#include "../core/Editor.h"
#include "../platform/WindowDetector.h"
#include <QHash>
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
    QRect highlighted() const { return selected; }
    bool isWriting() const {return writing;}
    void beginReedit(const PinDocument &pin);
    PinDocument pinDocument() const { return doc.pinDocument(frame); }
    void resumeEditing(QString message={});
    void setSplitting(bool on);
    void copyFailed();
    void setScreenWidth(bool enabled){screenWidth=enabled;}
    void setAssist(bool guides,bool magnifier,bool doubleCopy,QList<WindowDetector::Target> windows,
                   bool snap=true,WindowDetector::Query lookup=WindowDetector::query);
    void outputFailed(QString message);
    void setAppearance(bool dimensions,int transparency){
        showDimensions=dimensions;
        shadeAlpha=qRound(255*(100-transparency)/100.);
        update();
    }
    QPoint selectionOrigin() const { return mapToGlobal(displayBox().topLeft().toPoint()); }
signals:
    void splitRequested();
    void scrollRequested(QRect pixels,QRect globalArea);
    void editorReady(EditorBar *bar);
    void copyRequested();
    void saveRequested();
    void pinRequested();
    void doneRequested();
private:
    enum class Drag { None, Initial, Move, Resize, Draw, TextMove, Objects, Marquee, Crop };
    QSet<int> picked;
    QList<Mark> originalMarks;
    int control=-1;
    bool peek=false, constrain=false;
    QPointF lastPointer;
    void bindOperations();
    void selectObjects(QSet<int> ids);
    void drawObjects(QPainter &p) const;
    void transformObjects(QPointF pos);
    void operate(int op);
    bool objectPress(QMouseEvent *e);
    bool objectKey(QKeyEvent *e);
    QPoint constrainedPoint(QPoint start,QPoint end,Tool tool) const;
    QPointF displayPoint(QPoint pt) const;
    QList<QPoint> knobs(const Mark &m) const;
    void keyReleaseEvent(QKeyEvent *) override;
    void focusOutEvent(QFocusEvent *) override;
    void edit();
    void sync();
    void abortDrag();
    void dragTo(QPointF pos);

    enum class Output { Copy, Save, Pin, Done, Split };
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
    bool screenWidth=false, editingNote=false;
    void applyWidth(Mark &m,int preset) const;
    int textIndex = -1;
    QPoint textAnchor;
    QRect selected;
    QPointF anchor;
    QPoint handle;
    Drag drag=Drag::None;
    std::optional<Mark> preview;
    bool quick;
    bool reedit=false;
    bool guides=false, magnifier=false, doubleCopy=true;
    QList<WindowDetector::Target> windows;
    WindowDetector::Query lookup;
    QHash<int,QList<QRect>> regionCache;
    int hovered=-1,loading=-1;
    QString appLabel;
    QList<QRect> layers;
    int level=0;
    bool pending=false,emptyHint=false;
    bool snapEdges=false,altHeld=false;
    Qt::Edges snapped;
    QPointF dragPointer;
    void hoverWindow(QPointF pos);
    void switchLevel(bool back);
    void chooseLayer(int direction);
    QString regionLabel() const;
    QRect alignedBox(QRect raw,Qt::Edges edges);
    bool event(QEvent *event) override;
    QPointF pointer;
    QRect candidate;
    QPoint sample(QPointF pos) const;
    QRect lensBox() const;
    QRegion assistRegion() const;
    void trackPointer(QPointF pos);
    void drawAssist(QPainter &p) const;
    bool showDimensions=true;
    int shadeAlpha=128;
    QString error;
    bool writing = false;
    bool toolbarFlipped = false;
};
