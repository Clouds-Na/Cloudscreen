#pragma once
#include "../core/ScrollStitch.h"
#include <QDialog>
#include <QTimer>
#include <functional>

class QLabel;
class QPushButton;
class QFrame;
class QScrollArea;

class ScrollPanel final : public QDialog {
    Q_OBJECT
public:
    using Grab=std::function<QImage()>;
    enum Action { Copy, Save, Pin, Edit };
    explicit ScrollPanel(Grab capture);
    bool begin(QRect area);
    void resume(QString error={});
signals:
    void output(QImage image,Action action);
private:
    bool arrange(QRect area);
    void tick();
    void refresh();
    void message(QString text,bool warning=false);
    void submit(Action action);
    void toggle();
    void reject() override;
    QTimer timer,previewTimer;
    Grab sample;
    ScrollStitch stitch;
    QImage rejected;
    bool writing=false,mismatch=false;
    QLabel *thumb,*dimensions,*hint;
    QFrame *tools;
    QScrollArea *preview;
    QPushButton *undo,*pause;
};
