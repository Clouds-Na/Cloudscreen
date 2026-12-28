#pragma once
#include <QIcon>
#include <QPixmap>

inline QIcon appIcon()
{
    static const QIcon icon=[] {
        const char *images[]={
#include "app_icon.inc"
        };
        QIcon result;
        for (auto data:images) {
            QPixmap pix;
            if (pix.loadFromData(QByteArray::fromBase64(data),"PNG")) result.addPixmap(pix);
        }
        return result;
    }();
    return icon;
}
