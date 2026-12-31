# scoop.surface

窗口上的绘图、帧调度和输入区域层。SurfaceHost 将 graphics 目标接到已有 Application／Window，提供按需绘制、动画、精确命中、焦点、事件路由和原生文本输入。

Android 通过 `ANativeWindow` 与 EGL 连接 Skia 的 OpenGL ES 3 上下文。帧需求交给主线程 `AChoreographer`，应用退到后台或 Surface 被移除时暂停请求。Activity 仍存活时，旋转与重建 Surface 保留原有窗口。见 [Android Gallery](../scoop.ui.component/examples/shadcn/android/README.md)。

Wasm GC 的 `InputArea.observeWebScene` 在场景提交成功时通知订阅者，包括空帧。`webInputRegions(scale)` 返回当前区域和上方重叠输入区域的独立副本，使用窗口逻辑坐标和实际放置顺序。矩形直接传边界，复杂形状返回栅格带。可信按下时调用 `acceptWebPress` 复核命中并执行当前输入域的预处理。卸载时关闭订阅。

在 Web 目标上，SurfaceHost 沿用窗口事件和按需绘制。每帧向借用的 Skia 画布绘制。默认的 `raster` 经 Canvas 2D 提交，`webgl2` 使用 Ganesh 和设备内合成，`auto` 在取得 GL 上下文前可回退到 CPU。绘制失败或丢弃的帧不会提交。WebGL 上下文丢失时暂停绘制，恢复后用新目标重画。已绑定 GL 的画布切换到 CPU 需要新的画布和实例。尺寸和输入采用 CSS 像素，设备缩放已由渲染目标应用。页面需要为 canvas 指定独立于位图大小的 CSS 宽高。

## Linux GNU 渲染后端

从 `scoop.surface` 0.1.7 起，Linux 窗口默认优先选择 Vulkan，需要 `scoop.graphics` 0.1.6 或更高版本。

`SCOOP_WINDOW_BACKEND` 选择 Wayland 或 X11，`SCOOP_RENDERER` 选择应用绘图后端。同一 SurfaceHost 的窗口共用首次附着时创建的设备。

| SCOOP_RENDERER | 行为 |
| --- | --- |
| `auto`（默认）、未设置或空值 | 优先使用 Vulkan，仅在 Vulkan 或 GTK DMA-BUF 初始化失败时回退到 GLES。 |
| `vulkan` | 强制使用 Ganesh Vulkan 与 GTK DMA-BUF。初始化失败时抛出 GraphicsException。 |
| `gles` | 强制使用 Ganesh GLES 与 GtkGLArea。 |

```sh
SCOOP_RENDERER_DEBUG=1 scoop run src/scoop.surface --example basics --release
```

调试输出显示实际后端、显卡名称和 DMA-BUF modifier。GTK 自身的合成器由 GSK 选择。Vulkan 路径需要支持 DMA-BUF 和 sync fd 导出的 Vulkan 1.1 驱动、内核的 DMA-BUF sync_file 接口（Linux 6.0 起或带回移的内核），以及 GTK 与驱动共有的 ARGB8888 格式和 modifier。窗口帧先绘制到 Ganesh 管理的 GPU 表面，背景模糊等效果可以就地取样。提交时在 GPU 上将整帧覆盖到 DMA-BUF，再通过图形队列的信号量交给 GTK，应用无需逐帧读回像素。切换后端需重启应用。

从源码验证时，使用含 Vulkan 与 GLES 的 [Skia 构建](../../vendor/skia/README.md) 和同一份源码的 Graphics、Window、Surface。在工作区根 `Cone.toml` 临时设置以下覆盖项，防止依赖解析到尚未包含新接口的发行包。发布前移除这些覆盖项。

```toml
[overrides]
"scoop:scoop.input" = { path = "src/scoop.input" }
"scoop:scoop.graphics" = { path = "src/scoop.graphics" }
"scoop:scoop.window" = { path = "src/scoop.window" }
"scoop:scoop.surface" = { path = "src/scoop.surface" }
```

## 触屏手势路由

Surface 保留触点的命中与认领。窗口启用触屏手势时，应用可以接收派生的组合变换。Surface 只把系统识别的手势送入原生手势路由，避免同一批触点在控件层重复执行。参见 [scoop.input](../scoop.input/README.md)。

## 选择 WebGPU

Wasm 应用建议使用 Surface 0.1.6 或更高版本。它要求 Graphics 和 Window 至少为 0.1.5，保证 WebGPU 与 WebGL 2 两条路径所需的接口都可用。

