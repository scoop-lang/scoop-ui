# scoop.surface

窗口上的绘图、帧调度和输入区域层。SurfaceHost 将 graphics 目标接到已有 Application／Window，提供按需绘制、动画、精确命中、焦点、事件路由和原生文本输入。

在 Web 目标上，SurfaceHost 沿用窗口事件和按需绘制。每帧向借用的 Skia 画布绘制。默认的 `raster` 经 Canvas 2D 提交，`webgl2` 使用 Ganesh 和设备内合成，`auto` 在取得 GL 上下文前可回退到 CPU。绘制失败或丢弃的帧不会提交。WebGL 上下文丢失时暂停绘制，恢复后用新目标重画。已绑定 GL 的画布切换到 CPU 需要新的画布和实例。尺寸和输入采用 CSS 像素，设备缩放已由渲染目标应用。页面需要为 canvas 指定独立于位图大小的 CSS 宽高。

## 选择 WebGPU

Wasm 应用建议使用 Surface 0.1.6 或更高版本。它要求 Graphics 和 Window 至少为 0.1.5，保证 WebGPU 与 WebGL 2 两条路径所需的接口都可用。

从 0.1.5 起可以选择 Skia Graphite。需要支持 `renderer: "webgpu"` 的 Scoop 工具链、Emscripten 7.0.5 和提供 WebGPU 的安全上下文。注册表中的图形库带有双后端 Wasm 静态库。从源码准备 sysroot 时使用 [WebGPU 构建选项](https://github.com/scoop-lang/scoop/blob/main/docs/wasm/web-ui/WEBGPU.md)。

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
"scoop:scoop.graphics" = "0.1.5"
"scoop:scoop.window" = "0.1.5"
"scoop:scoop.surface" = "0.1.6"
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

像素测试可在 `[test-dependencies]` 中声明 `"scoop.tests:surface-pixels" = "0.1.0"`。发布包携带与 graphics 配套的 Skia 头文件。从本目录的源码构建时，使用已准备 sysroot 的目标 `include/skia`。

## 示例与参考

- [绘图、拖动与 IME 示例](examples/basics/README.md)
- [Surface 规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-SURFACE-SPEC.md)
- [帧调度规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-SURFACE-FRAME-SPEC.md)
- [声明式 UI](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui/README.md)
