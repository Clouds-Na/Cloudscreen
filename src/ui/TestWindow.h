#pragma once
#include <QPushButton>
#include <QWidget>
#include <QLabel>

class TestWindow final : public QWidget {
public:
    TestWindow();
    QPushButton startButton{QStringLiteral("开始截图")};
    QPushButton exitButton{QStringLiteral("退出")};
    QLabel status;
};
