#pragma once
#include <QImage>
#include <QThreadPool>
#include "../core/SplitGrid.h"
#include <functional>

class PngSaver final : public QObject {
    Q_OBJECT
public:
    enum class Result { Saved, Cancelled, Failed };
    using Callback = std::function<void(Result, QString)>;
    PngSaver() { pool.setMaxThreadCount(1); }
    ~PngSaver() override { pool.waitForDone(); }
    void choose(QWidget *owner, QImage image, Callback done);
    static QString write(const QString &path, const QImage &image);
    static QString writeNew(const QString &directory,const QString &base,const QImage &image);
    struct Batch {QString folder; QStringList files; QString error;};
    static Batch writePieces(const QString &parent,const QImage &image,const SplitGrid &grid);
    void queueAutoSave(const QImage &image);
    class Settings *settings=nullptr;
signals:
    void manualCopyRequested(QImage image);
    void automaticFinished(QString error);
private:
    qsizetype queuedBytes=0;
    int queuedImages=0;
    QThreadPool pool;
    QString folder;
};
