# 版本记录

## v0.1.0 · 首个可用版本

在 Windows 主屏框选区域，松手自动复制。按 Esc 或右键取消，原剪贴板内容不变。

### 下载与运行

选择 **[C_Screen-Windows-x64.zip](https://github.com/Clouds-Na/C_Screen/releases/download/v0.1.0/C_Screen-Windows-x64.zip)**，完整解压后双击 **C_Screen.exe**。无需安装 Qt 或开发工具。请保留 DLL 和子目录。

### 本版功能

- 点击“开始截图”隐藏启动窗口并冻结主屏。
- 支持不同方向拖动，实时显示选区像素尺寸。
- 复制原图区域，遮罩、边框和尺寸文字不会出现在结果中。
- 支持取消、空选区重画和失败后重试。

### 已知限制

仅支持 Windows x64 主屏。暂未提供托盘、全局快捷键、标注和保存文件。程序未签名。

### 附件说明

- **C_Screen-Windows-x64.zip** 为用户使用的便携包。
- **SHA256SUMS.txt** 用于校验附件。
- **qtbase-everywhere-src-6.12.1.tar.xz** 为 Qt 依赖对应源码。GitHub 自动生成的 Source code 为应用源码。运行软件无需下载这些源码。
