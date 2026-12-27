# Scoop 原生 GPU buffer 接入

wasm32 GC 支持 CPU Raster、浏览器 WebGL 2 和可选的 WebGPU。此处的原生 GPU 设备、外部纹理及同步接口只适用于对应机器目标。Raster 帧使用显式像素格式、行距与尺寸，读取前重新取得当前线性内存视图。

浏览器的 `scoop.graphics.native.webgpu.WebGPUContext` 从当前严格请求 WebGPU 的实例取得设备并配置画布。每次挂载独立持有 Graphite 设备、记录器和受限的图像缓存。只允许一个活动注册。呈现前重新检查尺寸和设备。GPU 图像和离屏目标保持设备依赖，不能由不同设备直接消费。不向应用借出浏览器 GPU 原生句柄。

浏览器中 `scoop.graphics.native.webgl.WebGLContext.tryCreate()` 借用本次运行的画布，每个实例同时只有一个活动设备。尚未取得 WebGL 2 上下文时可返回 None。已经取得后创建 SDK 注册、Ganesh 接口或目标失败时报告 GraphicsException。目标仅在所属设备、线程和物理尺寸有效时呈现。关闭释放本次注册，设备丢失时放弃失效资源。恢复必须建立新设备和新目标。离屏图像可保留设备引用，跨设备使用须先检查 Canvas.isCompatible。

