#include <QBuffer>
#include <QFile>
#include <QDataStream>
#include <QImage>
#include <QPainter>
#include <QSvgRenderer>
#include <QTextStream>

// Use the same rasterizations in the Windows shell and the Qt tray.
static int renderAppIcon(const char *source, const char *incPath, const char *icoPath)
{
    QSvgRenderer svg(QString::fromLocal8Bit(source));
    QFile inc(incPath), ico(icoPath);
    if (!svg.isValid() || !inc.open(QIODevice::WriteOnly) || !ico.open(QIODevice::WriteOnly)) return 1;
    QTextStream out(&inc);
    QDataStream stream(&ico);
    stream.setByteOrder(QDataStream::LittleEndian);
    const QList<int> sizes{16,20,24,32,40,48,64,96,128,256};
    stream << quint16(0) << quint16(1) << quint16(sizes.size());
    QByteArray images;
    for (int n:sizes) {
        QImage image(n*4,n*4,QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        svg.render(&painter);
        painter.end();
        QBuffer png;
        if (!png.open(QIODevice::WriteOnly) ||
            !image.scaled(n,n,Qt::IgnoreAspectRatio,Qt::SmoothTransformation).save(&png,"PNG")) return 2;
        out << '"' << png.data().toBase64() << "\",\n";
        stream << quint8(n) << quint8(n) << quint16(0) << quint16(1) << quint16(32)
               << quint32(png.size()) << quint32(6+16*sizes.size()+images.size());
        images.append(png.data());
    }
    out.flush();
    return ico.write(images)==images.size() && out.status()==QTextStream::Ok && stream.status()==QDataStream::Ok ? 0 : 3;
}

// Compile icon assets into the executable without a runtime SVG plugin.
int main(int argc, char **argv)
{
    if (argc==5 && QByteArray(argv[1])=="--app") return renderAppIcon(argv[2],argv[3],argv[4]);
    if (argc < 3) return 1;
    QFile file(argv[1]);
    if (!file.open(QIODevice::WriteOnly)) return 1;
    QTextStream out(&file);
    for (int i=2; i<argc; ++i) {
        QSvgRenderer svg(QString::fromLocal8Bit(argv[i]));
        if (!svg.isValid()) return 2;
        QImage image(88,88,QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::transparent);
        QPainter painter(&image);
        svg.render(&painter);
        painter.end();
        QBuffer png;
        if (!png.open(QIODevice::WriteOnly) || !image.save(&png,"PNG")) return 3;
        out << '"' << png.data().toBase64() << "\",\n";
    }
    return 0;
}
