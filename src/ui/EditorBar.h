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
    Tool tool = Tool::Move;
    QColor color = QColor("#eb414e");
    int stroke = 4;
signals:
    void toolChanged();
    void cancelRequested();
    void copyRequested();
private:
    std::array<QToolButton*,9> actions;
    QWidget *styles;
    QFrame *dividers[2];
    void mousePressEvent(QMouseEvent *e) override;
};
