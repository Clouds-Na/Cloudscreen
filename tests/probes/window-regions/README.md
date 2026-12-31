# V5 智能选区可行性实验

## 开发版联调

从项目根目录，在 Qt / MinGW 环境编译 build/smart 后运行 `ctest --test-dir build/smart -R smart_flow --output-on-failure`。实机验证另运行 `& .\tests\probes\window-regions\desktop.ps1`，会用独立 Edge 配置打开同目录下的 page.html，短暂显示不接收真实输入的测试遮罩。测试后关闭测试窗口，浏览器配置留在构建目录。程序只用模拟图片和测试页控件坐标。

本机 150% 缩放，Edge 页面缩放 100%。早期只查顶层控件树时有时只能读到浏览器外框。增加内容窗口补查后，三次独立启动均选中 416 × 144 代码块，首次 Tab 到返回约 61、88、112 ms。额外一次端到端校验用时约 318 ms，Cloudscreen.exe 辅助进程返回相同坐标。以上是本机样本，不能推断全部应用的识别率。四档离屏测试还覆盖快速复制、普通编辑、Alt 暂停、切换层级、晚到响应和配置兼容。

## 早期独立探针

基线 fa80984。独立 MinGW 程序，不链接产品。仅查询指定 PID 的可见非最小化窗口的矩形和控件类型，无需记录文字。保留的版本去掉了用于临时 Edge 配置的显示和关闭操作。

在本目录运行 PowerShell，先用 Edge 打开 page.html，缩放设为 100%，确保网页宽高足够。将最后一行的 PID 替换为目标窗口 PID。

```powershell
$env:Path="D:\Tool\GCC\mingw1510_64\bin;$env:Path"
g++ -Os -s -DPROBE check.cpp -lole32 -o raw.exe
Get-Process msedge,ChatGPT,QQ,steamwebhelper -ErrorAction SilentlyContinue | Where-Object MainWindowHandle -ne 0 | Select-Object Name,Id
.\raw.exe 12345
```

统计全树缓存读取及本地去重耗时，首轮后等 500 ms 再采四次。过滤尺寸小于 90 × 60 的矩形。hit 和 multi 是 81 个采样点落在候选矩形内的次数，包含外框，不能当成语义准确率。时间不包含启动、COM 初始化和 UI 绘制。探针遍历整个子树，正式版须限制开销。

- 当前 ChatGPT 进程对话窗，原始树 53 个不同矩形，59.0、60.7、52.6、43.1、48.7 ms。仅验证有层级，未逐一标注区域。
- Edge 独立测试页，设备缩放 1，900 × 600。首次默认视图只见两个外框。两轮原始树实验首次均为两个外框，之后均找到侧栏 192 × 440、主体 560 × 440、文章 500 × 252、代码块 416 × 144、输入框 490 × 96。核对了尺寸，未逐像素检查位置。两轮后四次耗时 16.5～22.0 和 24.4～43.0 ms。
- QQ 和 Steam 最小化，跳过。待补实测，建议用无隐私测试页。未验证遮罩弹出后、页面动态变化、混合 DPI 和卡死的提供程序。
- 建议保留主屏整窗快照，独立 MTA 线程按需从原 HWND 取边界，缓存去重。冻结后窗口变动则放弃候选。Tab 在确认前选择更小区域，Shift+Tab 返回，确认后沿用移动工具栏。超时不阻塞手动框选，丢弃过期结果。
