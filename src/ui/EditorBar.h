#pragma once
#include "../core/Editor.h"
#include <QFrame>
#include <QToolButton>
#include <array>

class EditorBar final : public QFrame {
    Q_OBJECT
public:
    EditorBar(QUndoStack &history,QWidget *parent,bool reedit=false);
    static QIcon editIcon();
    static QIcon splitIcon();
    static QIcon actionIcon(int index);
    void place(QRect box,bool flipped=false);
    void select(Tool value);
    void selectionStyle(const Mark *mark);
    void setLensing(bool on);
    enum Operation { Duplicate, Delete, Clear, Front, Back, Crop, Fork, Loupe, Number, Callout };
    bool cropMode=false,docked=false;
    void textStyle(QColor ink,int size);
    void restoreStyle(QColor ink,int width,int size);
    void restoreTools(QString last,int block,QColor defaultInk);
    Tool tool = Tool::Move;
    QColor color = QColor("#eb414e");
    int stroke = 4;
    int fontSize = 28;
    int blockSize = 16;
    int eraserSize = 24;
signals:
    void toolPicked(QString name);
    void styleChanged();
    void command(Operation op);
    void restyle(QColor color,int width,int size);
    void preferenceChanged(QColor color,int width,int size);
    void historyRequested(bool redo);
    void toolChanged();
    void cancelRequested();
    void pinRequested();
    void doneRequested();
    void saveRequested();
    void scrollRequested();
    void splitRequested();
    void copyRequested();
private:
    std::array<QToolButton*,16> actions;
    QToolButton *scroll=nullptr;
    QToolButton *split=nullptr;
    bool objectStyle=false, textStyleMode=false;
    QAction *lensAction=nullptr;
    QWidget *styles;
    QWidget *maskStyles;
    QWidget *eraseStyles;
    QList<QToolButton*> weights;
    QList<QToolButton*> colors;
    QList<QToolButton*> sizes;
    QToolButton *custom=nullptr;
    QList<QToolButton*> blocks;
    QFrame *dividers[2];
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
};
