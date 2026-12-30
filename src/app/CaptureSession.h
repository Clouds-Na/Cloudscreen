#pragma once
#include "../platform/Desktop.h"
#include "PngSaver.h"
#include <QSet>
#include <QObject>
#include <functional>
#include <QPointer>
#include <QTimer>
class Overlay;
class ScrollPanel;
class LongEditor;
class PinWindow;
struct PinDocument;

class CaptureSession final : public QObject {
    Q_OBJECT
public:
    static constexpr int MenuDelayMs = 45;
    explicit CaptureSession(std::function<QImage(QScreen*)> grab = Desktop::capture,
        std::function<bool(const QImage&)> write = Desktop::copy);
    ~CaptureSession() override;
    bool busy() const { return active; }
    void start(int delayMs, bool quick = false);
    void stop();
    bool pinClipboard();
    void splitImage(QImage image,PinWindow *source=nullptr);
    void togglePins();
    bool hasThroughPins() const;
    void restoreInput();
    bool pinsHidden() const { return !hiddenPins.isEmpty(); }
    void setSettings(class Settings *prefs);
signals:
    void completed(const QString &message, bool error);
    void outputWarning(QString message);
    void pinsChanged();
private:
    void showSplit(QImage image,Overlay *editor,PinWindow *source,bool captureMode);
    QPointer<class SplitDialog> splitter;
    PinWindow *pin(PinDocument document,QPoint origin,bool center,bool longForm=false);
    void editLong(const PinDocument &document,PinWindow *target=nullptr);
    QPointer<LongEditor> longEditor;
    void reedit(PinWindow *window);
    void bindPreferences(Overlay *view,bool captureMode=false);
    PngSaver saver;
    Settings *settings=nullptr;
    QSet<PinWindow*> pins;
    QSet<PinWindow*> hiddenPins;
    QList<PinWindow*> suspendedPins;
    void suspendPins();
    void restorePins();
    void configurePin(PinWindow *pin);
    QString outcome;
    void takeSnapshot();
    void startScroll(QRect pixels,QRect area);
    void finish(const QString &message, bool error = false);
    QTimer timer;
    QPointer<Overlay> overlay;
    QPointer<ScrollPanel> scrolling;
    std::function<QImage(QScreen*)> capture;
    std::function<bool(const QImage&)> copy;
    bool active = false;
    bool quickCopy = false;
};
