# Android ARM64 适配与验收

最低版本是 Android 11（API 30），目标为 `aarch64-linux-android`。APK 的 ABI 目录为 `arm64-v8a`。重建并运行 [UI Gallery](../../src/scoop.ui.component/examples/shadcn/android/README.md) 可以同时验证窗口、绘制、文字和组件。

## 仓库范围

工作区 22 个成员中，以下 18 个支持 Android。

| 方向 | 已适配的 Cone |
| --- | --- |
| 绘图、文字和图标 | `scoop.graphics`、`scoop.graphics.text`、`scoop.graphics.svg`、`scoop.icons.lucide` |
| 窗口与异步 | `scoop.window`、`scoop.window.asyncio`、`scoop.surface` |
| UI | `scoop.ui`、`scoop.ui.component`、`scoop.ui.markdown` |
| 样式 | `scoop.ui.style` 及其 `fluent`、`liquidglass`、`macos`、`material`、`shadcn` 五套实现 |
| 打印与终端 | [`scoop.printing.ui`](../../src/scoop.printing.ui/README.md)、[`scoop.ui.terminal`](../../src/scoop.ui.terminal/README.md) |

另有图形测试辅助包 `scoop.tests:graphics-native`。Markdown 编辑器在 Android 上使用系统编辑菜单。额外的桌面菜单项以及通过外部命令渲染 MathJax 和 Mermaid 的接口只在桌面提供。

其余 4 个成员 `scoop.desktop`、`scoop.tray`、`scoop.ui.component.desktop` 和 `scoop.ui.component.tray` 提供桌面系统菜单、托盘和桌面专属组件，保留原有平台范围。

[打印与终端示例](../../examples/android/README.md) 使用独立的应用包，复用 Gallery 的 Android 宿主。前台 Activity 通过 `PrintManager` 打开系统面板。终端由 `scoop.asyncio` 的 PTY 驱动，子进程运行在应用沙箱内。

在 API 30、API 35（16 KiB 内存页）和 API 36 ARM64 模拟器上，打印 UI 的 9 项和终端组件的 110 项默认 release 测试均通过。终端测试包含真实 PTY 的输入输出、重设尺寸、尾部数据与退出状态，另有 10 个手动测试和基准未计入。三套镜像均通过首次启动、禁止和恢复导出、打开和退出系统预览及终端输入回显的验证。在 API 36 上还验证了[保存单页 PDF](../printing/VALIDATION.md)和离开终端后关闭子进程。

窗口由宿主 Activity 驱动。Android 的触摸、笔、鼠标、输入法与无障碍分别进入现有窗口与 UI 事件模型。文字输入跨 JNI 使用 UTF-16，Scoop 文本位置使用 UTF-8 字节偏移。引擎在前台且 Surface 可用时按需请求帧，渲染组件通过 EGL 管理 OpenGL ES 3 和 Skia。系统字体按设备提供的字体族回退。

## 验收步骤

1. 用 [Gallery 构建脚本](../../src/scoop.ui.component/examples/shadcn/android/build.py) 制作并安装 APK。确认首页显示文字、图标、样式和可滚动的组件列表。
2. 打开组件页，切换样式，操作按钮与文本框。检查添加、删除字符和软键盘显隐，再返回列表。
3. 在同一个页面将应用切到后台并恢复，横竖屏各切换一次。检查页面状态、输入和帧刷新。
4. 使用 Android 的 UI Automator 查询可访问节点，检查可点击控件与文字内容。对密码文本检查隐藏策略。

可通过如下命令确认设备、内存页大小和启动结果。多设备环境需要按实际序列号指定目标。

```sh
device=emulator-5554
adb -s "$device" shell getprop ro.build.version.sdk
adb -s "$device" shell getconf PAGE_SIZE
adb -s "$device" shell am start -W -n org.scooplang.gallery/.MainActivity
adb -s "$device" shell uiautomator dump /data/local/tmp/scoop-gallery.xml
adb -s "$device" exec-out screencap -p > gallery.png
```

CI 在 Linux 上交叉编译，使用仓库中的组件、锁定版本的 Skia 与已发布的基础库。CI 会检查 Markdown 组件、链接图形和窗口测试、构建完整 Gallery 并验证 APK 签名和 16 KiB 对齐。设备交互在 ARM64 模拟器与真机上另行验证。

## 真机帧率

Android 14（API 34）平板，Mali-G57 MC2，1200 × 1920，60 Hz。使用 release 构建，在 Gallery 首页预热后，每轮通过 ADB 将列表上下交替拖动 6 次，每次 1.2 秒，起止坐标为 (620, 1580) 和 (620, 560)。从每次命令开始后 140 至 1220 毫秒内的 SurfaceFlinger 数据提取 Gallery SurfaceView 的实际呈现时间。仅计算同一段内的帧间隔，用间隔总数除以累计秒数。

| 版本（graphics / surface） | 两轮拖动 FPS | 两轮帧间隔 P95 | Spinner 动画 FPS |
| --- | --- | --- | --- |
| 0.1.10 / 0.1.8 | 30.24、30.15 | 50.00、50.01 ms | 59.99 |
| 0.1.11 / 0.1.9 候选 | 59.99、59.83 | 16.72、16.80 ms | 59.99 |

新版停止 Spinner 后连续 3 秒没有新帧。设备端 `AndroidGLESBindingTest` 验证绘制记录复用当前 EGL 表面、修复读写绑定不一致以及窗口解绑后的离屏绘制环境。[帧时钟探针](../../scripts/tests/android_frame_clock.cpp) 使用真实 ALooper 和 AChoreographer 验证输入晚到、连续请求、空闲、隐藏和关闭，运行命令见文件头。

## 模拟器记录

以 Skia v0.1.2 和同一份 ARM64 APK 验证。三个系统均通过 [自动交互检查](../../src/scoop.ui.component/examples/shadcn/android/smoke.py)，包括启动、输入、筛选、触摸导航和按钮计数。

| Android API | 内存页 | 追加检查 |
| --- | --- | --- |
| 30 | 4 KiB | Gboard 组合词、实体键连续输入 `Button` 和 `Checkbox`、软键盘逐字输入 `grid`、无障碍操作 |
| 35 | 16 KiB | 冷启动、安装对齐和无障碍操作 |
| 36 | 4 KiB | 样式切换、深色模式、双向布局、横竖屏、滚动、前后台恢复与无障碍操作 |

连续输入时，API 30 的 Gboard 可能在相邻按键之间标记已有词。宿主现在保留光标位置，实体键只替换选区，输入法提交时再替换组合区。验证过程中有一次模拟器在并发编译时触摸响应超时，等待恢复后重新冷启动并复测通过。

API 36 上在应用外运行原生 release 测试，覆盖绘图 107 项、文字 71 项、SVG 15 项、图标 2 项、窗口 1 项和 Markdown 198 项，合计 394 项。Android GLES 的旋转边缘与参考路径可能相差 3 个 8 位色阶，透明度测试只在 Android 接受该 RGB 差异，两条路径的背景 alpha 均严格检查为 255。
