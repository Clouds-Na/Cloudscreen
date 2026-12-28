#include "PngSaver.h"
#include "Settings.h"
#include <QDateTime>
#include <QFileDialog>
#include <QPointer>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryFile>

QString PngSaver::write(const QString &path, const QImage &image)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) return file.errorString();
    if (!image.save(&file,"PNG")) return "PNG 编码失败或磁盘空间不足";
    if (!file.commit()) return file.errorString();
    return {};
}

QString PngSaver::writeNew(const QString &directory,const QString &base,const QImage &image)
{
    if(directory.isEmpty() || !QDir::isAbsolutePath(directory) || !QFileInfo(directory).isDir())
        return "默认保存目录不可用，请检查文件存储设置。";
    QDir folder(directory);
    QTemporaryFile file(folder.filePath(".Cloudscreen-XXXXXX"));
    if(!file.open())return file.errorString();
    if(!image.save(&file,"PNG") || !file.flush())return "无法写入 PNG，请检查磁盘空间。";
    file.close();
    // Rename without replacing any existing screenshot, even on a naming race.
    for(int i=0;i<1000;++i){
        const auto target=folder.filePath(base+(i?QString("_%1").arg(i):QString())+".png");
        if(file.rename(target)){
            file.setAutoRemove(false);
            return {};
        }
        if(!QFileInfo::exists(target))return file.errorString();
    }
    return "同名图片过多，请检查默认保存目录。";
}

void PngSaver::queueAutoSave(const QImage &image)
{
    if(!settings || !settings->get().autoSave)return;
    const auto bytes=image.sizeInBytes();
    if(queuedImages>=16 || queuedBytes+bytes>128*1024*1024){
        emit automaticFinished("待保存的图片过多，请稍后重试。");
        return;
    }
    const auto dir=settings->defaultDirectory();
    const auto base=QDateTime::currentDateTime().toString("'Cloudscreen_'yyyyMMdd_HHmmss_zzz");
    queuedBytes+=bytes;
    ++queuedImages;
    pool.start([this,image,bytes,dir,base]{
        const auto error=writeNew(dir,base,image);
        QMetaObject::invokeMethod(this,[this,error,bytes]{
            queuedBytes-=bytes;
            --queuedImages;
            emit automaticFinished(error);
        },Qt::QueuedConnection);
    });
}

void PngSaver::choose(QWidget *owner, QImage image, Callback done)
{
    if (image.isNull()) {
        done(Result::Failed,"无法生成图片");
        return;
    }
    if (settings) folder=settings->initialDirectory();
    else if (folder.isEmpty()) folder=QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    const auto name=QDateTime::currentDateTime().toString("'Cloudscreen_'yyyyMMdd_HHmmss'.png'");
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
        guard->setCursor(Qt::BusyCursor);
        // Only the immutable image and path are accessed by the worker.
        const bool alsoCopy=settings && settings->get().copyAfterSave;
        pool.start([this,path,image,guard,done,alsoCopy]{
            const QString error=write(path,image);
            QMetaObject::invokeMethod(this,[this,path,guard,done,error,alsoCopy,image]{
                if(error.isEmpty()){
                    folder=QFileInfo(path).absolutePath();
                    if(settings)settings->savedIn(folder);
                    if(alsoCopy)emit manualCopyRequested(image);
                }
                if (!guard) return;
                guard->unsetCursor();
                done(error.isEmpty()?Result::Saved:Result::Failed,error);
            },Qt::QueuedConnection);
        });
    });
    dialog->open();
}
