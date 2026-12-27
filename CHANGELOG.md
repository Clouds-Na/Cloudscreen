# 版本记录

## v0.2.0 · 托盘常驻与全局快捷键

**[下载 Windows x64 便携版](https://github.com/Clouds-Na/C_Screen/releases/download/v0.2.0/C_Screen-Windows-x64.zip)**，完整解压后双击 `C_Screen.exe`。从 v0.1.0 升级时，请先关闭旧版窗口。

启动后不弹出主窗口。按 **Ctrl + Alt + J**，拖动框选，松开后按 **Ctrl + V** 粘贴。按 Esc 或右键可取消。

### 本版更新

- 启动后驻留托盘。左键截图，右键选择截图或退出。
- 新增 Ctrl+Alt+J 全局热键。冲突时保留托盘入口，并提供重新注册选项。
- 同一 Windows 会话内只运行一个实例。重复唤起不叠加选区。
- 截图完成或取消后静默待命。托盘不可用时保留窗口入口。

如果找不到图标，请展开任务栏右侧的隐藏图标。若快捷键冲突，释放占用后右键选择“重新注册 Ctrl+Alt+J”。

### 使用范围与附件

支持 Windows x64 主屏截图。暂不支持跨屏框选、自定义快捷键和开机自启。程序未签名。

运行只需下载 **C_Screen-Windows-x64.zip**。可用 `SHA256SUMS.txt` 核对文件。Qt Base 源码和 GitHub 生成的 Source code 供开发者使用。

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