从 0.1.5 起可以选择 Skia Graphite。需要支持 `renderer: "webgpu"` 的 Scoop 工具链、Emscripten 7.0.5 和提供 WebGPU 的安全上下文。注册表中的图形库带有双后端 Wasm 静态库。从源码准备 sysroot 时使用 [WebGPU 构建选项](../../scripts/README.md#wasm-webgpu)。

```sh
EMCC_CFLAGS="--use-port=emdawnwebgpu -Wno-unused-command-line-argument" \
  scoop build --target wasm32-unknown-wasmgc --release --cache-dir target/cache-webgpu -o app.web
```

使用独立缓存目录区分 SDK 配置。Emscripten 会给已完成预处理的输入再次传入头文件路径，命令中只关闭对应的未使用参数警告。普通构建无需设置这个变量。

```js
import run from "./app.web/app.mjs"
const app = await run({ canvas: document.querySelector("canvas"), renderer: "webgpu" })
await app.done
```

启动时并行申请设备和编译 Wasm。显式请求失败会报错。设备丢失会使 `done` 拒绝，调用方可以重新挂载。要切换到其他后端，使用新画布。主动关闭时调用 `app.close()`，等待 `app.done` 收尾。`auto` 仍先尝试 WebGL 2。WebGPU 在本地 Gallery 上缩短了首屏时间，也会增加下载量，建议按实际部署环境测量。

## 主要 API

| 需求 | 入口 |
| --- | --- |
| 附着与生命周期 | `SurfaceHost`、`SurfaceWindow`、`SurfaceContent` |
| 绘制与帧 | `FrameContext`、`FrameCompletion`、`requestFrame` |
| 输入与焦点 | `InputScope`、`InputArea`、路由阶段、精确几何 |
| 动画与快捷键 | `AnimationTimeline`、`Animatable`、`ShortcutScope` |
| 文本与滚动 | IME 区域、caret、滚动与触点残量 |

## 依赖与入门

在应用的 `Cone.toml` 中声明直接使用的库：

```toml
[dependencies]
"scoop:scoop.graphics" = "0.2.0"
"scoop:scoop.window" = "0.2.0"
"scoop:scoop.surface" = "0.2.0"
```

以下片段使用公开 API：

```scoop
import scoop.graphics.*
import scoop.surface.*
import scoop.window.*

fun main() {
    SurfaceHost { host, active, event ->
        when (event) {
            case Resumed -> {
                val window = active.createWindow(windowAttributes { title = "Surface" })
                host.attach(window) { frame -> frame.canvas.clear(Color(0.2, 0.4, 0.8)) }
            }

            case Window(_, WindowEvent.CloseRequested) -> active.requestExit()
            else -> {}
        }
    }
        .use { host -> Application().run(host) }
}
```

## 使用约定

SurfaceHost 在运行中的 Application owner 上附着窗口。接管的 SurfaceContent 在 renderer 和 native lease 之前关闭；关闭 Surface 不把业务窗口的所有权转移给调用方之外的对象。

没有帧需求时停止请求，不建立固定刷新循环。绘制、输入区域放置、命中和 caret 共享成功帧的几何；失败或丢弃的帧不发布新的输入坐标。

InputScope 处理传播、默认动作、焦点和接触归属，识别策略由上层控件决定。文本仅由原生 TextInputBatch 更新，不能同时从逻辑按键再插入一份。窗口、GPU 和借用 display 依次完成收尾。

## 原生测试辅助

测试辅助按实际使用的接口分为两个普通 library Cone，groupId 都为 `scoop.tests`：

| Cone | 目录 | 接口与依赖 |
| --- | --- | --- |
| `scoop.tests:surface-native` | `test-native` | 原生窗口、输入注入、caret 和帧观察；直接依赖 window 和窗口测试辅助，支持 macOS / Windows。 |
| `scoop.tests:surface-pixels` | `test-pixels` | `sampleCanvasPixel` 读取真实 Ganesh Canvas，依赖 graphics 和配套 Skia 开发头文件，支持 macOS 和 Linux GNU 的 ARM64、x86-64 目标。 |

Grid 等只需要 `ViewProbe`、`FrameProbe` 和输入辅助的测试声明 `surface-native`。实际读取 Canvas 像素的测试单独声明 `surface-pixels`；需要两类接口时分别声明两个依赖。源码包保持 `scoop.tests.surface`，依赖坐标负责选择提供所需接口的 Cone。

```toml
[test-dependencies]
"scoop.tests:surface-native" = { path = "../scoop-ui/src/scoop.surface/test-native" }
```

像素测试可在 `[test-dependencies]` 中声明 `"scoop.tests:surface-pixels" = "0.2.0"`。发布包携带与 graphics 配套的 Skia 头文件。从本目录的源码构建时，使用已准备 sysroot 的目标 `include/skia`。

## 示例与参考

- [绘图、拖动与 IME 示例](examples/basics/README.md)
- [Surface 规范](../../docs/specs/SCOOP-SURFACE-SPEC.md)
- [帧调度规范](../../docs/specs/SCOOP-SURFACE-FRAME-SPEC.md)
- [声明式 UI](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui/README.md)
