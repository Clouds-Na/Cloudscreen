#pragma once
#include <QImage>
class QScreen;
class QWidget;

namespace Desktop {
void hideLauncher(QWidget &window);
QImage capture(QScreen *screen);
bool copy(const QImage &image);
}
