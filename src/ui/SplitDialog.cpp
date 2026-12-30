#include "SplitDialog.h"
#include "SplitCanvas.h"
#include "EditorBar.h"
#include "AppIcon.h"
#include "../app/Settings.h"
#include <QtWidgets>

namespace {
QIcon guideIcon(Qt::Orientation d)
{
    QPixmap pix(80,80);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor("#24436b"),6));
    p.drawRoundedRect(8,8,64,64,8,8);
    p.setPen(QPen(QColor("#e84655"),6,Qt::DashLine));
    if(d==Qt::Horizontal)p.drawLine(0,40,80,40);
    else p.drawLine(40,0,40,80);
    return QIcon(pix);
}

QToolButton *button(QBoxLayout *layout,QString id,QString label,QIcon icon={})
{
    auto b=new QToolButton;
    b->setObjectName(id);
    b->setText(label);
    b->setAccessibleName(label);
    b->setIcon(icon);
    b->setIconSize({19,19});
    b->setToolButtonStyle(icon.isNull()?Qt::ToolButtonTextOnly:
                          label.isEmpty()?Qt::ToolButtonIconOnly:Qt::ToolButtonTextBesideIcon);
    b->setCursor(Qt::PointingHandCursor);
    b->setMinimumHeight(32);
    layout->addWidget(b);
    return b;
}

QIcon thumbnail(const QImage &image,QRect source)
{
    QPixmap pix(132,92);
    pix.fill(QColor("#e4ebf5"));
    QPainter p(&pix);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QRect target(QPoint(),source.size().scaled(pix.size(),Qt::KeepAspectRatio).expandedTo({1,1}));
    target.moveCenter(pix.rect().center());
    p.drawImage(target,image,source);
    return QIcon(pix);
}
}

