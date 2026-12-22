# Web UI W1～W4 实施与验收记录

2026-12-20 · [设计与 B6 基线](DESIGN.md) · [复验计划与设备矩阵](IMPLEMENTATION-PLAN.md) · [部署接口](https://github.com/scoop-lang/scoop/blob/main/scripts/distribution/README.md#挂载浏览器窗口)

**同一份 Gallery 发布目录已在 Chromium 用 Raster 和 WebGL 2 各走完 78 个页面。** Firefox 和 WebKit 通过两种后端的代表场景。默认后端保留 `raster`，Gallery 显式请求 `auto`，页面显示实际后端并支持换新画布后用 CPU 重启。高 DPR 下复杂材质适合显式启用 GPU。浏览器在驱动层能否使用硬件加速仍取决于设备。

## 可复现输入

| 项目 | 本轮使用的版本与配置 |
| --- | --- |
| 主机 | Apple M4 Pro，macOS 27.3，ARM64 |
| 工具链 | Scoop 0.1.2 release，包含 [#417](https://github.com/scoop-lang/scoop/pull/417) 的 `f799a3bc9`，LLVM 22.1.8-2，Emscripten 7.0.5，目标 `wasm32-unknown-wasmgc` |
| 库 | [锁文件](https://github.com/scoop-lang/scoop/blob/main/sysroot/libraries/versions.toml)中的 base `ae452a46`、[UI 候选](https://github.com/scoop-lang/scoop-ui/pull/21) `4593808c`，Wasm Skia 含 Ganesh 和 WebGL |
| 对照 | 升级前锁定的 base `527a51bb` 和 UI `1acb9104`，原有四个应用在三个引擎复跑通过 |
| 浏览器 | Node.js 26.15.0，Playwright 1.66.1，Chrome 159.0.8154.108、Firefox 162.0.1、WebKit 27.2。Chrome 报告 ANGLE Metal 和 Apple M4 Pro。WebKit 为 Playwright 引擎 |

在单独的工具链目录安装命令，按锁文件检出库，准备 Wasm 的 `scoop.core`、`scoop.test` 与目标归档。使用[浏览器集成测试](https://github.com/scoop-lang/scoop/blob/main/scripts/README.md#浏览器集成测试)的默认选源，在临时本地 registry 暂存并离线构建六个应用。开发中还用 `--ui-root` 和 `--base-root` 对照过候选工作树。未向公共 registry 发版。

以下定向命令沿用集成测试中的 `$web` 目录。三引擎默认套件会探测 WebGL 2，查日志时要区分能力跳过和实际成功。本次三个引擎均获得 WebGL 2 上下文，均运行了丢失与恢复测试。

```sh
python3 tests/run_fixtures.py --suite tests/wasm
node "$web/browser.mjs" chromium "$web/apps" webgl gpu gpuRedraw selection
node "$web/browser.mjs" chromium "$web/apps" galleryTour galleryGpuTour
node "$web/browser.mjs" chromium "$web/apps" measureEditor measureGallery
```

## 实施结果

### W1　链接与 Ganesh

- [Scoop #414](https://github.com/scoop-lang/scoop/pull/414) 删除仅接受 `m` 的特判。目标默认库声明按名称生成链接输入，交给 Emscripten 解析。验证已有的数学库、其他有效 SDK 库、未知名称、GL 入口和归档共存。独立 `scoop link` 和 `scoop-link` 结果一致，热重链不重复调用工具，修改库需求后重新链接。
- [工具链 #415](https://github.com/scoop-lang/scoop/pull/415) 根据配置和依赖图确定 GUI 构建阶段。[基础库 #24](https://github.com/scoop-lang/scoop-base-cones/pull/24) 按原生输入声明选择打包配方，移除按包名改写依赖来源的逻辑。[基础库 #25](https://github.com/scoop-lang/scoop-base-cones/pull/25) 通过发现机制定位 Windows Perl 和 MSYS2。对照了 13 个目标、73 个发布坐标和 88 份归档。本机未执行 Windows OpenSSL 构建。
- WebGL 2 路径从浏览器上下文建立 Ganesh，保留设备上的绘制目标，提交时合成到默认帧缓冲。通过不对称色块、透明合成、文字、SVG、离屏绘制和丢弃帧检查浏览器最终像素。图形测试检查 `isGpu` 以及设备借用约束。GPU 场景未观测到全帧读回或 Canvas 2D 呈现。

### W2　窗口与 Surface

- 同一应用验证默认、显式 `raster`、显式 `webgl2` 和 `auto`。覆盖双实例、Canvas 已绑定、禁止创建上下文、属性不兼容、加载中断、重复关闭与重挂。已绑定 WebGL 的画布必须换新画布才能转用 2D。
- 对照计数器、状态页和编辑器，覆盖分数尺寸、DPR 变化、不可见窗口、上下文丢失期间调整大小、恢复重绘与丢失期间关闭。修复直接收到窗口重绘通知时再次排队的循环。定向用例确认绘制期间要求的下一帧仍会执行，额外一次外部重绘只增加一次绘制，随后八个浏览器刷新机会无新提交。

### W3　输入、编辑与语义

- 在 DPR 1、1.5、2、3 测 CSS 坐标、触点、捕获与取消、滚轮单位和默认动作。编辑器覆盖焦点顺序、组合文本、非 BMP 字符、撤销重做、不可取消输入、剪贴板异步完成与状态变化、软键盘几何信息。
- 检查 DOM 角色、名称、可操作性、选择与禁用状态、辅助动作和销毁后的清理。Gallery 通过实际拖动验证调整大小的光标和结果。Chromium 额外读取辅助功能树，核对编辑框切换时无重复字段，并检查中文值、焦点和复选框状态。通过系统偏好模拟与显式覆盖检查动态更新。自动生成的组合、触点和视口事件只验证事件契约。

### W4　完整 Gallery

- [Web 入口与字体说明](https://github.com/scoop-lang/scoop-ui/tree/codex/wasmgc-web-ui/src/scoop.ui.component/examples/shadcn/web)复用共享 GalleryScene。五套风格均经本地 registry 构建。共享模型由宿主注入协程作用域和可取消的等待，Web 使用窗口定时器，不依赖原生 asyncio 循环。
- [Scoop #416](https://github.com/scoop-lang/scoop/pull/416) 修复重载候选的参数数量错误掩盖参数内部错误的问题。[Scoop #417](https://github.com/scoop-lang/scoop/pull/417) 增加异步实例化路径，解决 Chromium 主线程同步实例化大模块时的 RangeError，保留已有同步入口。用大自定义段和真实 Gallery 复验。
- [目录检查](https://github.com/scoop-lang/scoop/blob/main/tests/web/gallery.mjs)对照完整顺序及每页独有的语义标记，并检查详情区域截图是否有实际内容。三引擎的两种后端均测试五套风格下的编辑保留、定位到第 4001 项、弹窗、玻璃和 Workspace。另测 375、719、720、1000 CSS 像素宽度、空搜索、日期、排序、表单、图表和恢复后保留文本。
- 任务覆盖 Tree 首次失败与重试、Toast 完成与提前关闭、消息与图片并行、主动停止、问卷提交、中文对话和任务运行时关闭。部署覆盖子路径、字体 404 的明确错误、CPU 重启与 DOM 清理。故意缺失资源的用例会产生预期的 404 日志。

## 体积和性能

按 release 目录实际字节数相加，含装载器和内嵌资源文件，未启用 HTTP 压缩，不含外部 HTML 及许可目录。编辑器相对旧锁定版本增加 1,669,951 字节（14.9%），涉及工具链和库的共同变化。Gallery 两份字体子集共 97,620 字节。

| 应用 | app.wasm | native.wasm | .web 合计 |
| --- | ---: | ---: | ---: |
| B6 编辑器 | 5,701,461 | 5,357,539 | 11,205,033 |
| W4 编辑器 | 5,939,117 | 6,735,951 | 12,874,984 |
| W4 Gallery | 15,998,359 | 7,141,256 | 23,395,082 |

[采样脚本](https://github.com/scoop-lang/scoop/blob/main/tests/web/measure.mjs)在本机 Chrome、回环 HTTP、DPR 2 下各跑五轮。画布宽 500 CSS 像素，Gallery 高 740，编辑器高 300。新页面使用新的浏览上下文，保留浏览器进程。同页重挂会关闭实例并更换画布。计时从加载入口到语义就绪且截图有可见内容，包含自动化、截图与解码开销。表中单位为毫秒，斜线两侧为中位数和最近秩 P95，启动样本仅五个，P95 即最大值。

| 应用与后端 | 新页面 | 同页重挂 |
| --- | ---: | ---: |
| B6 编辑器 Raster | 224.4 / 241.6 | 89.3 / 91.4 |
| W4 编辑器 Raster | 209.0 / 210.8 | 89.9 / 91.3 |
| Gallery Raster | 431.2 / 433.5 | 300.6 / 301.7 |
| Gallery WebGL 2 | 376.7 / 378.3 | 201.2 / 203.9 |

重挂后按相同顺序分别观察至少 1.1 秒，合并五轮 `requestAnimationFrame` 回调间隔。括号为样本数。滚动、编辑和玻璃场景随刷新驱动输入，慢路径在同一时段处理的操作更少。这些数据反映主线程卡顿和可用刷新机会，无法推导 GPU 耗时、实际呈现帧率或单次操作成本。

| 场景 | Raster 中位数 / P95（毫秒） | WebGL 2 中位数 / P95（毫秒） |
| --- | ---: | ---: |
| 目录滚动 | 16.7 / 33.3（311） | 16.7 / 16.7（332） |
| 输入 | 233.3 / 250.0（30） | 16.7 / 16.8（333） |
| GIF / Sprite | 16.7 / 16.8（332） | 16.7 / 16.8（334） |
| 玻璃效果切换 | 2391.6 / 5016.5（10） | 16.7 / 16.7（333） |

CPU 玻璃效果每轮只取得两个间隔，首个间隔约 17 毫秒，另一个超过 4 秒。该行仅能表明存在严重长帧。各场景结束时 CDP `Runtime.getHeapUsage` 报告的 `usedSize` 中位数为 Raster 234.9 MB、WebGL 2 232.7 MB，`backingStorageSize` 为 1.8 MB 和 19.4 MB。两项分别报告，未做强制 GC，无法据此估算总内存、独立显存或长期泄漏。

## 其他回归与未覆盖范围

- 独立工具链的 Wasm 正式用例 5 组通过，共 23 个进程。锁定的库源在 Node 中跑过 graphics 33 项、graphics.text 26 项、graphics.svg 14 项、window 21 项、surface 5 项、ui 7 项、ui.component 21 项，共 127 项。普通库测试使用临时工作区的路径依赖，六个浏览器应用另走 registry 版本依赖。
- 使用本机原有 base `527a51bb` 和候选 UI，macOS 原生 Gallery 18 个测试容器共 29 项通过。补齐测试宿主的任务绑定，并用已有的脚本指针模式隔离桌面鼠标对键盘菜单的干扰。iOS 模拟器和 HarmonyOS ARM64 完成 release 链接，分别生成 dylib 和 so。未运行移动端设备。
- 工具链改动分批验证。重载诊断修复后的 Rust 工作区测试 6,733 项通过。早期 CLI 全量回归 4,300 项通过、31 项不适用，3 项 LSP 用例受旧 SLIB 影响。隔离后重建匹配的标准库，单独复跑 3 项全部通过。异步装载器另测同步与异步入口。最终脚本测试执行 87 项和 65 项，分别跳过 4 项和 3 项，其余通过。
- 仍需在 iOS Safari、Android Chrome、桌面 Safari 和 Windows 浏览器核对真实系统中文输入、触控与键盘遮挡、剪贴板授权、系统读屏和长期内存。Playwright 的 WebKit、Chromium 输入法协议和合成事件各自只覆盖对应的自动化路径。未验证所有驱动或每种系统读屏组合。未用上述结果推断移动设备上的默认策略。

部署时先使用具备异步实例化和 WebGL 2 的工具链，再使用与其匹配的库版本。图形兼容性问题可在新画布上显式请求 `raster`。需要整套回退时，保留上版静态应用及与其配套的 CLI、系统库和锁文件。
