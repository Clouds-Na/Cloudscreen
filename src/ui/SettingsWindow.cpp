#include "SettingsWindow.h"
#include "AppIcon.h"
#include "../app/Settings.h"
#include <QtWidgets>
#include <algorithm>

namespace {
const char *icons[]={
#include "settings_icons.inc"
};

QPixmap glyph(int id,QColor ink)
{
    const QString key="Cloudscreen/"+QString::number(id)+ink.name();
    QPixmap pix;
    if (QPixmapCache::find(key,&pix)) return pix;
    pix.loadFromData(QByteArray::fromBase64(icons[id]),"PNG");
    QPainter p(&pix);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(pix.rect(),ink);
    p.end();
    QPixmapCache::insert(key,pix);
    return pix;
}

QLabel *label(QString text,QString role="body")
{
    auto *l=new QLabel(text);
    l->setObjectName(role);
    return l;
}

// QKeySequenceEdit normally clears its previous value on the first modifier.
// Publish only a completed chord, or an explicit clear.
class ShortcutField final : public QKeySequenceEdit {
public:
    using QKeySequenceEdit::QKeySequenceEdit;
    bool event(QEvent *event) override {
        if(event->type()==QEvent::KeyRelease)return true;
        if(event->type()!=QEvent::KeyPress)return QKeySequenceEdit::event(event);
        auto *e=static_cast<QKeyEvent*>(event);
        if(e->isAutoRepeat())return true;
        switch(e->key()){
        case Qt::Key_Control: case Qt::Key_Shift: case Qt::Key_Alt:
        case Qt::Key_Meta: case Qt::Key_AltGr: case Qt::Key_unknown:
            return true;
        case Qt::Key_Escape: clearFocus();return true;
        case Qt::Key_Backspace: case Qt::Key_Delete:
            if(!e->modifiers()){clear();return true;}
            break;
        case Qt::Key_Tab: case Qt::Key_Backtab:
            return QKeySequenceEdit::event(event);
        }
        setKeySequence(QKeySequence(e->keyCombination()));
        return true;
    }
};

class ChoiceBox final : public QComboBox {
    void paintEvent(QPaintEvent *e) override {
        QComboBox::paintEvent(e);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor("#526682"),1.6,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        p.translate(width()-16,height()/2.);
        p.drawPolyline(QPolygonF{{-4,-2},{0,2},{4,-2}});
    }
    void wheelEvent(QWheelEvent *e) override {
        if(view()->isVisible())QComboBox::wheelEvent(e);
        else e->ignore();
    }
};

class Switch final : public QAbstractButton {
public:
    explicit Switch(QString title){
        setCheckable(true);
        setAccessibleName(title);
        setFixedSize(44,28);
        setCursor(Qt::PointingHandCursor);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(isChecked()?"#265ee5":"#bac5d5"));
        p.drawRoundedRect(2,3,40,22,11,11);
        p.setBrush(Qt::white);
        p.drawEllipse(isChecked()?23:5,6,16,16);
        if (hasFocus()) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QColor("#6996fc"));
            p.drawRoundedRect(0,1,43,26,13,13);
        }
    }
};

