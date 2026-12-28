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

#include <QKeySequence>
#include <QMap>
#include <array>
#include <functional>

enum Action { DefaultCapture, EditCapture, QuickCapture, PinClipboard, TogglePins, ActionCount };
using Shortcuts=std::array<QKeySequence,ActionCount>;

class GlobalHotkey final : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT
public:
    static constexpr int Id=0x4353;
    enum class Backend { Windows, Isolated };
    explicit GlobalHotkey(Backend backend=Backend::Windows):native(backend==Backend::Windows){}
    ~GlobalHotkey() override;
    static QString validate(const Shortcuts &keys);
    QString bindAvailable(const Shortcuts &keys);
    QString replace(const Shortcuts &keys,const std::function<QString()> &persist);
    void release();
    Shortcuts active() const;
    int idFor(Action action) const;
signals:
    void requested(Action action);
private:
    struct Binding { QKeySequence key; Action action; };
    bool nativeEventFilter(const QByteArray &,void *,qintptr *) override;
    QString change(const Shortcuts &,const std::function<QString()> &,bool partial);
    QMap<int,Binding> bindings;
    int next=Id;
    bool filtering=false;
    const bool native;
};
