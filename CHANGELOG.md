# 版本记录

## v2.0.0 · Cloudscreen

Cloudscreen 原名 C_Screen。v2.0.0 支持在贴图上继续编辑、重新裁剪和创建独立副本。

![编号气泡与截图工具栏](docs/capture.png)

- **Ctrl+Alt+A** 是新的默认截图键。保留已有快捷键，组合键被占用时可从托盘进入设置修改。
- **Ctrl+E** 再编辑贴图，可调整对象、多选、复制、撤销和重做。**Ctrl+Shift+T** 保留原图并创建新贴图。
- **N** 连续编号，**Shift+N** 添加带文字的气泡。按 **Ctrl+Enter** 确认，回到选择工具后可拖动或双击修改。
- 标注设置新增固定原图线宽和固定屏幕线宽。
- 鼠标穿透默认关闭。启用后可右键单张恢复，或通过托盘恢复全部。

### Windows x64 下载与升级

推荐下载 `Cloudscreen-Setup-x64.exe` 运行中文安装向导。也可下载 `Cloudscreen-Windows-x64.zip` 完整解压后启动 Cloudscreen.exe。无需另装 Qt。

升级前先保存需要的贴图并从托盘退出旧版，安装时沿用原目录。贴图的编辑历史仅保留在本次运行中。安装包和便携包均未签名，请对照 SHA256SUMS.txt 核验。Qt Base 源码包供查阅，无需安装。

## v1.0.0 · 裁云

