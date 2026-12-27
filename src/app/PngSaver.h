#pragma once
#include <QImage>
#include <QThreadPool>
#include <functional>

class PngSaver final : public QObject {
public:
    enum class Result { Saved, Cancelled, Failed };
    using Callback = std::function<void(Result, QString)>;
    PngSaver() { pool.setMaxThreadCount(1); }
    ~PngSaver() override { pool.waitForDone(); }
    void choose(QWidget *owner, QImage image, Callback done);
    static QString write(const QString &path, const QImage &image);
private:
    QThreadPool pool;
    QString folder;
};
