#pragma once
#include "../platform/Desktop.h"
#include <QObject>
#include <functional>
#include <QPointer>
#include <QTimer>
class Overlay;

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
signals:
    void completed(const QString &message, bool error);
private:
    void takeSnapshot();
    void finish(const QString &message, bool error = false);
    QTimer timer;
    QPointer<Overlay> overlay;
    std::function<QImage(QScreen*)> capture;
    std::function<bool(const QImage&)> copy;
    bool active = false;
    bool quickCopy = false;
};
