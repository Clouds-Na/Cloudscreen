#pragma once
#include <QList>
#include <QRect>

namespace WindowDetector {
// Frozen primary-screen pixel bounds, front to back.
QList<QRect> snapshot(QSize pixels);
}
