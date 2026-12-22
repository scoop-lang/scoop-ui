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
"scoop:scoop.graphics" = "0.1.6"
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

macOS／iOS 使用 Metal，Windows 使用 D3D12，Linux GNU（x86-64、ARM64）支持 Ganesh GLES 和 Vulkan，HMOS 使用 EGL／GLES。原生宿主保留设备、窗口 surface 和借用连接到实际 GPU 收尾。文本排版与 SVG 分别由 `scoop.graphics.text` 和 `scoop.graphics.svg` 提供。

## Linux Vulkan

从 `scoop.graphics` 0.1.6 起提供 Vulkan 后端。对 GPU 后端、设备、格式或纹理枚举做穷举匹配的代码需要处理新增的 `Vulkan` 分支。

在创建线程调用 `scoop.graphics.native.linux.VulkanContext.create()`，通过 `offscreen(width, height, scale)` 创建离屏目标。需要 Vulkan 1.1 和图形队列，离屏模式无需连接显示服务器。窗口后端由 [scoop.surface](../scoop.surface/README.md) 在首次附着时选择。

`GpuBackend.Vulkan` 对应的原生设备借用包含实例、物理设备、逻辑设备、图形队列及其族索引。`NativeGpuFormat.Vulkan` 接收 VkFormat 原值。`NativeGpuTexture.Vulkan` 携带 VkImage 和当前布局。导入的二维图像应归同一图形队列族所有，使用 optimal tiling、单层、单采样及 sampled、transfer src/dst 用途。release 回调收到最终布局。`withNativeWrite` 的生产者需要提交到借出的队列并恢复原布局，退出借用时等待该队列完成。常规窗口帧使用异步提交。

## 浏览器 GPU

WebGL 2 使用 Ganesh。启用 WebGPU 的 Wasm 应用可以通过 `scoop.graphics.native.webgpu.WebGPUContext.create()` 配置当前画布。每个实例有独立的设备和图像缓存。目标的 `draw` 借用清空后的离屏画布，`present` 在尺寸仍然匹配时异步提交。关闭目标后再关闭上下文。WebGPU 目标不提供同步像素读回或原生句柄。

使用 SurfaceHost 的应用直接选择 [WebGPU 渲染器](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.surface/README.md)，无需自行创建设备。

## 示例与参考

- [从源码构建 Skia](../../scripts/README.md)
- [绘图与几何合同](../../docs/specs/SCOOP-SURFACE-SPEC.md)
- [GPU 规范](../../docs/specs/SCOOP-GRAPHICS-GPU-SPEC.md)
- [图形效果规范](../../docs/specs/SCOOP-GRAPHICS-EFFECTS-SPEC.md)
- [字体与段落](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.graphics.text/README.md)
- [SVG](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.graphics.svg/README.md)