// Draw a miniature capture, so the two release behaviours are legible at a glance.
class Mode final : public QAbstractButton {
    bool quick;
public:
    explicit Mode(bool fast):quick(fast){
        setText(fast?"快速截图":"截图并编辑");
        setObjectName(fast?"quickMode":"editMode");
        setCheckable(true);
        setMinimumWidth(192);
        setFixedHeight(166);
        setCursor(Qt::PointingHandCursor);
    }
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        const QColor blue("#235edc");
        p.setPen(QPen(isChecked()?blue:QColor(hasFocus()||underMouse()?"#96b3ee":"#dce3ef"),isChecked()?2:1));
        p.setBrush(QColor(isChecked()?"#f6f9ff":"#ffffff"));
        p.drawRoundedRect(rect().adjusted(1,1,-1,-1),13,13);
        p.save();
        p.translate(width()/2-78,12);
        QPainterPath bounds;
        bounds.addRoundedRect(QRectF(0,0,156,78),8,8);
        p.setClipPath(bounds);
        QLinearGradient sky(0,0,156,78);
        sky.setColorAt(0,QColor("#d3e5ff")); sky.setColorAt(1,QColor("#e9f3ff"));
        p.fillRect(0,0,156,78,sky);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#ffbf61"));p.drawEllipse(95,16,17,17);
        QPainterPath ridge;
        ridge.moveTo(0,58);ridge.cubicTo(34,64,49,5,83,35);ridge.cubicTo(117,61,138,32,156,27);
        ridge.lineTo(156,78);ridge.lineTo(0,78);
        p.fillPath(ridge,QColor("#8db2ff"));
        QPainterPath hill;
        hill.moveTo(0,38);hill.cubicTo(51,28,72,88,156,40);hill.lineTo(156,78);hill.lineTo(0,78);
        p.fillPath(hill,QColor("#4377df"));
        p.setPen(QPen(blue,1.5));p.setBrush(Qt::NoBrush);
        p.drawRect(30,10,96,50);
        p.setBrush(Qt::white);
        for (int x:{30,126}) for(int y:{10,60}) p.drawEllipse(QPoint(x,y),3,3);
        p.setPen(Qt::NoPen);
        if(quick){
            p.drawRoundedRect(100,38,36,36,9,9);
            p.drawPixmap(QRect(107,45,22,22),glyph(8,blue));
        } else {
            p.drawRoundedRect(40,52,88,21,5,5);
            int x=45;
            for(int i:{5,6,2,7,8}){
                p.drawPixmap(QRect(x,56,13,13),glyph(i,i==8?blue:QColor("#29416b")));
                x+=16;
            }
        }
        p.restore();
        p.setPen(QPen(isChecked()?blue:QColor("#b6c2d5"),1.5));
        p.setBrush(Qt::white);
        p.drawEllipse(QPoint(width()-24,117),8,8);
        if(isChecked()){p.setBrush(blue);p.drawEllipse(QPoint(width()-24,117),4,4);}
        auto f=font();f.setPixelSize(15);f.setBold(true);p.setFont(f);
        p.setPen(QColor("#152847"));p.drawText(17,122,text());
        f.setPixelSize(12);f.setBold(false);p.setFont(f);
        p.setPen(QColor("#586b86"));p.drawText(17,146,quick?"松开鼠标，直接复制图片":"松开鼠标，显示标注工具栏");
    }
};

QHBoxLayout *row(QVBoxLayout *page,QString title,QString desc={})
{
    auto *frame=new QFrame;
    frame->setObjectName("row");
    auto *line=new QHBoxLayout(frame);
    line->setContentsMargins(17,12,17,12);
    auto *words=new QVBoxLayout;
    words->setSpacing(4);
    words->addWidget(label(title,"strong"));
    if(!desc.isEmpty()){
        auto *detail=label(desc,"muted");
        detail->setWordWrap(true);
        words->addWidget(detail);
    }
    line->addLayout(words,1);
    page->addWidget(frame);
    return line;
}
}

QIcon SettingsWindow::iconFor(int index)
{
    static constexpr int symbols[PageCount]={0,1,9,2,10,3,4};
    if(index<0 || index>=PageCount)return {};
    index=symbols[index];
    QIcon icon;
    for(int n:{18,24,27,36,48}){
        icon.addPixmap(glyph(index,QColor("#526682")).scaled(n,n,Qt::KeepAspectRatio,Qt::SmoothTransformation));
        icon.addPixmap(glyph(index,QColor("#1d56cc")).scaled(n,n,Qt::KeepAspectRatio,Qt::SmoothTransformation),QIcon::Normal,QIcon::On);
    }
    return icon;
}

