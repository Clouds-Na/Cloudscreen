#include "TestWindow.h"
#include <QGuiApplication>
#include <QLabel>
#include <QVBoxLayout>

TestWindow::TestWindow()
{
    setWindowTitle("Cloudscreen");
    setMinimumSize(460, 282);
    setStyleSheet(R"(
        QWidget { background: #f6f8fc; color: #182842; font: 14px "Microsoft YaHei UI"; }
        #brand { color: #265bca; font: bold 18px "Segoe UI"; }
        #exit { color: #52627a; background: transparent; padding: 5px 10px; }
        #exit:hover { background: #e6ecf6; }
        #status { color: #146955; }
        #title { font: bold 25px "Microsoft YaHei UI"; }
        #detail { color: #52627a; }
        QPushButton { background: #235acb; color: white; padding: 9px 22px; border-radius: 6px; }
        QPushButton:hover { background: #1948ad; }
        QPushButton:pressed { background: #143881; }
    )");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(32, 26, 32, 26);
    layout->setSpacing(10);
    auto addLabel = [layout](const char *name, const QString &text) {
        auto *label = new QLabel(text);
        label->setObjectName(name);
        layout->addWidget(label);
    };
    auto *row = new QHBoxLayout;
    auto *brand = new QLabel("Cloudscreen");
    brand->setObjectName("brand");
    exitButton.setObjectName("exit");
    row->addWidget(brand);
    row->addStretch();
    row->addWidget(&exitButton);
    layout->addLayout(row);
    layout->addSpacing(8);
    addLabel("title", "主屏区域截图");
    addLabel("detail", "拖动框选后可标注，按 Ctrl+C 复制，Esc 取消。");
    status.setObjectName("status");
    status.setWordWrap(true);
    layout->addWidget(&status);
    layout->addStretch();
    startButton.setMinimumHeight(44);
    startButton.setDefault(true);
    layout->addWidget(&startButton);
    connect(&exitButton, &QPushButton::clicked, this, &QWidget::close);
}
