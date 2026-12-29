#pragma once
#include "../core/ScrollStitch.h"
#include <QDialog>
#include <QTimer>
#include <functional>
#include <memory>
class RegionReader;
enum class ScrollJob;

class QLabel;
class QPushButton;
class QFrame;


class ScrollPanel final : public QDialog {
    Q_OBJECT
public:
    using Grab=std::function<QImage()>;
    enum Action { Copy, Save, Pin, Edit };
    explicit ScrollPanel(Grab capture);
    ~ScrollPanel() override;
    // The callback must be safe to run without the GUI thread.
    void useThreadedCapture(QSize pixels,Grab capture);
    bool begin(QRect area);
    void resume(QString error={});
signals:
    void output(QImage image,Action action);
private:
    bool arrange(QRect area);
    void tick();
    void consume(const QImage &frame);
    void finishCapture(ScrollJob job);
    void readerFinished();
    void setPaused(bool paused);
    void deliver(QImage image,Action action);
    void report(ScrollStitch::Result result);
    void showThumbnail(QImage image);
    void refresh();
    void message(QString text,bool warning=false);
    void submit(Action action);
    void toggle();
    void reject() override;
    QTimer timer,previewTimer;
    Grab sample;
    ScrollStitch stitch;
    std::unique_ptr<RegionReader> reader;
    Action pending=Copy;
    bool finishing=false;
    QImage rejected;
    bool writing=false,mismatch=false;
    QLabel *thumb,*hint;
    QFrame *tools;
    QRect previewBounds;
    QPushButton *undo,*pause;
};