**[Windows x64 中文安装版](https://github.com/Clouds-Na/Cloudscreen/releases/download/v1.0.0/C_Screen-Setup-x64.exe)** · [便携版 ZIP](https://github.com/Clouds-Na/Cloudscreen/releases/download/v1.0.0/C_Screen-Windows-x64.zip)

C_Screen 迎来首个 1.0 正式版。新图标「裁云」将云朵轮廓与截图选框结合，统一了程序文件、系统托盘、设置窗口、安装向导和快捷方式的图标。

本版沿用 v0.7.0 的截图与标注、悬浮贴图和七页设置中心。默认按 **Ctrl+Alt+J** 框选截图，按 **Ctrl+Alt+K** 从剪贴板贴图。右键托盘中的云朵图标可更改快捷键和截图模式。

### 安装与升级

- 先从托盘退出旧版。安装版沿用原目录升级，保留用户设置。若从便携版迁移，请先关闭原程序的登录自启。
- 便携版完整解压到独立目录，双击 `C_Screen.exe`。如使用程序目录中的 `settings.json`，请一并迁移该文件。
- 两种版本任选其一，无需安装 Qt。目前仅支持主屏截图。程序未做代码签名，可对照 `SHA256SUMS.txt` 验证下载文件。Qt Base 源码附件供查看或重建依赖使用。

## v0.7.0 · 设置中心与截图辅助

**[下载 Windows x64 中文安装版](https://github.com/Clouds-Na/Cloudscreen/releases/download/v0.7.0/C_Screen-Setup-x64.exe)**。安装向导支持自定义路径、快捷方式和登录自启。主程序与下方便携版相同，任选其一。

**[下载 Windows x64 便携版](https://github.com/Clouds-Na/Cloudscreen/releases/download/v0.7.0/C_Screen-Windows-x64.zip)**

升级前先从托盘退出旧版，完整解压 ZIP 到新目录，双击 `C_Screen.exe`。无需安装 Qt。右键托盘图标打开 **设置**。

- 可以把 Ctrl+Alt+J 改为松手即复制，也可以为快速截图和截图并编辑分别绑定快捷键。托盘左键可单独设置，支持登录 Windows 后自动启动。
- 在「截图设置」开启自动识别窗口后，单击选窗，拖动自由框选。还可开启辅助线、像素放大镜、截入鼠标指针或临时隐藏贴图。
- 默认在移动工具下双击选区内部即可复制。双击已有文字仍会进入编辑。支持记住标注工具、颜色和粗细，并调整马赛克强度。
- 贴图支持调整透明度、缩放步长和双击动作。默认按 Ctrl+Alt+K 从剪贴板贴图。
- 可指定 PNG 保存目录，独立开启「截图后自动保存」和「保存后同时复制」。两项默认关闭。

仍仅支持主屏。便携版未签名，校验值见 `SHA256SUMS.txt`。Qt Base 源码附件供需要查看或重建依赖的用户使用。

## v0.6.0 · PNG 保存与悬浮贴图

**[下载 Windows x64 便携版](https://github.com/Clouds-Na/Cloudscreen/releases/download/v0.6.0/C_Screen-Windows-x64.zip)**。升级前请先从托盘退出旧版，再完整解压到新目录并双击 `C_Screen.exe`。

- 点击软盘或按 Ctrl+S 在后台保存 PNG，取消或失败时保留选区和标注。
- 点击图钉或按 Ctrl+T 将当前选区置顶。托盘菜单支持从剪贴板创建贴图。
- 支持多张贴图、拖动、滚轮缩放、双击复位和独立关闭。缩放后仍能按原尺寸复制与保存。
- 工具栏扩展为 15 个图标，按可用宽度换行，尺寸提示自动避开工具栏。

## v0.5.0 · 标注工具扩展

**[下载 Windows x64 便携版](https://github.com/Clouds-Na/Cloudscreen/releases/download/v0.5.0/C_Screen-Windows-x64.zip)**。升级前请先从托盘退出旧版，再完整解压到新目录并双击 `C_Screen.exe`。

- 新增马赛克和不透明实心遮盖。遮盖位于普通标注上方，不受橡皮擦影响。
- 新增中英文多行文字、字号与颜色、拖动移位和双击修改。
- 新增自由画笔和局部橡皮擦。每次拖动为一步，支持撤销和重做。
- 工具栏扩展到 13 个图标，窄屏自动换行。原有快速截图入口保留。

## v0.4.0 · 图标工具栏与截图标注

**[下载 Windows x64 便携版](https://github.com/Clouds-Na/Cloudscreen/releases/download/v0.4.0/C_Screen-Windows-x64.zip)**。升级前请先从托盘退出旧版，再完整解压到新目录并双击 `C_Screen.exe`。

**从 v0.2.0 升级请注意**：按 Ctrl+Alt+J 框选后，松开鼠标会保留选区并显示工具栏。可以直接按 Ctrl+C 复制，或先画框、加箭头再复制。

### 本版更新

- 默认框选后显示图标工具栏。点击蓝色复制按钮或按 Ctrl+C 输出，失败后保留编辑现场。
- 支持八向缩放、拖动选区和方向键微调。Tab 可切换工具栏位置。
- 支持矩形、椭圆、直线、箭头，提供六种颜色和三档线宽。Ctrl+Z 撤销，Ctrl+Y 重做。
- 托盘右键菜单保留“快速截图”，松手即可复制。
- 合并 v0.3.0 的主屏采集、托盘响应和拖动重绘优化。

### 使用范围

当前支持 Windows x64 主屏。跨屏、文字标注、马赛克和另存为文件暂未提供。程序未签名。运行只需下载便携 ZIP，SHA256SUMS.txt 可用于校验。Qt Base 及应用源码供开发者使用。

## v0.3.0 · 性能优化（随 v0.4.0 发布）

- 托盘截图等待从 160 毫秒缩短至 45 毫秒。备用窗口仍保留原等待时间。
- Windows 主屏优先直接采集到位图，无法使用时回退至 Qt 采集。
- 拖动时只重绘选区变化、边框与尺寸提示区域。仅在托盘不可用时创建备用窗口。
- 增加多档缩放回归测试、颜色定位检查和独立性能测试工具。

## v0.2.0 · 托盘常驻与全局快捷键

**[下载 Windows x64 便携版](https://github.com/Clouds-Na/Cloudscreen/releases/download/v0.2.0/C_Screen-Windows-x64.zip)**，完整解压后双击 `C_Screen.exe`。从 v0.1.0 升级时，请先关闭旧版窗口。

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

选择 **[C_Screen-Windows-x64.zip](https://github.com/Clouds-Na/Cloudscreen/releases/download/v0.1.0/C_Screen-Windows-x64.zip)**，完整解压后双击 **C_Screen.exe**。无需安装 Qt 或开发工具。请保留 DLL 和子目录。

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
