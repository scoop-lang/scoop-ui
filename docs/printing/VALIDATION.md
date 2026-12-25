# 打印库验证记录

## 0.1.1 Android

使用 Scoop 0.1.12、Android API 36 ARM64 模拟器、`scoop.pdf.reader` 和 `scoop.pdf.writer` 0.1.3。交互库 9 项默认测试通过。[打印与终端示例](../../examples/android/README.md) 在应用内生成并预览红蓝两页文档。禁止外传时仍能预览，恢复许可后可以进入系统面板，返回后可再次打开。

在 Android 系统打印面板中选择“另存为 PDF”，取消第 1 页、保留第 2 页。回读结果仅一页，尺寸为 Letter 纸的 612 × 792 pt，页面中部九处取样均为源文档第 2 页的蓝色。模拟器上保存文件和按返回键退出时，系统在适配器结束时都没有返回确定的作业终态，会话均返回 `Indeterminate`。未向实体打印机发送作业。

## 0.1.0

无界面库位于 [scoop-base-cones](https://github.com/scoop-lang/scoop-base-cones/tree/main/src/scoop.printing)，交互库位于 [scoop-ui](../../src/scoop.printing.ui/README.md)。本版采用 Scoop 0.1.10、`scoop.pdf.reader` 0.1.2 和 `scoop.window` 0.1.6。最初设想和验收清单见[实施计划](PLAN.md)。下表区分编译、实际界面、虚拟输出与设备验证。

## 已做的检查

| 环境 | 验证内容 | 仍需实测 |
| --- | --- | --- |
| macOS arm64 | 原生核心、UI 会话和独立预览。应用窗口挂载两页原稿，切换页面后退出。真实 PDFKit 打印 sheet 拒绝重复展示，取消后只收到一次通知。以同一绘制入口另存 PDF，分别核对全部页与仅第 2 页的页数和颜色。libcups 经回环 IPP 服务验证预检、提交、查询和撤销 | App Sandbox、厂商驱动、用户在系统面板中选择另存与预览 |
| macOS x86_64 | 交叉链接后用 Rosetta 运行 9 项草稿与会话测试，包括 HDC 已移交时卸载控件不取消后台提交的状态测试 | Intel 硬件和图形会话 |
| Linux GNU arm64 | Ubuntu 26.04 容器在无显示环境运行核心。私有 cupsd 和 cups-filters 将第 2、4、5 页逐份印两份，Poppler 检查输出顺序。GTK 4.22.4 在 Xvfb 上通过文件打印和 D-Bus 测试门户分别打印第 2 页两份，回调后立即关窗仍可完整回读两页。Debian 13 的 GTK 4.18.6 与 Ubuntu 的 4.22.4 均运行 11 个原生场景 | 真实桌面门户、其他 GTK 版本、真实队列 |
| Linux GNU x86_64 | [基础库 CI](https://github.com/scoop-lang/scoop-base-cones/actions/runs/51670134823) 在清除显示环境变量后运行核心和 CLI，并通过 18 个回环 IPP 场景 | 真实桌面、驱动和队列 |
| Windows x64 | MSVC UCRT 主机编译和运行 reader、核心与 UI 测试。MinGW UCRT 与 MSVCRT 均完成交叉链接。用替身检查 GDI 的物理偏移、各轴 DPI、迟到取消、失败及状态优先级。模拟 PrintDlgExW 的 13 个场景检查页码、UTF-16 名称、取消、应用、禁止文件端口及 DC 所有权。验证移交后卸载控件与用户主动取消分开处理 | SSH 会话中开启窗口测试时 D3D12 创建设备返回 E_ACCESSDENIED。需在交互桌面核对预览和系统面板，另测厂商 DEVMODE 与实体队列 |
| iOS arm64 | 完整 UI 测试程序已交叉链接至 iOS 设备和模拟器目标。iOS 17 的 iPhone 和 iPad 模拟器、iPadOS 27.2 模拟器实际打开 UIKit 面板。验证重复展示、iPad 越界锚点、取消、再次展示、旧令牌与断开通知。系统在准备预览时就可能消耗原稿引用，不能据此判定作业已提交 | iPhone、iPad 真机，真实场景切换和 AirPrint。iPad 模拟器记录了 UIKit 的设备类型警告，测试确认进入矩形锚点路径，未测弹出位置的视觉精度 |
| HarmonyOS arm64 | API 26 SDK 编译和链接核心与 UI。无签名 UIAbility 示例构建包含 NAPI 桥和权限声明。替身检查授权、服务断连、文件描述符寿命、阻塞与终态事件 | 设备授权、服务读取时点、后台和 Ability 重建。无可靠 ID 的直打回执无法撤销或查询 |
| Wasm GC | Node 执行文档、宿主取消、草稿与会话测试。Chromium、Firefox、WebKit 验证多页 PDF 移交、弹窗受阻、下载和 URL 回收。Chromium 使用真实 Wasm GC 与 reader 将独立 HTML 分页打印到 PDF，回读两页分别为 300 × 439.92 pt 和旋转后的 400.08 × 280.08 pt。尺寸与目标值的偏差均小于 0.1 pt，两页各 9 个取样点分别为红色和蓝色 | 浏览器和操作系统的打印交互、实体输出 |

测试均未向实体打印机发送作业。虚拟文件可用于检查页面几何、份数和内容。纸张输送、双面翻转、装订、色彩和设备物理边距应在实际部署环境单独验收。遇到 `Indeterminate`，请先核查系统队列，禁止自动重试。

## 可复现的检查

- [核心库](https://github.com/scoop-lang/scoop-base-cones/blob/main/src/scoop.printing/README.md)列出 CLI 和 IPP 测试。另见[独立 CUPS 容器](https://github.com/scoop-lang/scoop-base-cones/blob/main/src/scoop.printing/tests-cones/cups/run_filtered.py)，容器不挂载主机目录且运行时禁网。
- [UI 快速开始](../../src/scoop.printing.ui/README.md)列出桌面预览、测试和浏览器检查。未设置 `SCOOP_PRINT_PREVIEW_WINDOW=1` 时，窗口用例不会打开窗口。
- [GTK 检查](../../src/scoop.printing.ui/native/linux/tests/run.py)通过 `--portal` 加入私有 D-Bus 端点。检查文件投递、撤销、临时文件和失败路径。应用层收到 GTK 完成信号后仍需等候异步投递引用释放。GTK 4.18.6 的门户没有报告最终状态时，即使测试已获得正确 PDF，也返回 `Indeterminate`。GTK 4.22.4 报告结束状态后才返回 `SystemCompleted`。等待门户选择时退出，迟到的同意不再触发打印。GTK 没有提供关闭另一进程中选择器的请求句柄。
- [UIKit 检查](../../src/scoop.printing.ui/native/ios/tests/run.py)只在命令行指定的已启动模拟器运行。Windows 测试由 [CI](../../.github/workflows/ci.yml) 编译[无设备替身](../../src/scoop.printing.ui/native/windows/tests/probe.c)。
- [鸿蒙说明](../../src/scoop.printing.ui/examples/hmos/README.md)涵盖权限、任务回调与临时文件的处理。

在 macOS 上可从仓库根目录运行以下取消测试。测试会短暂打开自己的窗口和打印面板，未选择打印机。

```sh
work=$(mktemp -d)
xcrun clang -Wall -Wextra -Werror -fobjc-arc -framework AppKit -framework PDFKit \
  src/scoop.printing.ui/native/darwin/tests/probe.m -o "$work/check-panel"
CUPS_SERVER=127.0.0.1:9 "$work/check-panel"
xcrun clang -Wall -Wextra -Werror -fobjc-arc -framework AppKit -framework PDFKit \
  src/scoop.printing.ui/native/darwin/tests/output.m -o "$work/check-output"
CUPS_SERVER=127.0.0.1:9 "$work/check-output"
```
