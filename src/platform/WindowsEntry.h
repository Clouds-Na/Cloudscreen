#pragma once
#include <QAbstractNativeEventFilter>
#include <QObject>
class QWinEventNotifier;

class InstanceGuard final : public QObject {
    Q_OBJECT
public:
    explicit InstanceGuard(const QString &name);
    ~InstanceGuard() override;
    bool valid() const { return handle != nullptr; }
    bool duplicate() const { return existing; }
signals:
    void launchedAgain();
private:
    void *handle = nullptr;
    QWinEventNotifier *notifier = nullptr;
    bool existing = false;
};

class GlobalHotkey final : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT
public:
    static constexpr int Id = 0x4353;
    ~GlobalHotkey() override;
    bool bind();
    void release();
    bool bound() const { return registered; }
    QString description() const;
signals:
    void requested();
private:
    bool nativeEventFilter(const QByteArray &, void *, qintptr *) override;
    bool registered = false;
    unsigned long error = 0;
};
