#pragma once
#include <QImage>
#include <functional>
#include <QtGui/qwindowdefs.h>
class QScreen;
class QWidget;

namespace Desktop {
void hideLauncher(QWidget &window);
QImage capture(QScreen *screen);
QImage captureNativeRegion(QSize desktop,QRect pixels);
QImage captureRegion(QScreen *screen,QRect pixels);
using PointerStamp=std::function<void(QImage &)>;
PointerStamp freezePointer();
QList<WId> stackingOrder();
void hideForCapture(QWidget &window);
void syncHiddenWindows();
bool copy(const QImage &image);
}
