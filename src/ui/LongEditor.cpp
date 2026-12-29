#include "LongEditor.h"
#include "Overlay.h"
#include "EditorBar.h"
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QVBoxLayout>
#include <QLabel>

LongEditor::LongEditor(Overlay *canvas,QScreen *display,bool editingPin)
    : QDialog(nullptr,Qt::Window|Qt::WindowStaysOnTopHint|Qt::WindowCloseButtonHint),view(canvas)
{
    setObjectName("longEditor");
    setWindowTitle(editingPin?"Cloudscreen · 长图再编辑":"Cloudscreen · 编辑长截图");
    setAttribute(Qt::WA_QuitOnClose,false);
    setScreen(display);
    auto area=display->availableGeometry();
    auto size=QSize(1050,1000).boundedTo(area.size()-QSize(36,72));
    setFixedSize(size);
    move(area.center()-rect().center());
    setStyleSheet("QDialog#longEditor{background:#edf2f9;} QLabel#tips{color:#455e80;font:13px 'Microsoft YaHei UI'}");
    auto *layout=new QVBoxLayout(this);
    layout->setContentsMargins(8,6,8,6);
    auto *tips=new QLabel(editingPin?"滚轮浏览   ·   Enter 更新贴图   ·   Ctrl+Shift+T 另存新贴图":
                                     "滚轮浏览   ·   Ctrl+T 钉到桌面   ·   Ctrl+S 保存   ·   Ctrl+C 复制");
    tips->setObjectName("tips");
    tips->setAlignment(Qt::AlignCenter);
    layout->addWidget(tips);
    scroll=new QScrollArea;
    scroll->setObjectName("longCanvas");
    scroll->setAlignment(Qt::AlignHCenter|Qt::AlignTop);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setFocusPolicy(Qt::NoFocus);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    scroll->setStyleSheet("QScrollArea{background:#dee7f3;}");
    layout->addWidget(scroll,1);
    auto *dock=new QWidget;
    dock->setFixedSize(size.width()-16,size.width()<700?124:84);
    layout->addWidget(dock);
    view->setParent(scroll->viewport(),Qt::Widget);
    view->setFocusPolicy(Qt::StrongFocus);
    scroll->setWidget(view);
    connect(view,&Overlay::editorReady,this,[dock,editingPin](EditorBar *bar){
        bar->setParent(dock,Qt::Widget);
        bar->setAttribute(Qt::WA_TranslucentBackground,false);
        bar->docked=true;
        if(!editingPin){
            auto *button=bar->findChild<QToolButton*>("done");
            button->setObjectName("pin");
            button->setIcon(EditorBar::actionIcon(12));
            button->setToolTip("钉到桌面 · Ctrl+T");
            button->setAccessibleName(button->toolTip());
        }
    });
    connect(view,&QDialog::finished,this,[this]{hide();});
}

void LongEditor::openDocument(const PinDocument &document,double start)
{
    layout()->activate();
    int w=qMax(1,qMin(width()-50,qRound(document.base.width()/devicePixelRatioF())));
    int h=qMax(1,qRound(qreal(document.base.height())*w/document.base.width()));
    view->setFixedSize(w,h);
    view->beginReedit(document);
    show();
    scroll->verticalScrollBar()->setValue(qRound(start*scroll->verticalScrollBar()->maximum()));
    raise();
    activateWindow();
    view->setFocus();
}

void LongEditor::reject()
{
    if(!view->isWriting())view->reject();
}
