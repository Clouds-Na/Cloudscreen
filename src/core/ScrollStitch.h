#pragma once
#include <QImage>
#include <QHash>
#include <QList>
#include <optional>

class ScrollStitch {
public:
    enum Result { Added, Revisited, Unchanged, Mismatch, Limit, Failed };
    static constexpr qint64 maxPixels=24000000;
    Result append(const QImage &image);
    bool undo();
    bool canUndo() const {return !history.isEmpty();}
    QSize size() const {return {last.width(),last.height()+bottom.y()-top.y()};}
    QImage render() const;
    QImage preview(QSize bounds) const;
private:
    // Coordinates are relative to the first viewport. Only the two ends
    // can change. The cursor may be anywhere between them.
    struct Edge {
        QImage frame;
        double position=0;
        int cut=0;
        int y() const {return qRound(position);}
    };
    struct Checkpoint {Edge previous; bool above;};
    Edge top,bottom;
    QList<Checkpoint> history;
    QList<QImage> strips;
    QImage last;
    QHash<quint64,int> profile;
    double cursor=0;
    std::optional<double> relocate(const QImage &frame,bool checkEnds) const;
    template<class Visit> void visitSlices(Visit visit) const {
        visit(top.frame,0,top.cut);
        for(const auto &part:strips)visit(part,0,part.height());
        visit(bottom.frame,bottom.cut,bottom.frame.height()-bottom.cut);
    }
};
