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
    Tool tool = Tool::Move;
    QColor color = QColor("#eb414e");
    int stroke = 4;
    int fontSize = 28;
    int blockSize = 16;
    int eraserSize = 24;
signals:
    void styleChanged();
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
    QFrame *dividers[2];
    void mousePressEvent(QMouseEvent *e) override;
};
