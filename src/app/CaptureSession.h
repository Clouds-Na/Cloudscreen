#pragma once
#include "../platform/Desktop.h"
#include <QObject>
#include <functional>
class TestWindow;

class CaptureSession final : public QObject {
public:
    explicit CaptureSession(TestWindow &launcher,
        std::function<QImage(QScreen*)> grab = Desktop::capture,
        std::function<bool(const QImage&)> write = Desktop::copy);
private:
    void start();
    void finish(const QString &message, bool error = false);
    TestWindow &window;
    std::function<QImage(QScreen*)> capture;
    std::function<bool(const QImage&)> copy;
    bool busy = false;
};
