#pragma once
#include <QImage>
#include <QHash>
#include <QList>

class ScrollStitch {
public:
    enum Result { Added, Unchanged, Mismatch, Limit, Failed };
    static constexpr qint64 maxPixels=24000000;
    Result append(const QImage &image);
    bool undo();
    bool canUndo() const {return !history.isEmpty();}
    QSize size() const {return {last.width(),height};}
    QImage render() const;
    QImage preview(QSize bounds) const;
private:
    struct Checkpoint {QImage frame; int start,height;};
    QList<Checkpoint> history;
    QList<QImage> strips;
    QImage last;
    QHash<quint64,int> profile;
    int start=0,height=0;
};