SettingsWindow::SettingsWindow(Settings *prefs)
{
    setWindowTitle(prefs?"Cloudscreen 设置":"Cloudscreen 设置 · 交互预览");
    setWindowIcon(appIcon());
    setObjectName("settingsWindow");
    setMinimumSize(740,495);
    resize(854,626);
    auto area=screen()->availableGeometry();
    resize(size().boundedTo(area.size()-QSize(30,60)));
    setStyleSheet(R"(
        QWidget { font:14px "Microsoft YaHei UI"; color:#172c4b; }
        QWidget#settingsWindow, QStackedWidget, QScrollArea, QWidget#page { background:white; border:none; }
        QFrame#rail { background:#f4f7fc; border-right:1px solid #e1e7f1; }
        QLabel {background:transparent;}
        QLabel#brand { font: bold 19px "Segoe UI"; color:#102749; }
        QLabel#title { font:bold 23px "Microsoft YaHei UI"; }
        QLabel#strong { font-weight:bold; }
        QLabel#muted {font-size:12px; color:#5b6f8c;}
        QLabel#notice {color:#3462ac; font-size:12px; background:#edf4ff; padding:7px 12px; border-radius:7px;}
        QLabel#conflict {color:#ad3b31; font-size:12px;}
        QFrame#row { border:1px solid #dfe6f0; border-radius:11px; background:#fff; }
        QPushButton,QLineEdit { background:white; border:1px solid #d7e0ee; padding:6px 12px; border-radius:7px; }
        QPushButton:hover { background:#f2f6ff; border-color:#a3bdec; }
        QPushButton:focus,QLineEdit:focus { border-color:#4e82e8; }
        QPushButton#nav {text-align:left; padding:0 14px; color:#485d79; border:none; background:transparent; border-radius:9px;}
        QPushButton#nav:hover {background:#eaf0fa;}
        QPushButton#nav:checked {color:#1e56ca; background:#dfeaff; font-weight:bold;}
        QPushButton#link { background:transparent; border:none; color:#225cd6; padding:6px; }
        QPushButton#link:hover { background:#edf4ff; }
        QKeySequenceEdit QLineEdit {background:#f7f9fd; padding:7px;}
        QComboBox {background:#f7f9fe;border:1px solid #d7e0ee;border-radius:7px;padding:6px 10px;min-width:122px;}
        QComboBox:hover {border-color:#729cf2;}
        QComboBox::drop-down {border:none;width:25px;}
        QComboBox::down-arrow {image:none;width:0;height:0;}
        QComboBox QAbstractItemView {background:white;selection-background-color:#dfeaff;selection-color:#224b99;}
        QSlider::groove:horizontal {height:5px;border-radius:2px;background:#dce5f3;}
        QSlider::sub-page:horizontal {background:#2563de;border-radius:2px;}
        QSlider::handle:horizontal {width:14px;margin:-5px 0;border-radius:7px;background:#255bd5;}
        QScrollBar:vertical {width:8px; background:white;}
        QScrollBar::handle:vertical {background:#cbd6e8; border-radius:4px; min-height:24px;}
        QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical {height:0;}
    )");
    auto *root=new QHBoxLayout(this);
    root->setContentsMargins(0,0,0,0);root->setSpacing(0);
    auto *rail=new QFrame;
    rail->setObjectName("rail");
    rail->setFixedWidth(201);
    auto *left=new QVBoxLayout(rail);
    left->setContentsMargins(14,26,14,21);left->setSpacing(6);
    auto *brand=new QHBoxLayout;
    brand->setContentsMargins(12,0,0,20);brand->setSpacing(10);
    auto *logo=new QLabel;
    logo->setPixmap(windowIcon().pixmap({32,32},devicePixelRatioF()));
    brand->addWidget(logo);brand->addWidget(label("Cloudscreen","brand"));brand->addStretch();
    left->addLayout(brand);
    nav=new QButtonGroup(this);
    pages=new QStackedWidget;
    root->addWidget(rail);root->addWidget(pages,1);
    const QStringList names={"常规设置","快捷键","截图设置","标注设置","贴图设置","文件存储","关于"};
    auto page=[&](int i,QString description){
        auto *button=new QPushButton(iconFor(i),"   "+names[i]);
        button->setObjectName("nav"); button->setCheckable(true);
        button->setFixedHeight(43);button->setIconSize({19,19});
        left->addWidget(button);nav->addButton(button,i);
        auto *scroll=new QScrollArea;
        scroll->setWidgetResizable(true);scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        auto *body=new QWidget;body->setObjectName("page");
        auto *layout=new QVBoxLayout(body);
        layout->setContentsMargins(30,24,30,18);layout->setSpacing(11);
        layout->setAlignment(Qt::AlignTop);
        layout->addWidget(label(names[i],"title"));
        layout->addWidget(label(description,"muted"));
        layout->addSpacing(5);
        scroll->setWidget(body);pages->addWidget(scroll);
        return layout;
    };
    auto *general=page(General,"选择截图方式，管理启动行为。");
    general->addWidget(label("默认截图模式","strong"));
    auto *modes=new QHBoxLayout;
    modes->setSpacing(12);
    auto *group=new QButtonGroup(this);
    auto *edit=new Mode(false);
    auto *quick=new Mode(true);
    for(auto *m:{edit,quick}){group->addButton(m);modes->addWidget(m,1);}
    edit->setChecked(true);
    general->addLayout(modes);
    auto choice=[](QVBoxLayout *layout,QString id,QString title,QString desc,QStringList items){
        auto *box=new ChoiceBox;
        box->setObjectName(id);
        box->setAccessibleName(title);
        box->addItems(items);
        row(layout,title,desc)->addWidget(box);
        return box;
    };
    auto percent=[this](QVBoxLayout *layout,QString id,QString title,QString desc,int minimum){
        auto *line=row(layout,title,desc);
        auto *slider=new QSlider(Qt::Horizontal);
        slider->setRange(minimum,100);
        slider->setTracking(false);
        slider->setObjectName(id);
        slider->setAccessibleName(title);
        slider->setFixedWidth(123);
        auto *value=label("","strong");
        value->setFixedWidth(48);
        value->setAlignment(Qt::AlignCenter);
        auto display=[value](int n){value->setText(QString::number(n)+"%");};
        connect(slider,&QSlider::sliderMoved,value,display);
        connect(slider,&QSlider::valueChanged,value,display);
        display(minimum);
        line->addWidget(slider);
        line->addWidget(value);
        return slider;
    };
    auto *leftClick=choice(general,"trayClick","托盘左键","单独设置左键，不改变默认截图快捷键。",
                           {"跟随默认模式","截图并编辑","快速截图"});
    auto toggle=[](QVBoxLayout *layout,QString title,QString desc,bool checked){
        auto *s=new Switch(title);
        s->setChecked(checked);
        row(layout,title,desc)->addWidget(s);
        return s;
    };
    auto *startup=toggle(general,"开机自动启动","登录 Windows 后在后台运行，驻留系统托盘。",false);
    startup->setObjectName("startup");
    auto *loginInfo=label("","muted");
    loginInfo->setWordWrap(true);
    loginInfo->setVisible(prefs!=nullptr);
    general->addWidget(loginInfo);
    auto *reset=new QPushButton("恢复全部默认设置");
    reset->setObjectName("link");
    general->addWidget(reset,0,Qt::AlignRight);
    auto *keys=page(Keys,prefs?"录入后立即生效。按退格键或点 × 清除，冲突时保留原快捷键。":"点击输入框后按下组合键。预览仅检查本页重复，不注册系统热键。");
    const QStringList commands={"默认截图","始终截图并编辑","始终快速截图","从剪贴板贴图","隐藏或恢复全部贴图"};
    const auto defaults=Preferences().keys;
    QList<QKeySequenceEdit*> fields;
    auto *warning=label("","conflict");
    for(int i=0;i<commands.size();++i){
        auto *field=new ShortcutField(QKeySequence(defaults[i]));
        field->setMaximumSequenceLength(1);
        field->setAccessibleName(commands[i]);
        field->setClearButtonEnabled(true);
        field->setFixedWidth(172);
        field->findChild<QLineEdit*>()->setPlaceholderText("未设置");
        fields.append(field);
        row(keys,commands[i])->addWidget(field);
    }
    auto validate=[fields,warning]{
        bool duplicate=false;
        for(auto *f:fields){
            const bool conflict=!f->keySequence().isEmpty() && std::any_of(fields.cbegin(),fields.cend(),
                [f](auto *g){return f!=g && f->keySequence()==g->keySequence();});
            duplicate|=conflict;
            f->setStyleSheet(conflict?"QLineEdit{border:1px solid #dc6256;}":"");
        }
        warning->setVisible(duplicate);
        warning->setText("这组快捷键已被其他操作使用，请换一个组合。");
    };
    for(auto *f:fields) connect(f,&QKeySequenceEdit::keySequenceChanged,this,validate);
    warning->setWordWrap(true);
    keys->addWidget(warning);validate();
    keys->addWidget(label("编辑时可用","strong"));
    auto *editorKeys=label("Ctrl+C  复制     Ctrl+S  保存     Ctrl+T  贴图     Ctrl+Z  撤销     Ctrl+Y  重做     Esc  取消","muted");
    editorKeys->setWordWrap(true);
    keys->addWidget(editorKeys);

    auto *capture=page(Capture,"调整框选时的显示效果。尺寸提示和遮罩不会出现在最终图片中。");
    auto *dimensions=toggle(capture,"显示选区尺寸","隐藏尺寸后，仍会显示错误提示。",true);
    dimensions->setObjectName("showDimensions");
    auto *shade=percent(capture,"shadeTransparency","遮罩透明度","数值越高，选区外的画面越清晰。",0);
    auto *scene=new QLabel;
    scene->setAlignment(Qt::AlignCenter);
    scene->setStyleSheet("background:#f3f7fd;border-radius:12px");
    scene->setMinimumHeight(162);
    capture->addWidget(label("框选预览","strong"));
    capture->addWidget(scene);
    auto paintScene=[=]{
        QPixmap pic(840,300);
        pic.fill(QColor("#cee4ff"));
        QPainter p(&pic);
        p.scale(2,2);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#ffc060"));p.drawEllipse(230,28,33,33);
        QPainterPath hill;
        hill.moveTo(0,87);hill.cubicTo(100,100,145,10,205,70);
        hill.cubicTo(300,128,312,51,420,56);hill.lineTo(420,150);hill.lineTo(0,150);
        p.fillPath(hill,QColor("#80a8ee"));
        hill=QPainterPath();hill.moveTo(0,104);hill.cubicTo(134,42,235,178,420,79);
        hill.lineTo(420,150);hill.lineTo(0,150);
        p.fillPath(hill,QColor("#4878d7"));
        QRect box(107,39,206,90);
        QPainterPath mask;mask.addRect(0,0,420,150);mask.addRect(box);
        p.fillPath(mask,QColor(6,17,35,qRound((100-shade->sliderPosition())*2.55)));
        p.setPen(QPen(QColor("#3184ff"),2));p.setBrush(Qt::NoBrush);p.drawRect(box);
        p.setBrush(Qt::white);
        for(int x:{107,313})for(int y:{39,129})p.drawEllipse(QPoint(x,y),4,4);
        if(dimensions->isChecked()){
            p.setPen(Qt::NoPen);p.setBrush(QColor("#172847"));p.drawRoundedRect(107,9,104,23,5,5);
            p.setPen(Qt::white);p.drawText(QRect(107,9,104,23),Qt::AlignCenter,"206 × 90 px");
        }
        p.end();pic.setDevicePixelRatio(2);scene->setPixmap(pic);
    };
    connect(dimensions,&QAbstractButton::toggled,this,paintScene);
    connect(shade,&QSlider::sliderMoved,this,paintScene);
    connect(shade,&QSlider::valueChanged,this,paintScene);
    capture->addWidget(label("采集内容","strong"));
    auto *includeCursor=toggle(capture,"截图包含鼠标指针","保留截屏瞬间的指针位置和形状。",false);
    includeCursor->setObjectName("includeCursor");
    auto *hidePins=toggle(capture,"截图时隐藏已有贴图","结束或取消后恢复原先可见的贴图。",false);
    hidePins->setObjectName("hidePins");
    capture->addWidget(label("框选与编辑","strong"));
    auto *detectWindows=toggle(capture,"自动识别窗口","单击选窗，Tab 选内部区域，Shift+Tab 返回上一级。",true);
    detectWindows->setObjectName("detectWindows");
    auto *snapEdges=toggle(capture,"吸附窗口边缘","识别窗口时，拖动框选或调整边缘可自动对齐。按住 Alt 暂停吸附。",true);
    snapEdges->setObjectName("snapEdges");
    connect(detectWindows,&QAbstractButton::toggled,snapEdges,&QWidget::setEnabled);
    auto *guides=toggle(capture,"水平与垂直辅助线","跟随鼠标对齐，辅助线不会出现在成图中。",false);
    guides->setObjectName("guides");
    auto *magnifier=toggle(capture,"像素放大镜","放大指针附近的原始像素，方便精确定位。",false);
    magnifier->setObjectName("magnifier");
    auto *doubleCopy=toggle(capture,"双击选区复制","移动工具下双击空白处复制，双击文字仍可编辑。",true);
    doubleCopy->setObjectName("doubleCopy");

    auto *marks=page(Marks,"选择下次截图时要沿用的标注样式。");
    auto *tool=toggle(marks,"记住上次标注工具","临时切回调整模式不会覆盖记忆。",false);
    tool->setObjectName("rememberTool");
    auto *color=toggle(marks,"记住标注颜色","关闭后始终使用下方默认颜色。",true);
    color->setObjectName("rememberColor");
    auto *inkButton=new QPushButton;
    inkButton->setObjectName("defaultColor");
    inkButton->setAccessibleName("选择默认标注颜色");
    row(marks,"默认标注颜色","更改后作为下一次标注的起始色。")->addWidget(inkButton);
    auto setInk=[inkButton](QColor ink){
        QPixmap swatch(20,20);swatch.fill(ink);
        inkButton->setIcon(QIcon(swatch));inkButton->setText("  "+ink.name().toUpper());
        inkButton->setProperty("ink",ink);
    };
    setInk(Preferences().defaultColor);
    auto *mosaic=choice(marks,"mosaic","默认马赛克强度","实心遮盖可在标注工具栏单独选择。",
                        {"弱 · 8 px","中 · 16 px","强 · 32 px"});
    auto *lineMode=choice(marks,"lineMode","线宽模式","固定屏幕线宽时，放大贴图后落笔更细。",{"固定原图线宽","固定屏幕线宽"});
    auto *stroke=toggle(marks,"记住线条粗细","适用于形状、箭头和自由画笔。",true);
    auto *size=toggle(marks,"记住文字大小","关闭后使用 28 像素。",true);
    auto *sample=label("");
    sample->setAlignment(Qt::AlignCenter);
    auto preview=[=]{
        const auto ink=prefs && color->isChecked()?prefs->get().color:inkButton->property("ink").value<QColor>();
        const int font=size->isChecked()?(prefs?prefs->get().fontSize:42):28;
        const int width=stroke->isChecked()?(prefs?prefs->get().width:7):4;
        sample->setText(QString("<span style='color:%1;font-size:%2px'>示例</span>").arg(ink.name()).arg(font));
        sample->setStyleSheet(QString("background:%1;border-radius:6px;border-bottom:%2px solid %3;")
            .arg(ink.lightness()>165?"#253656":"#f5f8fd").arg(width).arg(ink.name()));
    };
    for(auto *s:{color,stroke,size})connect(s,&QAbstractButton::toggled,this,preview);
    sample->setFixedSize(110,76);preview();
    row(marks,"样式预览","预览下次截图的标注颜色、线宽和字号。")->addWidget(sample);

    auto *pins=page(Pins,"复制和保存使用原图分辨率，不受贴图缩放和不透明度影响。");
    auto *opacity=percent(pins,"pinOpacity","贴图不透明度","100% 表示完全不透明。",10);
    auto *step=choice(pins,"zoomStep","滚轮缩放步长","滚动一格时围绕指针缩放。",
                      {"5%","10%","15%","20%","25%","50%"});
    const QList<int> steps={5,10,15,20,25,50};
    auto *allow=toggle(pins,"启用鼠标穿透","在贴图右键菜单中提供入口。关闭时恢复全部贴图。",false);
    auto *right=toggle(pins,"穿透时保留右键菜单","右键取消单张穿透。关闭后请从托盘恢复。",true);
    allow->setObjectName("allowThrough");
    right->setObjectName("rightRestore");
    right->setEnabled(false);
    connect(allow,&QAbstractButton::toggled,right,&QWidget::setEnabled);
    auto *dbl=choice(pins,"doubleClick","双击贴图","也可按 Ctrl+E 再编辑。",{"恢复原始尺寸","复制图片","进入再编辑"});
    auto *jump=new QPushButton("设置快捷键");
    jump->setObjectName("link");
    row(pins,"隐藏或恢复全部贴图","也可通过托盘右键菜单操作。")->addWidget(jump);
    connect(jump,&QPushButton::clicked,this,[=]{nav->button(Keys)->click();fields[TogglePins]->setFocus();});

    row(pins,"再编辑 · Ctrl+E","右键贴图选择再编辑，按 Enter 完成、Esc 取消。贴图关闭前可撤销遮盖，复制和保存仅输出合成图。");

    auto *files=page(Storage,"设置 PNG 保存位置和复制行为。");
    files->addWidget(label("默认保存目录","strong"));
    const auto pictures=QDir::toNativeSeparators(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
    auto *path=new QLineEdit(pictures);
    path->setReadOnly(true);path->setAccessibleName("默认保存目录");
    auto *browse=new QPushButton("浏览…");
    auto *open=new QPushButton("打开目录");
    auto *pathRow=new QHBoxLayout;
    pathRow->addWidget(path,1);pathRow->addWidget(browse);pathRow->addWidget(open);
    files->addLayout(pathRow);
    connect(browse,&QPushButton::clicked,this,[this,path]{
        auto selected=QFileDialog::getExistingDirectory(this,"选择保存目录",path->text());
        if(!selected.isEmpty())path->setText(QDir::toNativeSeparators(selected));
    });
    connect(open,&QPushButton::clicked,this,[this,path]{
        if(!QDir(path->text()).exists() || !QDesktopServices::openUrl(QUrl::fromLocalFile(path->text())))
            QMessageBox::warning(this,"打开目录","无法打开目录，请重新选择。");
    });
    files->addSpacing(5);
    auto *remember=toggle(files,"记住上次保存目录","优先使用上次保存位置，首次保存时使用默认目录。",true);
    auto *automatic=toggle(files,"截图后自动保存","快截或编辑复制成功后，自动写入上方默认目录。",false);
    automatic->setObjectName("autoSave");
    auto *copySaved=toggle(files,"保存后同时复制","手动保存截图或贴图成功后，替换剪贴板内容。",false);
    copySaved->setObjectName("copyAfterSave");
    row(files,"PNG 图片","另存时可以修改文件名。")->addWidget(label("Cloudscreen_20261227_153024.png","muted"));

    auto *about=page(About,"Cloudscreen   /   Windows 桌面截图与标注工具");
    const auto version=prefs?"Cloudscreen    v"+qApp->applicationVersion():QString("Cloudscreen    设置预览");
    row(about,version,"Clouds-Na     ·     MIT License")->addWidget(
        label(QString("Qt %1  ·  %2  ·  GCC %3").arg(qVersion(),QSysInfo::buildCpuArchitecture(),__VERSION__),"muted"));
    auto link=[this,about](QString title,QString suffix){
        auto *go=new QPushButton("在浏览器打开  ↗");
        go->setObjectName("link");
        const QUrl url("https://github.com/Clouds-Na/Cloudscreen"+suffix);
        go->setToolTip(url.toString());
        connect(go,&QPushButton::clicked,this,[this,url]{
            if(!QDesktopServices::openUrl(url))QMessageBox::information(this,"无法打开浏览器",url.toString());
        });
        row(about,title)->addWidget(go);
    };
    link("GitHub 仓库","");
    link("版本与下载","/releases");
    link("问题反馈","/issues");
    link("开源许可","/blob/main/LICENSE");
    link("第三方许可","/blob/main/THIRD_PARTY.md");

    left->addStretch();
    auto *notice=label(prefs?"更改自动保存":"界面预览 · 不保存修改","notice");
    notice->setWordWrap(true);
    if(prefs)notice->setToolTip(prefs->fileName());
    left->addWidget(notice);
    connect(nav,&QButtonGroup::idClicked,pages,&QStackedWidget::setCurrentIndex);
    auto loadExtras=[=](const Preferences &p){
        leftClick->setCurrentIndex(int(p.trayClick));
        dimensions->setChecked(p.showDimensions);
        includeCursor->setChecked(p.includeCursor);
        hidePins->setChecked(p.hidePins);
        detectWindows->setChecked(p.detectWindows);
        snapEdges->setChecked(p.snapEdges);
        guides->setChecked(p.guides);
        magnifier->setChecked(p.magnifier);
        doubleCopy->setChecked(p.doubleCopy);
        shade->setValue(p.shadeTransparency);
        paintScene();
        tool->setChecked(p.rememberTool);
        setInk(p.defaultColor);
        preview();
        mosaic->setCurrentIndex(p.mosaic==8?0:p.mosaic==32?2:1);
        allow->setChecked(p.allowThrough);
        right->setChecked(p.rightRestore);
        lineMode->setCurrentIndex(p.screenWidth?1:0);
        opacity->setValue(p.pinOpacity);
        step->setCurrentIndex(steps.indexOf(p.zoomStep));
        dbl->setCurrentIndex(p.doubleClickEdits?2:p.doubleClickCopies?1:0);
        automatic->setChecked(p.autoSave);
        copySaved->setChecked(p.copyAfterSave);
    };
    loadExtras(Preferences());
    connect(inkButton,&QPushButton::clicked,this,[=]{
        const auto ink=QColorDialog::getColor(inkButton->property("ink").value<QColor>(),this,"选择默认标注颜色");
        if(!ink.isValid())return;
        if(!prefs){setInk(ink);preview();return;}
        auto p=prefs->get();
        p.defaultColor=ink;
        auto error=prefs->apply(p);
        if(!error.isEmpty())QMessageBox::warning(this,"无法修改颜色",error);
    });
    if(prefs){
        auto report=[this,notice](QString error){
            notice->setText(error.isEmpty()?"更改已保存":"更改未保存");
            if(!error.isEmpty())QMessageBox::warning(this,"Cloudscreen 设置",error);
        };
        refreshLogin=[=]{
            const auto state=prefs->login.state();
            startup->setEnabled(state!=LoginStart::Unavailable && state!=LoginStart::Foreign);
            startup->setChecked(state==LoginStart::Current);
            if(state==LoginStart::Moved)
                loginInfo->setText("启动项指向另一份 Cloudscreen。打开此开关可改用当前程序。");
            else if(!startup->isEnabled())
                loginInfo->setText("无法确认同名启动项的归属或权限，请检查 Windows 启动应用。");
            else loginInfo->setText(state==LoginStart::Current?
                "已注册当前程序。若未自动运行，请检查 Windows 设置中的启动应用。":"当前用户未注册登录启动项。");
        };
        reload=[=]{
            QScopedValueRollback<bool> guard(syncing,true);
            const auto &p=prefs->get();
            (p.quick?quick:edit)->setChecked(true);
            color->setChecked(p.rememberColor);
            stroke->setChecked(p.rememberWidth);
            size->setChecked(p.rememberSize);
            remember->setChecked(p.rememberFolder);
            loadExtras(p);
            path->setText(p.folder.isEmpty()?pictures:QDir::toNativeSeparators(p.folder));
            path->setToolTip(path->text());
            const auto active=prefs->hotkeys.active();
            QStringList missed;
            for(int i=0;i<ActionCount;i++){
                QSignalBlocker block(fields[i]);
                fields[i]->setKeySequence(p.keys[i]);
                if(active[i]!=p.keys[i])missed<<p.keys[i].toString();
            }
            validate();
            if(!missed.isEmpty()){
                warning->setText("未能注册 "+missed.join("、")+"。可以更换组合或在托盘重试。");
                warning->show();
            }
            refreshLogin();
            if(!prefs->loadWarning().isEmpty())notice->setText(prefs->loadWarning());
        };
        connect(prefs,&Settings::changed,this,[this]{reload();});
        auto save=[=](Preferences next){
            auto error=prefs->apply(next);
            if(!error.isEmpty())reload();
            report(error);
        };
        auto saveExtras=[=]{
            if(syncing)return;
            auto p=prefs->get();
            p.trayClick=Action(leftClick->currentIndex());
            p.showDimensions=dimensions->isChecked();
            p.includeCursor=includeCursor->isChecked();
            p.hidePins=hidePins->isChecked();
            p.detectWindows=detectWindows->isChecked();
            p.snapEdges=snapEdges->isChecked();
            p.guides=guides->isChecked();
            p.magnifier=magnifier->isChecked();
            p.doubleCopy=doubleCopy->isChecked();
            p.shadeTransparency=shade->value();
            p.rememberTool=tool->isChecked();
            p.mosaic=8<<mosaic->currentIndex();
            p.allowThrough=allow->isChecked();
            p.rightRestore=right->isChecked();
            p.screenWidth=lineMode->currentIndex()==1;
            p.pinOpacity=opacity->value();
            p.zoomStep=steps.at(step->currentIndex());
            p.doubleClickCopies=dbl->currentIndex()==1;
            p.doubleClickEdits=dbl->currentIndex()==2;
            p.autoSave=automatic->isChecked();
            p.copyAfterSave=copySaved->isChecked();
            save(p);
        };
        for(auto *box:{leftClick,mosaic,step,dbl,lineMode})connect(box,&QComboBox::currentIndexChanged,this,saveExtras);
        for(auto *item:{allow,right,dimensions,tool,automatic,copySaved,includeCursor,hidePins,
                        detectWindows,snapEdges,guides,magnifier,doubleCopy})
            connect(item,&QAbstractButton::clicked,this,saveExtras);
        for(auto *slider:{shade,opacity})connect(slider,&QSlider::valueChanged,this,saveExtras);
        connect(group,&QButtonGroup::buttonClicked,this,[=]{
            auto p=prefs->get();
            if(p.quick==quick->isChecked())return;
            p.quick=quick->isChecked();
            save(p);
        });
        connect(startup,&QAbstractButton::clicked,this,[=](bool enabled){
            report(prefs->setStartup(enabled));
        });
        for(auto *item:{color,stroke,size,remember}){
            connect(item,&QAbstractButton::clicked,this,[=]{
                auto p=prefs->get();
                p.rememberColor=color->isChecked();
                p.rememberWidth=stroke->isChecked();
                p.rememberSize=size->isChecked();
                p.rememberFolder=remember->isChecked();
                save(p);
            });
        }
        connect(path,&QLineEdit::textChanged,this,[=](const QString &text){
            if(syncing)return;
            auto p=prefs->get();
            p.folder=QDir::fromNativeSeparators(text);
            save(p);
        });
        for(int i=0;i<fields.size();++i){
            auto *field=fields[i];
            connect(field,&QKeySequenceEdit::keySequenceChanged,this,[=](QKeySequence key){
                if(syncing)return;
                auto p=prefs->get();
                if(key==p.keys[i])return;
                p.keys[i]=key;
                auto error=prefs->apply(p);
                if(!error.isEmpty()){
                    reload();
                    warning->setText(error+"  已保留原设置。");
                    warning->show();
                }
            });
        }
        connect(reset,&QPushButton::clicked,this,[=]{
            if(QMessageBox::question(this,"恢复全部默认设置",
                "恢复所有设置并关闭登录自启和自动保存？已保存的图片不受影响。",
                QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
            const auto error=prefs->apply(Preferences(),true);
            reload();
            report(error);
        });
        reload();
    } else connect(reset,&QPushButton::clicked,this,[=]{
        edit->setChecked(true);
        startup->setChecked(false);
        for(auto *s:{color,stroke,size,remember})s->setChecked(true);
        loadExtras(Preferences());
        path->setText(pictures);
        for(int i=0;i<fields.size();++i)fields[i]->setKeySequence(QKeySequence(defaults[i]));
        QToolTip::showText(reset->mapToGlobal(QPoint()),"已恢复所有预览选项",reset);
    });
    nav->button(0)->setChecked(true);
    for(auto *b:findChildren<QPushButton*>()) b->setCursor(Qt::PointingHandCursor);
}

void SettingsWindow::openPage(int index)
{
    if(!nav->button(index))return;
    if(reload)reload();
    nav->button(index)->setChecked(true);
    pages->setCurrentIndex(index);
    if(isMinimized())showNormal();
    else show();
    raise();
    activateWindow();
}

void SettingsWindow::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if(event->type()==QEvent::ActivationChange && isActiveWindow() && refreshLogin)refreshLogin();
}

bool SettingsWindow::recordShortcut(const QKeySequence &key)
{
    if(!isVisible() || !isActiveWindow())return false;
    auto *focus=QApplication::focusWidget();
    for(auto *field:findChildren<QKeySequenceEdit*>()){
        if(focus==field || field->isAncestorOf(focus)){
            field->setKeySequence(key);
            return true;
        }
    }
    return false;
}
