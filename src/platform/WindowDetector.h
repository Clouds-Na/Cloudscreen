#pragma once
#include <QList>
#include <QRect>
#include <QString>
#include <functional>

class QObject;
namespace WindowDetector {
struct Target {
    QRect bounds;
    quintptr handle=0;
    quint32 pid=0;
    QRect full;
};
// Frozen primary-screen pixel bounds, front to back.
QList<Target> snapshot(QSize pixels);
QString appName(const Target &window);
bool unchanged(const Target &window);
using Callback=std::function<void(QList<QRect>)>;
using Query=std::function<void(const Target &,QObject *,Callback)>;
void query(const Target &window,QObject *owner,Callback done);
int runQuery(const char *handle,const char *pid);
}