SplitDialog::SplitDialog(QImage source,Copy writer,Settings *prefs,Origin origin)
    :image(std::move(source)),copy(std::move(writer)),settings(prefs)
{
    setObjectName("splitDialog");
    setWindowTitle(QString("Cloudscreen · 图片分割    %1 × %2 px").arg(image.width()).arg(image.height()));
    setWindowIcon(appIcon());
    setWindowFlags(Qt::Window|Qt::WindowMaximizeButtonHint|Qt::WindowMinimizeButtonHint|Qt::WindowCloseButtonHint);
    setAttribute(Qt::WA_QuitOnClose,false);
    setWindowModality(Qt::ApplicationModal);
    image.setDevicePixelRatio(1);
    setStyleSheet(R"(
        QDialog#splitDialog {background:#fff;}
        QWidget {font:13px 'Microsoft YaHei UI'; color:#243957;}
        QToolButton {padding:0 8px; border:1px solid transparent; border-radius:6px;background:transparent;}
        QToolButton:hover {background:#edf3fc;}
        QToolButton:checked {background:#e5efff;color:#164da9;border-color:#afcbff;}
        QToolButton:disabled {color:#a3afbf;}
        QToolButton:pressed {background:#c6dcff;}
        QToolButton[role="preset"] {background:#eef4fd;color:#1f529e;}
        QToolButton[role="preset"]:hover {background:#dceaff;}
        QToolButton[role="preset"]:disabled {background:#f3f6fa;color:#8b9cb2;}
        QToolButton[role="primary"] {background:#235acb;color:#fff;font-weight:bold;padding:0 14px;}
        QToolButton[role="primary"]:hover {background:#154cba;}
        QToolButton[role="primary"]:disabled {background:#ccd8e9;color:#fff;}
        QSpinBox {background:#fff;border:1px solid #ccd7e7;border-radius:5px;min-height:30px;}
        QSpinBox:focus {border-color:#5087ec;}
        QScrollArea#splitArea {background:#e4ebf5;border:0;}
        QScrollBar:vertical {background:#edf2f8;width:15px;margin:0;}
        QScrollBar::handle:vertical {background:#95aaca;min-height:34px;margin:2px 3px;border-radius:4px;}
        QScrollBar::handle:vertical:hover {background:#5c82bd;}
        QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0;}
        QScrollBar::add-page:vertical,QScrollBar::sub-page:vertical {background:transparent;}
        QLabel[role="heading"] {font-weight:bold;font-size:14px;}
        QLabel#hint {background:#e4ebf5;color:#465e80;font-size:12px;padding:5px 0;}
        QListWidget {background:#fff;outline:0;border:0;}
        QListWidget::item {padding:5px 3px;border:1px solid transparent;border-radius:6px;}
        QListWidget::item:hover {background:#f1f5fb;}
        QListWidget::item:selected {background:#eaf2ff;border-color:#afcbff;color:#154797;}
        QFrame[role="rule"] {background:#dee6f1;border:none;}
    )");
    auto root=new QVBoxLayout(this);
    root->setContentsMargins(0,0,0,0);
    root->setSpacing(0);
    auto rule=[](QBoxLayout *row){
        auto line=new QFrame;
        line->setProperty("role","rule");
        line->setFixedHeight(1);
        row->addWidget(line);
    };
    auto top=new QHBoxLayout;
    top->setContentsMargins(10,9,10,9);
    top->setSpacing(4);
    root->addLayout(top);
    auto h=button(top,"horizontal","横线",guideIcon(Qt::Horizontal));
    auto v=button(top,"vertical","竖线",guideIcon(Qt::Vertical));
    auto group=new QButtonGroup(this);
    for(auto b:{h,v}){b->setCheckable(true);group->addButton(b);}
    h->setChecked(true);
    top->addSpacing(8);
    undo=button(top,"undoCut",{},EditorBar::actionIcon(9));
    redo=button(top,"redoCut",{},EditorBar::actionIcon(10));
    undo->setToolTip("撤销分割 · Ctrl+Z");
    redo->setToolTip("重做分割 · Ctrl+Y");
    undo->setAccessibleName("撤销分割");
    redo->setAccessibleName("重做分割");
    clear=button(top,"clearCuts","清空");
    top->addStretch();
    widthMode=button(top,"fitWidth","适宽");
    whole=button(top,"fitAll","全图");
    auto zoom=new QButtonGroup(this);
    for(auto b:{widthMode,whole}){b->setCheckable(true);zoom->addButton(b);}
    widthMode->setChecked(true);
    rule(root);

    auto body=new QHBoxLayout;
    body->setSpacing(0);
    root->addLayout(body,1);
    auto left=new QVBoxLayout;
    left->setSpacing(0);
    body->addLayout(left,1);
    area=new QScrollArea;
    area->setObjectName("splitArea");
    area->setAlignment(Qt::AlignCenter);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setFocusPolicy(Qt::NoFocus);
    left->addWidget(area,1);
    hint=new QLabel("移动预览  ·  点击加线  ·  拖动调整  ·  右键删除");
    hint->setObjectName("hint");
    hint->setAlignment(Qt::AlignCenter);
    left->addWidget(hint);

    auto panel=new QWidget;
    panel->setFixedWidth(228);
    body->addWidget(panel);
    auto side=new QVBoxLayout(panel);
    side->setContentsMargins(12,12,12,6);
    side->setSpacing(8);
    auto heading=new QLabel("快速等分");
    heading->setProperty("role","heading");
    side->addWidget(heading);
    auto presets=new QHBoxLayout;
    side->addLayout(presets);
    auto six=button(presets,"six","上下六等分");
    auto nine=button(presets,"nine","九宫格");
    six->setEnabled(image.height()>=6);
    nine->setEnabled(image.width()>=3 && image.height()>=3);
    for(auto b:{six,nine}){
        b->setProperty("role","preset");
        b->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    }
    auto fields=new QHBoxLayout;
    fields->setSpacing(4);
    side->addLayout(fields);
    auto input=[&](QString name,int max,QString suffix){
        auto box=new QSpinBox;
        box->setObjectName(name);
        box->setRange(1,qMin(max,SplitGrid::maxPieces));
        box->setSuffix(suffix);
        box->setButtonSymbols(QAbstractSpinBox::NoButtons);
        box->setAlignment(Qt::AlignCenter);
        box->setToolTip("输入数量或用方向键微调");
        box->setAccessibleName(suffix);
        box->setMinimumWidth(0);
        box->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        fields->addWidget(box,1);
        return box;
    };
    rows=input("rows",image.height()," 行");
    cols=input("cols",image.width()," 列");
    auto apply=button(fields,"applyGrid","等分");
    apply->setToolTip("按行列重新等分，可撤销");
    rule(side);
    title=new QLabel;
    title->setProperty("role","heading");
    title->setObjectName("tileCount");
    side->addWidget(title);
    tiles=new QListWidget;
    tiles->setObjectName("pieces");
    tiles->setIconSize({66,46});
    tiles->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tiles->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    tiles->setUniformItemSizes(true);
    tiles->setMinimumHeight(54);
    tiles->setToolTip("单击定位原图，双击复制此块");
    side->addWidget(tiles,1);
    single=button(side,"copyTile","复制选中图片");
    single->setToolTip("复制所选图片 · Ctrl+C");
    single->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    single->setProperty("role","preset");
    rule(root);
    auto bottom=new QHBoxLayout;
    bottom->setContentsMargins(10,9,12,9);
    bottom->setSpacing(5);
    root->addLayout(bottom);
    auto close=button(bottom,"back",origin==Standalone?"关闭":"返回编辑");
    status=new QLabel;
    status->setObjectName("splitStatus");
    status->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    status->setWordWrap(true);
    bottom->addWidget(status,1);
    open=button(bottom,"openFolder","打开目录");
    files=button(bottom,"copyFiles","复制全部文件");
    files->setToolTip("复制已保存的 PNG 文件，可粘贴到支持文件的聊天窗口或文件夹");
    save=button(bottom,"savePieces","保存全部");
    save->setProperty("role","primary");
    save->setMinimumHeight(36);
    save->setToolTip("新建独立文件夹，按顺序保存 PNG · Ctrl+S");
    if(origin==Capture){
        finish=button(bottom,"finishSplit","完成",EditorBar::actionIcon(15));
        finish->setToolTip("直接结束本次截图，保留已复制或保存的结果");
        finish->setStyleSheet("QToolButton{background:#088768;color:white;}QToolButton:hover{background:#069c76;}");
        finish->setMinimumHeight(36);
        connect(finish,&QToolButton::clicked,this,&QDialog::accept);
    }

    canvas=new SplitCanvas(image);
    area->setWidget(canvas);
    canvas->setFixedSize(1,1);
    connect(canvas,&SplitCanvas::changed,this,&SplitDialog::refresh);
    connect(canvas,&SplitCanvas::warn,this,[this](QString text){message(text,true);});
    connect(h,&QToolButton::clicked,this,[this]{canvas->setDirection(Qt::Horizontal);});
    connect(v,&QToolButton::clicked,this,[this]{canvas->setDirection(Qt::Vertical);});
    connect(undo,&QToolButton::clicked,this,[this]{canvas->step(-1);});
    connect(redo,&QToolButton::clicked,this,[this]{canvas->step(1);});
    connect(clear,&QToolButton::clicked,this,[this]{canvas->divide(1,1);});
    connect(six,&QToolButton::clicked,this,[this]{canvas->divide(6,1);});
    connect(nine,&QToolButton::clicked,this,[this]{canvas->divide(3,3);});
    connect(apply,&QToolButton::clicked,this,[this]{canvas->divide(rows->value(),cols->value());});
    connect(widthMode,&QToolButton::clicked,this,&SplitDialog::adjustCanvas);
    connect(whole,&QToolButton::clicked,this,&SplitDialog::adjustCanvas);
    connect(tiles,&QListWidget::currentRowChanged,this,&SplitDialog::focusPiece);
    connect(tiles,&QListWidget::itemDoubleClicked,this,[this]{copySelected();});
    connect(single,&QToolButton::clicked,this,&SplitDialog::copySelected);
    connect(close,&QToolButton::clicked,this,&QDialog::reject);
    connect(save,&QToolButton::clicked,this,&SplitDialog::chooseFolder);
    connect(open,&QToolButton::clicked,this,[this]{
        if(!QDesktopServices::openUrl(QUrl::fromLocalFile(batch.folder)))message("无法打开目录",true);
    });
    connect(files,&QToolButton::clicked,this,[this]{
        QList<QUrl> urls;
        for(const auto &file:batch.files){
            if(!QFileInfo::exists(file)){message("部分文件已移走，请重新保存",true);return;}
            urls<<QUrl::fromLocalFile(file);
        }
        auto data=new QMimeData;
        data->setUrls(urls);
        auto clipboard=QApplication::clipboard();
        clipboard->setMimeData(data);
        bool ok=clipboard->ownsClipboard() || clipboard->mimeData()==data;
        message(ok?QString("已复制 %1 个文件").arg(urls.size()):QString("复制失败，请重试"),!ok);
    });
    undo->setShortcut(QKeySequence::Undo);
    redo->setShortcut(QKeySequence("Ctrl+Y"));
    single->setShortcut(QKeySequence::Copy);
    refresh();
    resize(QSize(1060,778).boundedTo(screen()->availableGeometry().size()-QSize(40,80)));
}

SplitDialog::~SplitDialog()
{
    worker.waitForDone();
}

void SplitDialog::reject()
{
    if(!saving && !canvas->cancelDrag())QDialog::reject();
}

void SplitDialog::message(QString text,bool error)
{
    status->setStyleSheet(error?"color:#be3745;":"color:#45678b;");
    status->setText(text);
}

void SplitDialog::refresh()
{
    const auto &grid=canvas->grid();
    const int n=grid.count();
    batch={};
    files->hide();
    open->hide();
    if(finish)finish->hide();
    rows->setValue(grid.rows());
    cols->setValue(grid.columns());
    undo->setEnabled(canvas->canUndo());
    redo->setEnabled(canvas->canRedo());
    clear->setEnabled(n>1);
    save->setEnabled(n>1);
    title->setText(n>1?QString("分割结果  ·  %1 张").arg(n):QString("分割结果"));
    save->setText(n>1?QString("保存全部 (%1)").arg(n):QString("保存全部"));
    save->setShortcut(QKeySequence::Save);
    message(n>1?"从左到右、从上到下编号，保存为 PNG":"选择等分或在图上加线，原图保持不变");
    QSignalBlocker block(tiles);
    tiles->clear();
    tiles->setEnabled(n>1);
    if(n==1){
        auto empty=new QListWidgetItem("添加分割线后\n在这里预览图片",tiles);
        empty->setTextAlignment(Qt::AlignCenter);
        empty->setFlags(Qt::NoItemFlags);
        empty->setForeground(QColor("#69809b"));
    }else{
        for(int i=0;i<n;++i){
            auto rect=grid.piece(i);
            auto label=QString("%1.png\n%2 × %3").arg(i+1,3,10,QChar('0')).arg(rect.width()).arg(rect.height());
            auto item=new QListWidgetItem(thumbnail(image,rect),label,tiles);
            item->setToolTip("单击定位，双击复制 "+label.section('\n',0,0));
        }
    }
    single->setEnabled(false);
}

void SplitDialog::resizeEvent(QResizeEvent *event)
{
    QDialog::resizeEvent(event);
    adjustCanvas();
}

void SplitDialog::adjustCanvas()
{
    if(!canvas)return;
    auto bounds=area->contentsRect().size()-QSize(24,20);
    if(bounds.isEmpty())return;
    if(widthMode->isChecked())bounds.rwidth()-=area->verticalScrollBar()->sizeHint().width();
    double scale=qMin(2.,double(qMax(1,bounds.width()))/image.width());
    if(whole->isChecked())scale=qMin(scale,double(bounds.height())/image.height());
    auto bar=area->verticalScrollBar();
    double center=bar->maximum()>0?(bar->value()+area->viewport()->height()/2.)/canvas->height():0;
    scale=qMin(scale,1000000./image.height());
    canvas->setFixedSize((image.size()*scale).expandedTo({1,1}));
    if(tiles->currentRow()>=0)focusPiece(tiles->currentRow());
    else bar->setValue(qRound(center*canvas->height()-area->viewport()->height()/2.));
}

void SplitDialog::focusPiece(int index)
{
    single->setEnabled(index>=0 && canvas->grid().count()>1);
    canvas->select(index);
    if(index<0)return;
    auto cell=canvas->displayRect(canvas->grid().piece(index));
    int margin=qMax(10,(area->viewport()->height()-cell.height())/2);
    area->verticalScrollBar()->setValue(cell.y()-margin);
}

void SplitDialog::copySelected()
{
    const int i=tiles->currentRow();
    if(i<0 || canvas->grid().count()<2)return;
    auto piece=image.copy(canvas->grid().piece(i));
    bool ok=!piece.isNull() && copy(piece);
    if(ok)outputReady();
    message(ok?QString("已复制第 %1 张图片").arg(i+1):QString("复制失败，请重试"),!ok);
}

void SplitDialog::outputReady()
{
    if(finish)finish->show();
}

void SplitDialog::chooseFolder()
{
    if(saving || canvas->grid().count()<2)return;
    auto initial=settings?settings->initialDirectory():QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    auto dialog=new QFileDialog(this,"选择保存位置 · 将新建分割文件夹",initial);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setFileMode(QFileDialog::Directory);
    dialog->setOption(QFileDialog::ShowDirsOnly);
    connect(dialog,&QFileDialog::fileSelected,this,&SplitDialog::saveTo);
    dialog->open();
}

void SplitDialog::saveTo(const QString &directory)
{
    if(saving || directory.isEmpty() || canvas->grid().count()<2)return;
    saving=true;
    setEnabled(false);
    setCursor(Qt::BusyCursor);
    message("正在保存分割图片…");
    worker.start([this,source=image,grid=canvas->grid(),directory]{
        auto result=PngSaver::writePieces(directory,source,grid);
        QMetaObject::invokeMethod(this,[this,result,directory]{
            batch=result;
            saving=false;
            setEnabled(true);
            unsetCursor();
            open->setVisible(!batch.folder.isEmpty());
            open->setToolTip(QDir::toNativeSeparators(batch.folder));
            files->setVisible(batch.error.isEmpty());
            if(!batch.error.isEmpty()){message(batch.error,true);return;}
            outputReady();
            if(settings)settings->savedIn(directory);
            message(QString("已保存 %1 张 PNG").arg(batch.files.size()));
        },Qt::QueuedConnection);
    });
}
