#include <QBuffer>
#include <QFile>
#include <QImage>
#include <QPainter>
#include <QSvgRenderer>
#include <QTextStream>

// Compile icon assets into the executable without a runtime SVG plugin.
int main(int argc, char **argv)
{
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
