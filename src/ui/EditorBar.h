#pragma once
#include "../core/Editor.h"
#include <QFrame>
#include <QToolButton>
#include <array>

class EditorBar final : public QFrame {
    Q_OBJECT
public:
    EditorBar(QUndoStack &history,QWidget *parent);
    void place(QRect box);
    void select(Tool value);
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
    void preferenceChanged(QColor color,int width,int size);
    void historyRequested(bool redo);
    void toolChanged();
    void cancelRequested();
    void pinRequested();
    void saveRequested();
    void copyRequested();
private:
    std::array<QToolButton*,15> actions;
    QWidget *styles;
    QWidget *maskStyles;
    QWidget *eraseStyles;
    QList<QToolButton*> weights;
    QList<QToolButton*> colors;
    QList<QToolButton*> sizes;
    QToolButton *custom=nullptr;
    QList<QToolButton*> blocks;
    QFrame *dividers[2];
    void mousePressEvent(QMouseEvent *e) override;
};
