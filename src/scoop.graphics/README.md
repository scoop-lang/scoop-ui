# scoop.graphics

与窗口无关的 Skia 2D 绘图库，提供路径、图像、颜色、变换、裁剪、混合与效果。CPU 离屏绘图可以独立运行；GPU 目标通过平台 native 接口与宿主设备连接。

Android API 30 及以上的 ARM64 目标使用 Skia 的 CPU 绘制或 EGL 与 OpenGL ES 3。原生入口为 `scoop.graphics.native.egl.GLESContext`。窗口应用可直接通过 [scoop.surface](../scoop.surface/README.md) 管理上下文与帧时钟。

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
"scoop:scoop.graphics" = "0.2.0"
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

## 图片读写

`Image.decode` 接收完整的 PNG、JPEG、静态 WebP，按编码方向旋转，拒绝动画 WebP 和不完整的图像。GIF 动画继续使用 `GifDecoder` 或 `FrameSequence.decodeGif`。

`Image.encodePng()` 和 `Image.encodeWebp()` 无损编码并保留透明度。`encodeWebp(quality)` 选择有损压缩。`encodeJpeg(quality = 90, background = Color.White)` 在不透明底色上合成。品质范围为 0 到 100。编码结果独立持有字节，关闭原图后仍可使用。编码只接受可直接读取的 CPU 图像。对 GPU 目标先按平台能力显式调用 `snapshot()`。

## 外部画布与离线录制

`Rect.toQuad()` 按左上、右上、右下、左下生成四边形。`Transform.map(quad)` 保持邻接关系，`PathBuilder.addQuad` 添加闭合轮廓。旋转后用 `quad.bounds` 做粗筛，精确填充仍使用四边形。

`recordDrawing(bounds) { canvas -> … }` 从单位变换开始，保留传入矩形的非零原点。独立录制只接收设备无关资源。需要继承设备时使用已有的 `Canvas.recordDrawing`。

`scoop.graphics.native.withExternalSkiaCanvas(pointer, size)` 在当前线程借用同一版本 Skia 的活画布，继承变换和裁剪。宽高须为后端能表示的有限正数。调用者保持原生目标存活并负责结束页面。回调中不得越过借入的保存层级。离开回调后包装失效，原变换和裁剪恢复。外部画布及独立录制的 `canCreateSurface` 为假，不能创建离屏目标或读取背景。

`Image.fromPixels` 复制自上而下的 sRGB RGBA8 或 BGRA8 行。通过 `PixelAlpha` 选择直通、预乘或忽略透明度。`rowBytes` 至少是宽度的四倍，最后一行可以省略填充。`Image.fromRgba` 保持精确长度检查。

## 使用约定

共享接口采用左上原点的 Double 逻辑坐标，根部只施加一次 DPI 缩放。Canvas 仅在绘制回调中借用；Path、图像、滤镜、记录和目标按所属资源合同关闭。

readPixels 显式同步并返回独立 RGBA8 数据，snapshot 返回独立图像。GPU 图像与目标必须满足设备和线程要求；普通 submit 不等待 GPU，显式读回、drain 和关闭属于同步点。

从 0.1.12 起，`GpuDevice.importImage` 导入的纹理在 Skia 和 GPU 都结束使用后才调用 `NativeGpuImageOwner.release`。视频帧等外部缓冲区可在最后一个平面的引用释放后复用，无需每帧调用 `device.drain()`。完成通知可能在后续提交时处理。持续渲染时复用同一个 `GpuDevice`，关闭设备时会等待队列完成。

macOS／iOS 使用 Metal，Windows 使用 D3D12，Linux GNU（x86-64、ARM64）支持 Ganesh GLES 和 Vulkan，HMOS 使用 EGL／GLES。原生宿主保留设备、窗口 surface 和借用连接到实际 GPU 收尾。文本排版与 SVG 分别由 `scoop.graphics.text` 和 `scoop.graphics.svg` 提供。

## Linux Vulkan

从 `scoop.graphics` 0.1.6 起提供 Vulkan 后端。对 GPU 后端、设备、格式或纹理枚举做穷举匹配的代码需要处理新增的 `Vulkan` 分支。

在创建线程调用 `scoop.graphics.native.linux.VulkanContext.create()`，通过 `offscreen(width, height, scale)` 创建离屏目标。需要 Vulkan 1.1 和图形队列，离屏模式无需连接显示服务器。窗口后端由 [scoop.surface](../scoop.surface/README.md) 在首次附着时选择。

`GpuBackend.Vulkan` 对应的原生设备借用包含实例、物理设备、逻辑设备、图形队列及其族索引。`NativeGpuFormat.Vulkan` 接收 VkFormat 原值。`NativeGpuTexture.Vulkan` 携带 VkImage 和当前布局。导入的二维图像应归同一图形队列族所有，使用 optimal tiling、单层、单采样及 sampled、transfer src/dst 用途。release 回调收到最终布局。`withNativeWrite` 的生产者需要提交到借出的队列并恢复原布局，退出借用时等待该队列完成。常规窗口帧使用异步提交。

## 浏览器 GPU

Wasm GC 的 `scoop.graphics.native` 提供 `Canvas.webElementImage(id, width, height)`。它把窗口当前登记的 HTML 快照导入本设备，返回调用方持有的不可变 `Image`。像素大小来自浏览器。Raster、无快照或不兼容时返回 `None`。替换、卸载和丢失设备时关闭旧图像，绘制前用 `Canvas.isCompatible` 检查。

WebGL 2 使用 Ganesh。启用 WebGPU 的 Wasm 应用可以通过 `scoop.graphics.native.webgpu.WebGPUContext.create()` 配置当前画布。每个实例有独立的设备和图像缓存。目标的 `draw` 借用清空后的离屏画布，`present` 在尺寸仍然匹配时异步提交。关闭目标后再关闭上下文。WebGPU 目标不提供同步像素读回或原生句柄。

使用 SurfaceHost 的应用直接选择 [WebGPU 渲染器](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.surface/README.md)，无需自行创建设备。

## 示例与参考

- [安装预编译 Skia](../../scripts/README.md)
- [绘图与几何合同](../../docs/specs/SCOOP-SURFACE-SPEC.md)
- [GPU 规范](../../docs/specs/SCOOP-GRAPHICS-GPU-SPEC.md)
- [图形效果规范](../../docs/specs/SCOOP-GRAPHICS-EFFECTS-SPEC.md)
- [字体与段落](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.graphics.text/README.md)
- [SVG](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.graphics.svg/README.md)
