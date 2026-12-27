# C_Screen

Windows 主屏区域截图工具。框选一段报错、一张图或几行代码，松开鼠标就能粘贴到聊天框或文档里。

**[下载 Windows x64 便携版](https://github.com/Clouds-Na/C_Screen/releases/latest/download/C_Screen-Windows-x64.zip)** · [版本记录](https://github.com/Clouds-Na/C_Screen/releases) · [反馈问题](https://github.com/Clouds-Na/C_Screen/issues)

## 第一次使用

1. 将 ZIP **完整解压**到任意可写目录，保留同目录的 DLL 和 `platforms` 等子目录。无需安装 Qt。
2. 双击 `C_Screen.exe`，点击 **开始截图**。启动窗口会隐藏，主屏画面随即冻结。
3. 按住鼠标左键拖动，观察选区的像素尺寸。松开后图片自动复制到剪贴板。
4. 切换到支持图片的应用，按 **Ctrl + V** 粘贴。

按 **Esc** 或单击右键可取消，保留原剪贴板内容。只点一下没有框出区域时，可以直接重新拖动。

## v0.1.0 的范围

| 已支持 | 暂未支持 |
| --- | --- |
| 主屏矩形框选、反向拖动、尺寸提示 | 副屏和跨屏框选 |
| 松手复制、取消、失败后重试 | 保存文件、标注、贴图和 OCR |
| 从窗口按钮启动截图 | 托盘常驻和全局快捷键 |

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

测试包括窗口生命周期、离屏模拟框选、剪贴板复制粘贴、取消和错误恢复。常规截图测试不会改写桌面剪贴板。生成文件位于 `build/desktop`。

## 源码导航

| 目录 | 作用 |
| --- | --- |
| [src/app](src/app) | 协调截图、取消和重试 |
| [src/ui](src/ui) | 启动窗口与全屏选区 |
| [src/core](src/core) | 将逻辑坐标映射到原图像素 |
| [src/platform](src/platform) | 窗口隐藏、主屏采集与剪贴板写入 |
| [tests](tests) | CTest 与 Qt Test 测试 |

## 许可

C_Screen 自有代码采用 [MIT](LICENSE)。便携版动态链接的 Qt 及编译器运行库按各自许可证分发，详见 [第三方说明](THIRD_PARTY.md)。
