# C_Screen

Windows 主屏区域截图工具。框选一段报错、一张图或几行代码，松开鼠标就能粘贴到聊天框或文档里。

**[下载 Windows x64 便携版](https://github.com/Clouds-Na/C_Screen/releases/latest/download/C_Screen-Windows-x64.zip)** · [版本记录](https://github.com/Clouds-Na/C_Screen/releases) · [反馈问题](https://github.com/Clouds-Na/C_Screen/issues)

## 使用 v0.2.0

从 v0.1.0 升级时，请先关闭旧版窗口，再将新版解压到新目录。新版启动后直接进入托盘。

1. 将 ZIP **完整解压**到任意可写目录，保留同目录的 DLL 和 `platforms` 等子目录。无需安装 Qt。
2. 双击 `C_Screen.exe`。程序常驻系统托盘，默认不打开窗口。按 **Ctrl + Alt + J** 或左键点击蓝色取景框图标，主屏画面随即冻结。
3. 按住鼠标左键拖动，观察选区的像素尺寸。松开后图片自动复制到剪贴板。
4. 切换到支持图片的应用，按 **Ctrl + V** 粘贴。

按 **Esc** 或单击右键可取消，保留原剪贴板内容。只点一下没有框出区域时，可以直接重新拖动。

右键托盘图标可以截图或退出。找不到图标时请展开任务栏右侧的隐藏图标。若快捷键被占用，仍可从托盘截图。关闭占用该组合键的程序后，右键选择“重新注册 Ctrl+Alt+J”。若系统托盘不可用，则自动显示备用窗口。

同一 Windows 会话内重复启动 v0.2.0 只保留一个实例。更新或替换文件前先从托盘退出。

## v0.2.0 的范围

| 已支持 | 暂未支持 |
| --- | --- |
| 主屏矩形框选、反向拖动、尺寸提示 | 副屏和跨屏框选 |
| 松手复制、取消、失败后重试 | 保存文件、标注、贴图和 OCR |
| 托盘常驻、全局快捷键、单实例 | 自定义快捷键、开机自启 |

程序只在本机处理截图，不自动保存或上传。复制成功会替换系统剪贴板的当前内容。Windows 剪贴板历史和同步取决于系统设置。

便携版未签名。可用 PowerShell 运行 `Get-FileHash .\C_Screen-Windows-x64.zip -Algorithm SHA256`，对照同一 Release 的 `SHA256SUMS.txt`。退出后删除解压目录即可移除程序。

## 从源码构建

已验证的环境为 Windows x64、C++17、Qt 6.12.1 MinGW 64 位套件（Widgets 和 Test）、MinGW-w64 GCC 15.1、CMake 4.4 和 Ninja 1.13。CMake 最低版本为 3.21。

将 CMake 和 Ninja 加入 PATH，在项目根目录打开 PowerShell。根据本机安装位置修改前两行。

```powershell
$env:QT_ROOT = 'D:\Tool\Qt\6.12.1\mingw_64'
$env:GCC_ROOT = 'D:\Tool\GCC\mingw1510_64'
.\scripts\run.cmd test
.\scripts\run.cmd
```

常规测试使用离屏环境，覆盖应用启动、框选、复制粘贴、取消、错误恢复和退出清理，不改写桌面剪贴板。生成文件位于 `build/desktop`。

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