本规范扩展 [Surface 的 graphics 资源合同](SCOOP-SURFACE-SPEC.md#7-原生资源与错误)。接口属于普通 `scoop.graphics.native`，不改变 UI 的 Element、布局、输入或帧调度 API。这里管理用于绘图与合成的二维 GPU 像素 buffer，适用于外部渲染器、解码帧、相机、计算输出及离屏处理；原生生产者仍使用所属设备的 API 管理其内部顶点、命令与 staging 资源。

## 1. 设备与格式

有效的 `Canvas.gpuDevice(): GpuDevice?` 在提供原生句柄的 GPU 画布返回独立持有的设备包装，Raster 与 WebGL 画布返回 None。WebGL 的 RasterPlacement.isGpu 为 true。调用者负责 close，可在后续帧复用；该对象与来源画布使用同一实际 context、线程和原生队列，不延长 Canvas 借用。关闭此包装不关闭来源窗口或仍持有资源的其他包装。

`GpuDevice` 提供 backend、createBuffer、importImage、withNative、drain、isClosed 和 close。Metal、D3D12、GLES、Vulkan 是实际 backend，不做 renderer 自动切换。原生设备借用分别提供 Metal device／command queue、D3D12 adapter／device／direct queue，EGL display／context，以及 Vulkan instance／physical device／device／graphics queue／queue family index。原生生产者可在借用中按平台 retain／AddRef 规则取得自己的设备引用、创建长期持有的渲染器或解码器；EGL context 的生命周期仍由来源 context 管理。独立原生对象的线程和队列使用遵循所属平台，访问本库可写 buffer 仍须进入对应借用并满足同队列顺序。

Linux GNU 可选用 Ganesh Vulkan。宿主在创建上下文时选定后端，同一个宿主的窗口共享设备。窗口的 `SCOOP_RENDERER` 未设置或为空时按 `auto` 处理，优先使用 Vulkan，仅在初始化失败时回退到 GLES。Vulkan 窗口要求 Vulkan 1.1、可导出的图像和与 GTK 相容的 DMA-BUF 格式。显式指定 `vulkan` 或 `gles` 时不回退。Vulkan 离屏绘制不依赖 GTK 窗口。窗口的图像在提交后交给 GTK，只有原生消费者和 GPU 都完成使用后才能复用。

`NativeGpuFormat` 分别携带 Metal 的 MTLPixelFormat、D3D12 的 DXGI_FORMAT、GLES 的 sized internal format 和 Vulkan 的 VkFormat 原值。创建时还明确 `GpuPixelLayout`，描述 Skia 如何解释该纹理的通道；这不是格式转换。支持范围由实际设备和后端决定，格式、通道解释、尺寸或可渲染性不相容时失败，不偷偷选择另一格式、软件目标或读回路径。当前通道解释为 RGBA8、BGRA8、RGBA16F、RGB10A2、R8 和 RG8。图像颜色空间显式选择 sRGB 或线性 sRGB；这不扩展窗口的 HDR 呈现合同。

macOS 与 iOS 共用 `scoop.graphics.native.metal.MetalContext`。它借用同一设备上的 Metal 队列及 BGRA8 纹理构造绘制目标，窗口或视图的所有权归宿主。设备和模拟器按自己的目标链接 Metal 与 Skia。

鸿蒙使用 `scoop.graphics.native.hmos.GLESContext.create()` 创建拥有的 EGL / GLES 3 context，以小型 pbuffer 支持离屏操作和无窗口期间的资源收尾。默认 EGL display 与 ArkUI 等宿主代码共享，初始化后为进程保留，context 关闭不对它调用 eglTerminate。它提供借用的 `display`、`configuration`、`nativeContext`，以及 `target(surface, width, height, scale)`、`offscreen(width, height, scale)`、`drain`、`abandon`、`close`；操作均限创建线程。窗口 EGLSurface 由宿主持有，关闭对应 RenderTarget 后才能销毁；target 的创建和绘图不自行 swap。普通 context close 释放自己的引用，已创建的目标和 GPU 图像继续持有实际 context；显式 abandon 排空并终止其原生使用，随后对仍持有资源的绘图访问失败。OHNativeWindow、前后台和 VSync 的生命周期归窗口 / Surface 宿主，图形库不依赖 ArkTS 或启动另一事件循环。

## 2. 可写 buffer

`GpuDevice.createBuffer(width, height, format, layout, colorSpace = Srgb, scale = 1.0): GpuBuffer` 分配同一 context 的可渲染、可采样、单层、单采样二维纹理，初始通道清零；含 alpha 的格式为透明黑，无 alpha 的格式保持其原生不透明解释。GPU 资源由 Skia 管理；native format 保留，尺寸不为 RGBA8 人为换算或限制。scale 只影响 Scoop draw 的根坐标。

`GpuBuffer` 提供像素尺寸、format、layout、colorSpace、scale、draw、snapshot、readPixels、withNativeWrite、isClosed 与 close。draw 和 Canvas 借用沿 RenderTarget，snapshot 返回不可变 GPU Image，后续 draw 或原生写入不改变旧图像。仍有快照引用或 GPU 使用时，下一次写入通过同格式 GPU 存储写时复制；不能让 Skia 的默认格式选择改变原生格式。普通快照与提交不进行 CPU 读回。readPixels 才是显式同步与 RGBA8 导出。

`@Unsafe withNativeWrite(block)` 同步借出设备与当前实际纹理。进入前通知 Skia 内容将改变，保留已交付快照，flush 并异步提交已有 GPU 工作；原生生产者必须在回调返回前把工作提交到借出的同一队列。GLES 使用已激活的同一 context。返回后重置 Skia 的原生状态跟踪，并以队列完成通知保留实际纹理到原生工作结束；即使之后不再绘制，也不依赖下一帧释放或保护资源。D3D12 借用包含当前 resource state，生产者自行建立 barrier，并在正常和异常出口恢复这个状态。Vulkan 生产者在借出队列提交并恢复 VkImageLayout，退出原生写入借用时等待该队列完成。普通窗口提交不等待队列空闲。借用期间拒绝同一 buffer 的 draw、snapshot、读回、再次借用或关闭。

句柄只在回调内有效；下一次借用可能因写时复制取得另一纹理，不允许缓存旧地址。回调不能保存 Canvas、挂起、跨线程或与同一 context 的 Scoop 绘图重入。原生编码已经产生的像素不回滚；异常仍结束借用并恢复后端状态跟踪。外部队列的依赖必须由生产者通过该平台原生 fence／event 在共享队列上排好，不增加统一 fence 数值语义或 CPU 等待来模拟跨平台对齐。

## 3. 导入外部图像

`@Unsafe GpuDevice.importImage(texture, width, height, format, layout, owner, origin = TopLeft, colorSpace = Srgb, alpha = Premultiplied): Image` 以不可变的借用纹理接入 Canvas.drawImage、图像区域绘制、绘图记录和 UI。它不要求外部纹理可渲染，不做像素复制、格式转换或 CPU 读回；生产者在导入前完成同队列提交或原生队列依赖。alpha 描述原生像素的预乘、直通或不透明解释，不修改原生存储。多平面图像按原生可采样平面分别导入，YUV 等颜色转换归原生生产者，不把某个平台的格式能力强加给其他平台。

原生纹理描述分别携带 MTLTexture、ID3D12Resource 与初始 resource state、当前 GLES context 的 texture name，或 Vulkan 的 VkImage 与当前布局。Vulkan 导入要求同设备、同图形队列族、optimal tiling 的二维图像，单层、单采样，带 sampled 和 transfer src/dst 用途。调用方保证它们与声明的尺寸、格式、设备和线程一致。库执行实际需要的格式／设备兼容检查；不能验证的原生句柄有效性仍属于 Unsafe 责任。

`NativeGpuImageOwner` 是 C ABI 值，包含原生 payload、retain 和 release 函数。两函数必须来自纯 native 代码，不能是托管 closure、ForeignCallback trampoline 或 Scoop 静态 callback。导入尝试取得一份引用，失败也配对释放。只有在 Skia 不再引用导入图像，且所有读取该图像的 GPU 命令执行完毕后，才允许调用对应的 release。关闭 Image、Shader 或 Drawing、Skia 销毁外层纹理对象、提交命令以及窗口接受帧都不能单独证明 GPU 已完成读取。多平面图像的每次成功导入独立遵守此约定。

普通绘制保持异步。graphics 在同一上下文内跟踪提交完成，覆盖直接绘制、绘图记录回放、GPU 快照和原生借用前的提交。完成通知可在后续提交或显式同步时处理。完成前保留原生引用，无需生产者逐帧 drain。显式 drain 和设备关闭须处理已完成且无其他引用的导入图像。

release 接收 payload 与该纹理最终的原生状态；D3D12 为最后的 resource state，Vulkan 为最后的 VkImageLayout，其他后端为零。原生池可据此归还或再次写入 buffer。回调可能发生在原生资源清理线程，必须短时、不阻塞、不抛异常、不调用 Scoop／GC／UI；需要线程归属的清理由原生 owner 自己安排。payload 不得是移动 GC 对象裸地址。原生生产者在 release 之前不得修改、回收或重复发布同一存储为其他帧。

`GpuDevice.withNative` 为创建、上传及导入生产者提供同一设备／队列的同步 Unsafe 借用。进入前异步提交 Skia 工作，退出时重置后端状态跟踪；不授予改写已发布 Image 的权限。设备及 buffer 操作仍限 owner 线程。显式 drain／设备关闭排空实际 GPU 使用；普通 buffer close 只释放持有关系，已提交使用由后端完成。

## 4. 验收

所属 graphics Cone 使用真实 Metal／GLES／Vulkan／D3D12 验证：同设备分配、实际原生绘制与 Canvas 合成、快照后再次原生写入、跨 context 拒绝、原生 owner 的成功／失败配对和延迟释放、记录保活、异常／重入／跨线程与关闭，以及平台支持的额外 native 格式。普通 UI 沿既有 Image 绘图消费资源；没有新帧时不采集、上传、提交或呈现。视频暂停和静止的 3D 组件仍须主动停止外部生产及帧需求。

## 5. Android GLES

Android API 30 ARM64 与 HarmonyOS 共用 `scoop.graphics.native.egl.GLESContext` 和 Skia Ganesh GLES 3 后端。调用方在创建上下文的线程使用 EGLDisplay、EGLConfig 和 EGLSurface，默认帧缓冲使用预乘 RGBA8888 sRGB。离屏渲染可在没有窗口时使用独立的 pbuffer。

Android 上只依赖上下文的资源操作可以复用当前线程已绑定的同一显示和上下文，要求读写指向同一个非空表面。指定窗口目标的操作还须匹配该表面。没有可复用的绑定时，显式目标绑定指定表面，其余操作绑定自有 pbuffer。收尾使用自有 pbuffer，不延长借用窗口的生命周期。
