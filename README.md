# C_Screen

Windows 主屏区域截图工具。框选一段报错，用矩形圈出重点、用箭头指出位置，再复制到聊天框或文档。

**[下载 Windows x64 便携版](https://github.com/Clouds-Na/C_Screen/releases/latest/download/C_Screen-Windows-x64.zip)** · [版本记录](https://github.com/Clouds-Na/C_Screen/releases) · [反馈问题](https://github.com/Clouds-Na/C_Screen/issues)

## 使用方法

**v0.5.0** 新增画笔、马赛克、文字和橡皮擦。升级前请先从系统托盘退出旧版。

1. 将 ZIP **完整解压**到任意可写目录，保留同目录的 DLL 和 `platforms` 等子目录。无需安装 Qt。
2. 双击 `C_Screen.exe`。程序常驻系统托盘，默认不打开窗口。按 **Ctrl + Alt + J** 或左键点击蓝色取景框图标，主屏画面随即冻结。
3. 按住鼠标左键拖动，松开后出现图标工具栏。点击蓝色双页图标或按 **Ctrl + C** 直接复制，也可以先标注。
4. 切换到支持图片的应用，按 **Ctrl + V** 粘贴。需要松手即复制时，从托盘右键菜单选择 **快速截图**。

| 编辑操作 | 使用方法 |
| --- | --- |
| 调整选区 | 选中四向箭头，拖内部移动，拖八个手柄缩放。方向键每次移动一个原图像素 |
| 添加标注 | 选择矩形、椭圆、直线或箭头，再选颜色和线宽，在选区内拖动。已画的标注锚定原图位置 |
| 马赛克 | 点击棋盘图标，选择三档像素块之一并拖出矩形。处理敏感信息时选择最右侧实心色块，检查覆盖范围后再复制 |
| 文字 | 点击 T 后在选区内输入。Enter 换行，Ctrl+Enter 或点击空白处确认，Esc 放弃本次输入。字号可选 18、28、42 像素 |
| 修改文字 | 文字工具下拖动已有文字可移位，双击重新编辑。输入期间 Ctrl+C 复制选中文字；点击工具栏的复制按钮会提交文字并复制整张图 |
| 自由画笔 | 单击画点，拖动画线，选择颜色和线宽。一次拖动可整笔撤销 |
| 橡皮擦 | 选择直径 12、24 或 48 像素，局部擦除普通标注。不会擦掉马赛克或实心遮盖，遮盖可用撤销移除 |
| 返回调整 | 空格或右键。拖动中按 Esc 或右键仅撤回本次编辑动作 |
| 撤销 / 重做 | Ctrl+Z / Ctrl+Y，包含画图和调整选区 |
| 工具栏挡住内容 | 按 Tab 临时换位，再按恢复 |
| 放弃编辑 | 未拖动时按 Esc 或点击 ×，保留原剪贴板内容 |

框选前按 Esc 或右键可取消。空选区允许重画。复制失败时编辑界面保留，可以重试。

右键托盘图标可以截图或退出。找不到图标时请展开任务栏右侧的隐藏图标。若快捷键被占用，仍可从托盘截图。关闭占用该组合键的程序后，右键选择“重新注册 Ctrl+Alt+J”。若系统托盘不可用，则自动显示备用窗口。

同一 Windows 会话内从 v0.2.0 起共用单实例限制。

## 功能范围

| 已支持 | 暂未支持 |
| --- | --- |
| 主屏矩形框选、反向拖动、尺寸提示 | 副屏和跨屏框选 |
| 图形、文字、画笔、橡皮擦、马赛克、实心遮盖、撤销重做 | 保存文件、高斯模糊、贴图和 OCR |
| 托盘常驻、全局快捷键、单实例 | 自定义快捷键、开机自启 |

程序只在本机处理截图，不自动保存或上传。复制成功会替换系统剪贴板的当前内容。Windows 剪贴板历史和同步取决于系统设置。

便携版未签名。可用 PowerShell 运行 `Get-FileHash .\C_Screen-Windows-x64.zip -Algorithm SHA256`，对照同一 Release 的 `SHA256SUMS.txt`。退出后删除解压目录即可移除程序。

## 从源码构建

已验证的环境为 Windows x64、C++17、Qt 6.12.1 MinGW 64 位套件（Widgets、Svg 和 Test）、MinGW-w64 GCC 15.1、CMake 4.4 和 Ninja 1.13。CMake 最低版本为 3.21。Svg 仅供构建工具将图标编入程序。

将 CMake 和 Ninja 加入 PATH，在项目根目录打开 PowerShell。根据本机安装位置修改前两行。

```powershell
$env:QT_ROOT = 'D:\Tool\Qt\6.12.1\mingw_64'
$env:GCC_ROOT = 'D:\Tool\GCC\mingw1510_64'
.\scripts\run.cmd test
.\scripts\run.cmd
```

常规测试使用离屏环境，覆盖应用启动、框选、复制粘贴、取消、错误恢复和退出清理，不改写桌面剪贴板。生成文件位于 `build/desktop`。

### 可选性能测试

在独立 PowerShell 窗口中，设置好上文的两个环境变量并完成首次构建后运行以下命令。

```powershell
$env:Path = "$env:QT_ROOT\bin;$env:GCC_ROOT\bin;$env:Path"
cmake --build --preset desktop --target capture_bench
$env:QT_QPA_PLATFORM = 'offscreen'
.\build\desktop\tests\capture_bench.exe
```

默认运行 1,000 次合成图测试。使用 Windows 平台插件时，`--desktop` 短暂全屏显示深色背景与菜单，交替测量两种会话启动路径，只在内存中检查画面。计时截至 Qt 首次绘制结束，不含输入分发和显示器刷新。`--idle` 启动一个独立托盘探针，记录 20 秒进程资源变化。运行桌面测试前建议退出旧版。

## 源码导航

| 目录 | 作用 |
| --- | --- |
| [src/app](src/app) | 托盘交互、截图会话与资源清理 |
| [src/ui](src/ui) | 备用窗口与全屏选区 |
| [src/core](src/core) | 将逻辑坐标映射到原图像素 |
| [src/platform](src/platform) | 单实例、全局热键、主屏采集与剪贴板写入 |
| [tests](tests) | CTest 与 Qt Test 测试 |

## 许可

C_Screen 自有代码采用 [MIT](LICENSE)。便携版动态链接的 Qt 及编译器运行库按各自许可证分发，详见 [第三方说明](THIRD_PARTY.md)。
