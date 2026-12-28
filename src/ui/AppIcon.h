#pragma once
#include <QIcon>
#include <QPainter>

inline QIcon appIcon()
{
    QIcon icon;
    for (int size : {16, 20, 24, 32, 48, 64}) {
        QPixmap image(size, size);
        image.fill(Qt::transparent);
        QPainter p(&image);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(size / 32., size / 32.);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#1454c2"));
        p.drawRoundedRect(QRectF(0,0,32,32), 8, 8);
        p.setPen(QPen(Qt::white, 3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        for (int i=0; i<4; ++i) {
            p.drawLine(7, 12, 7, 7);
            p.drawLine(7, 7, 12, 7);
            p.translate(32,0);
            p.rotate(90);
        }
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#65f5d3"));
        p.drawEllipse(QPointF(16,16), 3.5, 3.5);
        p.end();
        icon.addPixmap(image);
    }
    return icon;
}
