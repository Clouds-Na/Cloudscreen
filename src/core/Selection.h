#pragma once
#include <QRectF>
#include <QtMath>

// Map both edges independently. Rounding a width separately can shift the far edge.
inline QRect pixelBounds(QPointF a, QPointF b, QSize view, QSize image)
{
    if (view.isEmpty() || image.isEmpty()) return {};
    auto edge = [](qreal x, int extent, int pixels) {
        if (x <= 0) return 0;
        if (x >= extent - 1) return pixels;
        return qRound(x * pixels / extent);
    };
    auto point = [&](QPointF p) {
        return QPointF(edge(p.x(), view.width(), image.width()),
                       edge(p.y(), view.height(), image.height()));
    };
    return QRectF(point(a), point(b)).normalized().toRect();
}
