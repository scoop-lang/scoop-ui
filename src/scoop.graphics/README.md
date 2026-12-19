# scoop.graphics

与窗口无关的 Skia 2D 绘图库，提供路径、图像、颜色、变换、裁剪、混合与效果。CPU 离屏绘图可以独立运行；GPU 目标通过平台 native 接口与宿主设备连接。

## 主要 API

| 需求 | 入口 |
| --- | --- |
| 几何与绘制 | `Point`、`Size`、`Rect`、`Path`、`Canvas`、`Paint` |
| CPU 离屏 | `RasterSurface`、`readPixels`、`snapshot` |
| 图像与动画 | `Image`、GIF、帧序列、图集与精灵 |
| 效果与记录 | `ImageFilter`、shader、`Drawing`、有序混合 |
| GPU 目标 | `scoop.graphics.native.RenderTarget` 与平台 context |

## 依赖与入门

在应用的 `Cone.toml` 中声明直接使用的库：

```toml
[dependencies]
"scoop:scoop.graphics" = "0.1.5"
```

以下片段使用公开 API：

```scoop
import scoop.graphics.*

fun main() {
    RasterSurface(320, 180)
        .use { surface ->
            surface
                .draw { canvas ->
                    canvas.clear(Color.White)
                    canvas.drawRect(Rect(20.0, 20.0, 100.0, 60.0), Paint(Color(0.2, 0.4, 0.8)))
                }
            val pixels = surface.readPixels()
            println(pixels.size)
        }
}
```

## 使用约定

共享接口采用左上原点的 Double 逻辑坐标，根部只施加一次 DPI 缩放。Canvas 仅在绘制回调中借用；Path、图像、滤镜、记录和目标按所属资源合同关闭。

readPixels 显式同步并返回独立 RGBA8 数据，snapshot 返回独立图像。GPU 图像与目标必须满足设备和线程要求；普通 submit 不等待 GPU，显式读回、drain 和关闭属于同步点。

macOS／iOS 使用 Metal，Windows 使用 D3D12，Linux GNU（x86-64、ARM64）和 HMOS 使用 EGL／GLES。原生宿主保留设备、窗口 surface 和借用连接到实际 GPU 收尾。文本排版与 SVG 分别由 `scoop.graphics.text` 和 `scoop.graphics.svg` 提供。

## 浏览器 GPU

WebGL 2 使用 Ganesh。启用 WebGPU 的 Wasm 应用可以通过 `scoop.graphics.native.webgpu.WebGPUContext.create()` 配置当前画布。每个实例有独立的设备和图像缓存。目标的 `draw` 借用清空后的离屏画布，`present` 在尺寸仍然匹配时异步提交。关闭目标后再关闭上下文。WebGPU 目标不提供同步像素读回或原生句柄。

使用 SurfaceHost 的应用直接选择 [WebGPU 渲染器](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.surface/README.md)，无需自行创建设备。

## 示例与参考

- [绘图与几何合同](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-SURFACE-SPEC.md)
- [GPU 规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-GRAPHICS-GPU-SPEC.md)
- [图形效果规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-GRAPHICS-EFFECTS-SPEC.md)
- [字体与段落](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.graphics.text/README.md)
- [SVG](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.graphics.svg/README.md)
