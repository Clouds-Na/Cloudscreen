#include "PngSaver.h"
#include <QDateTime>
#include <QFileDialog>
#include <QPointer>
#include <QSaveFile>
#include <QStandardPaths>

QString PngSaver::write(const QString &path, const QImage &image)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return file.errorString();
    if (!image.save(&file,"PNG")) return "PNG 编码失败或磁盘空间不足";
    if (!file.commit()) return file.errorString();
    return {};
}

void PngSaver::choose(QWidget *owner, QImage image, Callback done)
{
    if (image.isNull()) {
        done(Result::Failed,"无法生成图片");
        return;
    }
    if (folder.isEmpty()) folder=QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    const auto name=QDateTime::currentDateTime().toString("'C_Screen_'yyyyMMdd_HHmmss'.png'");
    auto *dialog=new QFileDialog(owner,"另存为 PNG",QDir(folder).filePath(name),"PNG 图片 (*.png)");
    dialog->setAcceptMode(QFileDialog::AcceptSave);
    dialog->setDefaultSuffix("png");
    dialog->setWindowModality(Qt::WindowModal);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog,&QDialog::finished,this,[this,dialog,guard=QPointer<QWidget>(owner),image,done](int code){
        if (!guard) return;
        if (code!=QDialog::Accepted) {
            done(Result::Cancelled,{});
            return;
        }
        const QString path=dialog->selectedFiles().value(0);
        if (QFileInfo(path).suffix().compare("png",Qt::CaseInsensitive)!=0) {
            done(Result::Failed,"请使用 .png 扩展名");
            return;
        }
        folder=QFileInfo(path).absolutePath();
        guard->setCursor(Qt::BusyCursor);
        // Only the immutable image and path are accessed by the worker.
        pool.start([this,path,image,guard,done]{
            const QString error=write(path,image);
            QMetaObject::invokeMethod(this,[guard,done,error]{
                if (!guard) return;
                guard->unsetCursor();
                done(error.isEmpty()?Result::Saved:Result::Failed,error);
            },Qt::QueuedConnection);
        });
    });
    dialog->open();
}
