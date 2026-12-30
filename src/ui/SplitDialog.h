#pragma once
#include "../app/PngSaver.h"
#include <QDialog>

class SplitCanvas;
class QScrollArea;
class QSpinBox;
class QLabel;
class QListWidget;
class QToolButton;
class Settings;

class SplitDialog final : public QDialog {
    Q_OBJECT
public:
    using Copy = std::function<bool(const QImage&)>;
    enum Origin { Standalone, Reedit, Capture };
    SplitDialog(QImage image,Copy copy,Settings *settings,Origin origin);
    ~SplitDialog() override;
    void reject() override;
    void saveTo(const QString &directory);
private:
    void refresh();
    void copySelected();
    void chooseFolder();
    void adjustCanvas();
    void focusPiece(int index);
    void outputReady();
    void message(QString text,bool error=false);
    void resizeEvent(QResizeEvent *event) override;

    QImage image;
    Copy copy;
    Settings *settings;
    SplitCanvas *canvas=nullptr;
    QScrollArea *area;
    QToolButton *widthMode,*whole,*undo,*redo,*clear,*save,*open,*files,*single,*finish=nullptr;
    QSpinBox *rows,*cols;
    QLabel *status,*title,*hint;
    QListWidget *tiles;
    PngSaver::Batch batch;
    bool saving=false;
    QThreadPool worker;
};
