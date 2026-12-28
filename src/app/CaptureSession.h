#pragma once
#include "../platform/Desktop.h"
#include "PngSaver.h"
#include <QSet>
#include <QObject>
#include <functional>
#include <QPointer>
#include <QTimer>
class Overlay;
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
    PinWindow *pin(PinDocument document,QPoint origin,bool center);
    void reedit(PinWindow *window);
    void bindPreferences(Overlay *view);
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
    void finish(const QString &message, bool error = false);
    QTimer timer;
    QPointer<Overlay> overlay;
    std::function<QImage(QScreen*)> capture;
    std::function<bool(const QImage&)> copy;
    bool active = false;
    bool quickCopy = false;
};
