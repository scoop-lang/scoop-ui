# 浏览器 UI 的 WebGL 2 渲染、交互与组件 Gallery

2026-12-20 · [实现与实测结果](VALIDATION.md) · [分阶段实施计划](IMPLEMENTATION-PLAN.md) · [B1～B6 已有能力与验收](https://github.com/scoop-lang/scoop/blob/main/docs/wasm/web/VALIDATION.md) · [混合应用设计](https://github.com/scoop-lang/scoop/blob/main/docs/wasm/web/DESIGN.md)

本轮目标是在同一份 `.web` 应用里，用 WebGL 2 或 CPU 绘制完整 Scoop UI Gallery。用户能在桌面和手机尺寸下浏览全部页面、切换五套主题、编辑中文、拖动项目、操作数据表和等待异步示例。上下文恢复时应保留正在编辑的内容。停止操作和动画后，应用停止申请帧。

本文的 W1～W4 指 **Web UI 阶段**，承接 B6。早期[编译器目标计划](https://github.com/scoop-lang/scoop/blob/main/docs/wasm/IMPLEMENTATION-PLAN.md)中的 W1～W6 保留原义。下文的“现状”和各项差距均以实施前的 B6 为基线。设计记录了最初的取舍，正式接口以修订后的规范为准。[验收记录](VALIDATION.md)说明落地差异和仍需真机复核的场景。

| 阶段 | 核心决策 | 对应设计 |
| --- | --- | --- |
| [W1](IMPLEMENTATION-PLAN.md#w1) | 用现有 Skia Ganesh 和 Emscripten 打通 WebGL 2，验证普通 Cone、独立重链、Node 离屏应用 | [构建和绘制](#graphics) |
| [W2](IMPLEMENTATION-PLAN.md#w2) | 在挂载实例内选择后端，保留 Surface 的按需提交、丢帧和关闭语义 | [挂载](#mount)、[帧与恢复](#frames) |
| [W3](IMPLEMENTATION-PLAN.md#w3) | 修复 Web 输入与共享 UI 的单位、事件、焦点和语义映射 | [指针与滚动](#pointer)、[编辑和辅助功能](#editing) |
| [W4](IMPLEMENTATION-PLAN.md#w4) | 同一个 GalleryScene 运行全部目录，复用 core 协程和窗口定时器 | [主题、示例与资源](#gallery)、[交付](#delivery) |

<a name="baseline"></a>
## 1. 基线与任务边界

调研使用 Scoop `622d0e4c2`、[scoop-ui `7e0042f`](https://github.com/scoop-lang/scoop-ui/tree/7e0042fe9d56703247d8bf30a357b1896bb74429dd2b01fc4caac01db1000d94)、[scoop-base-cones `06f2e1f`](https://github.com/scoop-lang/scoop-base-cones/tree/06f2e1f09c234b851aa85fd8d7b6c4192d20c5cbfea2bbc1e7eb216c2c121141)。选源统一为 `wasm32 / none / wasmgc`。开发工作树、[工具链锁定的库提交](https://github.com/scoop-lang/scoop/blob/main/sysroot/libraries/versions.toml)和公开 registry 是三个不同的输入来源，验收时要写明实际使用的版本。

复核时另检查了基础库候选提交 [`2a6f292`](https://github.com/scoop-lang/scoop-base-cones/tree/2a6f292dccae1c74d7d643f006154dd81726267fb8716e93c8a5f9dcf328c64b)。该提交扩展了 Wasm 平台能力，保留单调时钟，[scoop.asyncio 的目标列表](https://github.com/scoop-lang/scoop-base-cones/blob/2a6f292dccae1c74d7d643f006154dd81726267fb8716e93c8a5f9dcf328c64b/src/scoop.asyncio/Cone.toml)仍未包含 Wasm。本计划不依赖这个候选提交。

### 1.1 B6 的实现

- 当时的 Skia 构建启用 Ganesh、GL、WebGL，关闭 Graphite、Dawn 和 WebGPU。对本地目标库与[公开的 scoop.graphics 0.1.4 目标归档](https://registry.scoop-lang.org/packages/scoop/scoop.graphics.json)使用 `llvm-nm -C --defined-only`，均能找到 `GrGLInterfaces::MakeWebGL`、`GrDirectContexts::MakeGL`、`GrBackendRenderTargets::MakeGL` 和 `SkSurfaces::WrapBackendRenderTarget`。符号存在只能说明归档提供了入口，实际链接、绘图和硬件执行分别在 W1 验证。
- [窗口绑定](../../../src/scoop.window/native/wasm/window.c)提前取得 2D 上下文。[CanvasRenderer](../../../src/scoop.surface/src/platform/wasm/renderer.scoop)按物理尺寸和 DPR 复用 RasterSurface 及额外像素缓冲，每个提交帧回读非预乘 RGBA8，通过 [ImageData 和 putImageData](../../../src/scoop.surface/native/wasm/canvas.c)呈现。1920 × 1080 CSS 像素、DPR 2 时，每帧回读 31.64 MiB，60 帧每秒约 1.85 GiB/s。这是像素量估算，实际耗时和带宽需要测量。
- [浏览器套件](https://github.com/scoop-lang/scoop/blob/main/tests/web/browser.mjs)覆盖生命周期、计数器、状态列表和编辑器。计数器拦截 2D 提交并从 2D 上下文读取像素。既有 B6 记录包含三引擎自动化，系统输入法、真机软键盘和读屏验收仍有缺口。
- Web 已选入共享 UI、组件、Material、Lucide、图形、文字、SVG。其余四个主题没有 Web 选源。Gallery 还依赖原生异步库，直接给顶层示例添加目标条件无法编过依赖闭包。

### 1.2 沿用的边界

保留 `wasm32-unknown-wasmgc`、单线程、每次运行独立的 GC 模块和 Emscripten 实例、共用 memory32 与函数表、一个窗口对应一张宿主画布。纯 Scoop 仍输出单个 Wasm。混合应用仍通过 `app.mjs` 加载。Node 离屏绘制不要求 DOM，浏览器 UI 使用已有的 SkParagraph、HarfBuzz、ICU、FreeType 和 SVG DOM。

本轮交付范围是浏览器 UI。WebGPU、Worker 渲染、跨上下文纹理传递、外部 GPU 句柄、通用 JS 互操作、完整 asyncio、Fetch、WebSocket、文件系统、系统级拖放、桌面多窗口、Markdown 和终端另行规划。W4 保留 Gallery 中实际使用的延时、取消和错误传播。页面加载应用资源继续使用既有部署机制。

| 归属 | 本轮职责 |
| --- | --- |
| Scoop 工具链 | 选择 SDK 链接需求，复用构建、重链、缓存和发行流程。编译器不识别 UI 包名、控件或特定着色器 |
| Scoop 的 [Web 装载入口](https://github.com/scoop-lang/scoop/blob/main/runtime/wasm/app.mjs) | 传递挂载选项、暴露实际后端、保留投递与关闭边界。无 DOM 的运行不创建图形对象 |
| scoop.window | DOM 元素、输入、布局尺寸、DPR、可见性、上下文事件、帧通知和截止时间 |
| scoop.graphics | WebGL 句柄、Ganesh、SkSurface、绘制借用、提交、失效和释放 |
| scoop.surface | 后端选择、帧获取、尺寸复核、提交结果和恢复后重绘 |
| scoop.ui、样式和组件 | 依赖上下文的缓存、焦点与语义、控件行为。共享组件无需判断 JS 后端 |
| Gallery 和页面 | 主题、示例模型、字体与资源、错误显示、必要时用新画布重启 |

<a name="graphics"></a>
## 2. W1　从 SDK 链接到第一帧

### 2.1 SDK 请求与产物

[清单检查](https://github.com/scoop-lang/scoop/blob/main/compiler/toolchain/src/manifest.rs)和[最终链接](https://github.com/scoop-lang/scoop/blob/main/compiler/linker/src/wasm/emscripten.rs)在 B6 只接受目标静态归档及 SDK 的 `m`。W1 取消按库名检查，沿用 `[[native.libraries]]`，由 `scoop.graphics` 在 `env = "wasmgc"` 下声明目标默认库 `GL`。在本目标上它表示 Emscripten 提供的 GLES 到 WebGL 绑定，最高支持 WebGL 2。保持既有库名、种类、来源和归档绑定格式。

| 所选输入 | 处理方式 |
| --- | --- |
| 无可达 C 调用 | 保持纯程序输出，跳过 Emscripten |
| 混合程序 | 统一设置 `-sMAX_WEBGL_VERSION=2`。根据实际调用链接，保持原有 EH、memory、table、ES module 和导出设置 |
| SDK 默认库 | 按库键合并，一律向 emcc／em++ 传递 `-l<name>`，例如 `-lm`、`-lc`、`-lGL`。缺少库由 SDK 在最终链接时诊断 |
| 动态库、框架 | 保留现有诊断。静态库按原有种类解析，不能按文件名识别成 SDK 请求 |

[SDK 7.0.5 的默认最高版本为 1](https://github.com/emscripten-core/emscripten/blob/7.0.5/src/settings.js#L413-L427)。最高版本设置与运行时请求版本分别处理。创建上下文时明确请求主版本 2，首版只在 WebGL 2 与 Raster 间选择。避免使用已弃用的 `USE_WEBGL2`，无需完整 GLES 模拟或对应用开放任意链接器参数。先核对同版本 [Skia 的 WebGL 构建输入](https://github.com/google/skia/blob/f326a1e25fc736704063922b9ce76b527b1c5efe/modules/canvaskit/BUILD.gn)，直接链接已有静态归档。无需额外装载 CanvasKit JS 或第三个 Wasm 模块。

- 前端只检查目标支持的库种类，无需查询 SDK 或维护名称白名单。通过现有 SLIB 需求及 [link_wasm](https://github.com/scoop-lang/scoop/blob/main/compiler/linker/src/wasm.rs) 合并。构建、`scoop link` 和 `scoop-link` 得到相同结果。按所选闭包声明决定链接库，不扫描对象符号推断用途。含 graphics 的纯 CPU 消费者也可能声明 GL，实际代码提取依赖普通归档语义，W1 要记录体积差异和 Node 启动结果。
- 对照[最终产物键](https://github.com/scoop-lang/scoop/blob/main/compiler/scoop/src/build/executable/key.rs)验证所选 SDK 需求随产物变化，装载模板沿用已有 `WEB_LOADER` 输入。若现有键遗漏有效链接配置，补充相应配置。运行时选择、浏览器型号、DPR 不参与构建。字体单独更新沿用资源发布逻辑。保持命中时跳过工具探测和链接。
- SDK `GL` 不从 registry 下载。Skia 仍只由 graphics 提供一份目标归档。若 W1 发现缺少真实依赖，依据未解析符号修正构建脚本、公开头或链接参数，再复验文字与 SVG 共用同一份 Skia。

### 2.2 WebGL 上下文与所有权

在 [graphics 清单](../../../src/scoop.graphics/Cone.toml)选入 `src/platform/wasm` 与 `native/wasm`。沿用其他平台的 `scoop.graphics.native.*` 分层，拟在 `scoop.graphics.native.webgl` 给 Surface 提供窄接口。W1 的最小混合程序直接消费该接口，独立于窗口挂载。graphics 不依赖 window。下列名称表示拟议职责，正式签名在实现前明确。

| 对象或操作 | 所有权与约束 |
| --- | --- |
| `WebGLContext.tryCreate` | 只使用本次运行传入的画布。返回可用上下文、未取得 WebGL 上下文，或已取得上下文后初始化失败。保留失败步骤给宿主诊断 |
| `context.target(size, scale)` | 创建一对同尺寸的 GPU 目标，分别用于绘制和呈现。目标引用创建它的上下文，按物理尺寸重建。只允许一个活动帧 |
| `target.draw(block)` | 复用 [RenderTarget 的借用规则](../../../src/scoop.graphics/src/native/target.scoop)，回调结束即收回 Canvas。异常路径同样收回 |
| `target.present()` | 复核上下文和目标，完成同设备合成与提交。报告成功、已失效或具体错误，交给 Surface 决定是否接受这一帧 |
| `context.abandon()` 与 `close()` | 前者用于上下文已丢失，后者释放本实例资源。重复关闭安全。失效后的对象不能重新用于绘制 |

1. 现有装载器向每个 Emscripten 模块传入 `scoopWindow`。在 graphics 的薄桥接层从 `Module["scoopWindow"].canvas` 取得对象。优先使用能接收真实元素的 SDK 路径。拟对固定 SDK 封装 [GL.createContext](https://github.com/emscripten-core/emscripten/blob/7.0.5/src/lib/libwebgl.js#L664-L744)，显式声明所需的 `$GL` 依赖，通过 [Emscripten WebGL API](https://emscripten.org/docs/api_reference/html5.h.html#c.emscripten_webgl_make_context_current) 切换和释放句柄。该内部入口的版本风险由 W1 链接与双实例测试覆盖。禁止按全局 ID 查画布、改写元素 ID 或把 JS 对象冒充 C 指针。
2. 请求 `majorVersion = 2`、alpha、预乘 alpha、stencil 和默认扩展，关闭 depth、上下文抗锯齿与 `preserveDrawingBuffer`。检查实际版本、属性、上下文健康状态和 drawing buffer 尺寸。记录取得 GL 对象的时点，即使后续 SDK 注册失败，也要给 W2 正确的回退判定。
3. 在上下文已激活时依次调用 `GrGLInterfaces::MakeWebGL`、`GrDirectContexts::MakeGL`。绑定默认帧缓冲 0，查询实际 samples 和 stencil bits，校验 RGBA8 与 sRGB 配置。显式 GL 操作后使 Ganesh 的状态缓存失效。通过 `GrBackendRenderTargets::MakeGL` 和 `SkSurfaces::WrapBackendRenderTarget` 包装默认目标，使用 `kBottomLeft_GrSurfaceOrigin`。参考[同版 Skia 绑定](https://github.com/google/skia/blob/f326a1e25fc736704063922b9ce76b527b1c5efe/modules/canvaskit/canvaskit_bindings.cpp#L286-L340)及[现有 GLES 目标](../../../src/scoop.graphics/native/gles/targets.inc)。浏览器负责合成，不调用 EGL 或手动交换缓冲。
4. 沿用 [SGContext、SGTarget、SGCanvas 和 SGGLState](../../../src/scoop.graphics/native/shared/graphics.h)。每个实例在浏览器主线程拥有自己的 GL 注册和 Ganesh 设备。覆盖当前空的 `platformGraphicsAccess` 选择，保证创建、绘制、离屏、提交和释放都在对象所属上下文执行。已是当前上下文时跳过重复切换。独立于 GPU 的资源不要求 DOM 或 GL。C++ 异常在 C 边界内转为已有错误表示，初始化失败按逆序清理，不依赖 GC 终结器。

### 2.3 帧内容和可见性

Surface 的提交规则允许绘制后放弃一帧。浏览器可能在回调返回后合成默认帧缓冲。为避免绘制抛错、窗口关闭或布局改变时暴露半帧，首版为每个有效尺寸保留一张可复用的 GPU 离屏绘制面。

- 通过 `SkSurfaces::RenderTarget` 创建离屏面。每帧完整清理和重绘，Canvas 保留左上原点的逻辑坐标，DPR 仅在绘制入口应用一次。文字、SVG、图像、裁剪、图层及滤镜继续走共享 Skia 路径。
- 提交前最后一次复核通过后，使用 `SkSurface::draw` 或等价的设备内绘制，以单位变换、物理尺寸 1∶1 和 `kSrc` 覆盖默认目标，透明区域也覆盖旧像素。复用[目标提交](../../../src/scoop.graphics/native/shared/drawing.cpp)的 flush 和 `submit(GrSyncCpu::kNo)`。成功表示命令已提交，浏览器决定实际显示时刻。GL 丢失或提交出错可能使默认缓冲无效，由 W2 处理恢复或终止。
- 常规呈现不调用 `RenderTarget.snapshot()`、`readPixels`、`glFinish`、`putImageData`，也不配置等尺寸 CPU 像素缓冲。显式导出、读回 API 保持契约。独立验证 `Canvas.createSurface()` 和 `OffscreenSurface.snapshot()` 能在同一 Ganesh 上下文保留 GPU 图像，检查滤镜和共享图集等隐式回读来源。
- 代价是一次全屏 GPU 合成和一张额外的颜色缓冲。3840 × 2160 RGBA8 约需 31.64 MiB，另计 stencil、浏览器缓冲和缓存。W1 记录分配、复用与释放，W4 测真机峰值。若后续直接绘制到默认目标，必须先证明丢帧与异常时的可见性仍符合规范。

### 2.4 算法分支与原生设备

`RasterPlacement.isGpu` 反映绘制目标是否由 GPU 上下文支撑。[共享图像](../../../src/scoop.ui/src/paint/shared_images.scoop)在 WebGL 帧应能走 GPU 分组路径。它与调用方能否借用原生设备是两个能力。

`canvasGpuDevice` 依赖原生后端编号和句柄，已有 GLES 后端还需要 EGL。拟规定 WebGL Canvas 的 `gpuDevice()` 返回 `None`。将原生设备判断与绘制目标类型分开，避免为 WebGL 伪造 EGL 或空设备。验证显式调用此方法也能重链，检查目标选源与 `sg_gpu_*` 依赖。保留共享像素布局等类型。当时的 GPU 规范以 Web Raster 为基线，并规定 GPU Canvas 返回独立持有的设备。实施前须明确该设备约定适用于可借用原生设备的平台。

<a name="mount"></a>
## 3. W2　挂载、后端选择与失败语义

### 3.1 宿主接口

扩展混合应用的 `run({ canvas, renderer })`。拟议的 `renderer` 只影响窗口呈现，使用字符串 `"raster"`、`"webgl2"` 和 `"auto"`。W2 省略选项时保留 Raster，W4 验证后再评估默认启用 auto。Gallery 从接入起显式使用 auto，测试显式指定两条路径。无需生成两套应用。

- 装载器在创建实例前检查显式参数，未知值使 `run` 以 `TypeError` 拒绝。选项存入本实例的 `events`，窗口之外的程序保持数值退出码。不为 Node 探测画布。挂载句柄保留 `close()` 和 `done`，增加只读 `app.renderer`，初始化前为 `null`，之后保存最近成功选择的 `"webgl2"` 或 `"raster"`。它不代表首帧已显示或硬件加速已生效。
- [window_bind](../../../src/scoop.window/native/wasm/window.c)只检查画布、所属文档、必要事件能力和占用情况，保留缺画布、重复挂载的错误。移除预取 `getContext("2d")`。每张画布同时只允许一个挂载者，独立的两张画布可并行。覆盖不同装载模块共享页面的情况。宿主在挂载期把上下文使用权交给应用。
- 在 [RendererHost.create](../../../src/scoop.surface/src/platform/wasm/renderer.scoop) 选择并持有一个后端，首次正尺寸 `acquire` 才分配目标。纯 window 消费者无需创建渲染器。网页尺寸、DPR 和事件继续由 window 管理。Surface 从本实例读取请求，成功后向装载器写回实际选择。Raster 保留原有画布桥和像素复用，WebGL 不分配其缓冲。

### 3.2 决策表

浏览器[同一画布只能使用已经选定的上下文类型](https://developer.mozilla.org/en-US/docs/Web/API/HTMLCanvasElement/getContext)。必须区分取得上下文之前和之后的失败。提前探测上下文本身就可能改变结果。

| 请求及条件 | 处理 | 宿主观察 |
| --- | --- | --- |
| raster | 只请求 2D，失败时报告不可用 | raster 或错误 |
| webgl2 | 只请求 WebGL 2，检查 W1 创建链 | webgl2 或具体步骤的错误 |
| auto，WebGL 2 完整可用 | 直接采用，后续不尝试 2D | webgl2 |
| auto，未取得 GL 对象，如禁用 WebGL 或画布已有 2D | 请求一次 2D，成功后复用 | raster。两者均不可用则报告两次失败 |
| 已取得 GL 对象，随后接口、Ganesh 或初始目标创建失败 | 回收已建资源，停止此次渲染。禁止在原画布改取 2D | 错误及失败步骤 |
| 运行中上下文丢失 | 进入[恢复流程](#frames)，保留窗口及模型 | 实际后端仍为 webgl2，等待恢复或用户关闭 |

装载或同步挂载失败由 `run` 拒绝。当前 [mountWindow](../../../src/scoop.window/platform/wasm/application.scoop) 的首批窗口事件排在 main 返回之后，通常在 `SceneConnected` 创建渲染器。此时错误走既有语言异常、stderr 与 `app.done` 拒绝路径。保留 `ScoopError` 和宿主异常的区别，在原始诊断中写清后端、步骤与尺寸。初始化失败和设备丢失要有不同处理，避免把用户绘制异常误报为 GPU 不可用。

Gallery 页面拥有自己的画布。若初始化失败或长时间无法恢复，页面提供“用 CPU 重新打开”入口。由用户触发，先关闭旧实例并处理 `done`，再创建新元素并传入 raster。页面明确提示这会重启示例并重置内存状态。通用装载器不替换传入的元素、不自动重跑有副作用的 main。宿主需要确保 CSS 显式约束画布大小，防止内在尺寸反过来改变布局。

<a name="frames"></a>
## 4. W2　帧调度、失效与关闭

### 4.1 正常帧

沿用 [WindowRenderer 与 RenderFrame](../../../src/scoop.surface/src/shared/frame/renderer.scoop) 和 [SurfaceWindow](../../../src/scoop.surface/src/shared/host/window.scoop)。两种后端共享以下顺序。

1. window 读取内容框 CSS 尺寸和 `devicePixelRatio`，物理宽高分别向上取整。只给实际改变的画布维度赋值，避免同值重置缓冲。先更新窗口指标，再投递输入或帧。DPR 单独改变也使逻辑变换和文字缓存重新匹配。
2. `configure` 保存最新指标。`setFrameDemand` 合并请求。窗口可见、有正尺寸、有工作且设备可用时，最多保留一个待执行的 RAF。页面隐藏、宽高为零、设备丢失时阻止新帧，取消已排帧，保留待绘需求。正常截止时间和业务消息继续按 window 的规则处理。
3. `acquire` 复核有效性。临时不可绘时返回 `Deferred`，不进入绘制、不开启帧完成通知。若实际 drawing buffer 被平台限制而持续小于请求尺寸，报告请求值、实际值和失败步骤，避免无休止重试。可绘时按上下文身份、物理尺寸与 DPR 复用目标，生成捕获本次配置的 `Ready`。旧目标若仍在使用，等该帧退出再释放。
4. 绘制结束后，Surface 复核窗口、指标与活动状态，平台帧复核画布物理尺寸、可见性、设备身份和 `isContextLost()`。由此时仍有效的帧调用 `present`。返回 true 后才发布 placements、命中几何和后续 UI 提交状态。返回 false 时不发布新几何，已因尺寸变化失效的几何也不能复用。仍处于打开状态的窗口通知 `Discarded` 并保留重绘需求。绘制代码抛出的异常按原契约清理并传播。
5. `RenderFrame.close` 在所有路径清除绘制占用。仅仍有工作且可绘时再次排帧。恢复可见、尺寸重新有效或设备恢复时主动唤醒一次，即使 `wanted` 已是 true 也能继续。空闲时不靠轮询维持运行。

### 4.2 设备丢失与恢复

在使用 WebGL 的实例上监听画布的 [webglcontextlost](https://developer.mozilla.org/en-US/docs/Web/API/HTMLCanvasElement/webglcontextlost_event) 和 [webglcontextrestored](https://developer.mozilla.org/en-US/docs/Web/API/HTMLCanvasElement/webglcontextrestored_event)。前者在 DOM 回调内立即 `preventDefault()`、置丢失标志并取消 RAF。Scoop 端变更经 `w.send`、函数表和 `events.deliver` 投递，沿用忙时排队与关闭防护。拟在 window 的 Web 选源增加 `Window.observeWebGLContext`，按现有 [observeActivity](../../../src/scoop.window/platform/shared/scene_window.scoop) 模式返回可关闭的订阅。仅 WebGL 渲染器订阅丢失和恢复，关闭时先注销。此跨 Cone 接口先写入 Window 规范，保留共享 WindowEvent 枚举与帧接口。

| 当前状态与触发 | 必须执行的动作 | 后续状态 |
| --- | --- | --- |
| 可用，收到丢失或提交前检测到丢失 | 阻止发布，撤销当前目标，Ganesh 调用 `abandonContext`，跳过等待 GPU 完成的正常清理。对重复通知去重 | 等待恢复 |
| 等待恢复，输入、模型或尺寸改变 | 继续处理业务和记录最新尺寸，保持最后已提交的命中规则。合并重绘请求 | 等待恢复 |
| 等待恢复，收到恢复事件 | 复查真实上下文，作废旧注册与旧资源引用。在恢复后的 WebGL 上重新激活并创建 Ganesh，重新查询缓冲属性，按最新尺寸排一帧完整绘制 | 可用。若再次丢失则继续等待 |
| 恢复后设备初始化确定失败 | 报告具体错误并正常清理可释放对象，交由宿主提供重启选择 | 终止 |
| 等待期间未恢复 | 不轮询、不自动替换画布。保持可关闭，页面可展示等待提示与重启入口 | 等待恢复 |
| 任何状态开始关闭 | 停止接收新事件，忽略迟到的恢复、输入和定时任务 | 关闭 |

失效检查要覆盖绘制过程中先于 DOM 通知返回的底层失败。仅在确认设备丢失且失败来自该设备操作时，按失效帧处理。若当前共享绘制路径无法区分来源，在 graphics 边界增加可识别的失效结果，不能吞掉业务异常。恢复过程中确保旧回调、旧目标和新上下文不会交叉使用。用 [WEBGL_lose_context](https://developer.mozilla.org/en-US/docs/Web/API/WEBGL_lose_context) 验证恢复两次、隐藏期间丢失、恢复前改尺寸和关闭后迟到事件。

### 4.3 缓存与资源回收

- 失效的是设备相关对象。保留控件状态、编辑选区、滚动位置、字体源、已解码的独立 CPU 图像等。检查 [场景绘制](../../../src/scoop.ui/src/layout/scene_drawings.scoop)、[图层](../../../src/scoop.ui/src/paint/layer.scoop)、共享图集和[主题绘制缓存](../../../src/scoop.ui.style/src/theme/surface_drawings.scoop)。沿用 `Canvas.isCompatible` 等现有检查，对不兼容的 Image、Drawing、滤镜或图集从原数据重建。首个恢复帧即使模型未变也须重新绘制。
- 正常关闭时，装载器先执行 `events.detach` 断开 DOM、RAF、定时器和观察器。等最外层回调结束，再由 `events.retire` 驱动 Closing、Destroyed 和 Exiting。按借用结束、UI 及 GPU 缓存、帧目标、Ganesh、GL 注册的顺序释放。保持底层画布引用至释放结束。最后释放应用栈、固定数据和画布占用，完成 `done`。
- trap 或显式退出可能绕过 retire。JS 端仍要解除监听、外部引用与占用，禁止重入中断的 Wasm。单独检查初始化中断、回调内关闭、重复关闭、同类型重新挂载和两个实例交替关闭。清理失败保留最先发生的错误。

<a name="pointer"></a>
## 5. W3　指针、滚动、拖放与系统偏好

W3 可以在 Raster 上先开发。输入路径始终是 DOM → window → Surface 路由 → UI 控件，避免在 Gallery 页面给具体控件注册补丁。实施时保留已有的[输入分发](../../../src/scoop.window/platform/wasm/input.scoop)和[窗口单位约定](../../specs/SCOOP-WINDOW-SPEC.md)。

### 5.1 点击、焦点与取消

- 当前 `pointerdown` 和 `pointerup` 直接传入 `event.detail`，零值被修正为 1。[Pointer Events 的默认规则](https://www.w3.org/TR/pointerevents3/#attributes-and-default-actions)不能提供这里需要的连续次数。拟在每个 Web 窗口按同一鼠标按钮、相邻按下时间及位置计数。首版建议间隔不超过 500 ms、移动距离不超过 4 个 CSS 像素，均为项目选取的初值，验证后写入平台规范。使用事件时间戳和同一坐标系，无需计时器。
- 释放沿用配对按下的次数，四次及以上保留实际次数。超时、移出容差、换键、实际拖动、失焦和异常取消终止后续计数。正常释放捕获不清空历史。验收从真实鼠标输入开始，验证编辑器双击选词、[三击选行](../../../src/scoop.ui/src/text/editor/pointer.scoop)，以及快速移动后回到单击。
- 按 `pointerId` 记录仍活动的触点和捕获，触摸与笔沿用 Contact，保留压力和身份。区分正常 pointerup 后的 `lostpointercapture` 与意外丢失。对 pointercancel、意外丢失、页面隐藏、浏览器窗口失焦、关闭作一次性取消，清除按压、悬停、修饰键、拖放和失效的捕获。当前只看 `e.buttons` 会漏掉按钮已归零的异常路径。
- 画布、当前 textarea、语义子树与编辑菜单属于同一焦点域。内部转焦不清空组合输入或触发窗口级取消。补上宿主 window 的 blur / focus，结合 `document.hasFocus()` 和活动元素判定，合并重复通知。切出页面时不得把仍是 activeElement 的画布误认为有焦点。再次激活不从其他实例抢焦点。

### 5.2 滚轮单位和页面协作

[现有 Surface 转换](../../../src/scoop.surface/src/shared/input/pointer.scoop)会用当前 scale 将物理像素转回逻辑像素。Web 平台入口的 pixel 与 page 分支缺少该倍率。取内容框逻辑宽高 `w, h`、本次事件的 DPR `s`，保持两轴符号一致。

| DOM deltaMode | 交给 Window | 到达无额外变换的 Surface 时 |
| --- | --- | --- |
| 像素 | `PixelDelta(-dx × s, -dy × s)` | `(-dx, -dy)` 逻辑像素 |
| 行 | `LineDelta(-dx, -dy)` | 控件按自身行步长换算 |
| 页 | `PixelDelta(-dx × w × s, -dy × h × s)` | 横向按宽，纵向按高 |

例如 DPR 2 下 `deltaY = 80` 应产生 −160 物理像素、−80 逻辑像素的内容位移。保留小数，不捏造惯性相位。覆盖正负方向、两轴、嵌套滚动及 DPR 变化后的第一条事件。

当前所有 wheel 都先调用 `preventDefault()`。拟参照 `preventBrowserKeyDefault`，在同步可取消的 wheel 监听中保留本次事件。由 Surface 对比[滚动消费](../../../src/scoop.surface/src/shared/input/scroll_consumption.scoop)前后的余量，并合并显式阻止默认行为的结果，经 Web 适配层同步返回。监听注册须允许取消。

- 子控件未消费完时，先把剩余位移交给 UI 祖先。任一控件已消费部分位移，取消整次 DOM 默认滚动以免双滚。完全未消费且没有显式阻止时，交还页面。保留浏览器缩放手势和未处理的系统快捷键。
- 不可取消或只能异步排队的事件无法追溯阻止默认行为。对可能引起双滚的此类事件优先让页面处理，不在稍后重放同一滚动。记录各引擎的差异。触摸沿用画布内 `touch-action: none` 的应用模式，页面周围仍可滚动。嵌入式触摸滚动策略单独评估。

### 5.3 场景内拖放、光标和偏好

现有 [UI 拖动源](../../../src/scoop.ui/src/interaction/drag_source.scoop)允许 Mouse 和 Contact，但 Web 复用的[移动端本地拖放](../../../src/scoop.window/platform/mobile/drag.scoop)要求 `dispatchingContact`。鼠标越过拖动阈值后可能在 `beginDrag` 失败。

1. 保留 UI 的阈值、来源声明和 [native_drag](../../../src/scoop.ui/src/interaction/native_drag.scoop) 路由。将本地会话真正依赖的初始位置与来源分开，允许 Web 传入正在分发的鼠标按钮及 PointerState，或真实 ContactId 及状态。只在有效的按下或拖动分发内启动。其他移动平台继续走 Contact 入口。
2. 复用 DragSession、DropTarget、预览、操作协商和现有截止时间。按来源匹配移动、释放、取消，忽略其他触点。开始拖放时终止点击序列，放下时只完成一次。取消或关闭必须释放捕获、移除预览、停止自动滚动。跨窗口、OS 文件和外部应用拖放留到独立设计。
3. 组件当前[移动端 resizeCursor](../../../src/scoop.ui.component/platform/mobile/cursor.scoop)为空。增加 Web 选源，经 window 映射控件已有的指针意图到画布 CSS cursor，先覆盖文本、可点击、分隔条横纵调整和拖放反馈。按命中与捕获更新，离开、取消、关闭时恢复宿主原值。
4. 目前深浅色按需读取，减少动态效果在初始化采样。通过 `matchMedia` 监听 `prefers-color-scheme` 与 `prefers-reduced-motion` 变化，去重后投递 `ThemeChanged` 及 [deliverPreferences](../../../src/scoop.window/src/preferences.scoop)。系统模式跟随，显式主题选择保持。注销所有监听并确认静止后无多余帧。

<a name="editing"></a>
## 6. W3　编辑、软键盘与可访问性

### 6.1 输入法与剪贴板

沿用[隐藏 textarea](../../../src/scoop.window/native/wasm/editing.c)和 [Scoop 端文本连接](../../../src/scoop.window/platform/wasm/editing.scoop)。编辑器拥有文档和撤销历史。textarea 用于浏览器输入法和辅助技术，始终对应当前连接已确认的 UTF-8 快照。

| 事件 | 处理与去重 |
| --- | --- |
| keydown / keyup | 复用物理键、逻辑键、主修饰键和文本命令。在本次同步消费后阻止对应默认行为。组合期间由输入法处理候选导航、回车和 Escape |
| compositionstart / update / end | 保留组合范围，更新预编辑，完成时提交一次，空提交按取消还原。处理 end 前后到达的最终 input。按本次编辑和已确认快照去重，避免误删下一次相同文字 |
| beforeinput | 现有逻辑在分派前就取消可取消事件。改为只在识别且可以完整接管时取消。文字替换、删除、换行、撤销、重做及剪贴板命令各有唯一写入路径 |
| input | 对不可取消、未知或浏览器直接修改值的输入，复用现有新旧值按 Unicode 标量的差分，向编辑器提交一次替换。若结果已被确认则只同步选区 |
| selectionchange / select | 同步正向与反向选区。DOM UTF-16 端点转换为合法 UTF-8 字节位置，拒绝截断代理对。编辑器沿用字素边界，组合中避免强制重设 DOM 选区 |

- 复用连接号、revision、sequence 与 applied 的确认关系。重入、换焦点、关闭和撤销期间，过期的编辑、候选框位置或异步回调不能覆盖新连接。无法安全对应旧快照时，以最近确认状态重同步。覆盖汉字候选、连输相同字、组合附加符、emoji 组合、RTL、跨行替换、退格、取消和 undo / redo。
- [剪贴板](../../../src/scoop.window/native/wasm/clipboard.c)优先利用真实 copy / cut / paste 事件，异步读写遵守浏览器权限。对异步菜单剪切，先保留原选区与版本，确认写入成功且版本未变后再执行删除。若无法先确认，则在该环境禁用这条菜单命令，保留浏览器原生事件路径。菜单读回时复查连接、焦点和版本。拒绝、不可用与关闭后返回分别验证，保留 `scoopclipboarderror` 的宿主反馈，不把权限拒绝当成空内容。受保护字段按既有规则限制复制，不在日志或语义节点暴露原文。

### 6.2 软键盘与布局

目前 show / hide 有能力探测，状态查询恒为 Unknown。拟在可用时订阅 [VirtualKeyboard.geometrychange](https://developer.mozilla.org/en-US/docs/Web/API/VirtualKeyboard/geometrychange_event)，把键盘矩形转成与内容框一致的 CSS 坐标，取交集并裁剪到窗口。分别处理明确隐藏、可见但不与窗口相交、浮动和底部停靠。通过 `SoftwareKeyboardChanged` 与查询接口提供一致结果。页面是否采用覆盖模式由宿主决定，库避免全局修改页面策略。

无可靠键盘矩形时返回 Unknown。监听 visualViewport 的滚动与尺寸变化，更新画布、候选框、菜单和语义节点定位。页面已经缩小时只使用新内容尺寸，禁止再按原视口差值留空。Gallery 的 `dockedInset` 只使用真实底边交叠。验收包含窄屏输入、旋转、收起、滚动到光标以及切应用后的状态。

### 6.3 浏览器语义投影

[WebProjection](../../../src/scoop.window/platform/wasm/accessibility.scoop)已有名称、描述、部分状态、焦点和单一优先动作。[DOM 端](../../../src/scoop.window/native/wasm/accessibility.c)以 provider 节点身份更新元素。保留这种增量方式，按 [Window 可访问性规范](../../specs/SCOOP-WINDOW-ACCESSIBILITY-SPEC.md)和 [UI 语义规范](../../specs/SCOOP-UI-ACCESSIBILITY-SPEC.md)扩充。

| 代表控件 | 属性和行为 |
| --- | --- |
| 按钮、开关、复选、单选、Tab | 名称、禁用、选中、混合态和焦点可读。Enter、空格、读屏点击只执行一次 |
| 滑块、进度、范围控件 | 映射最小、最大、当前值和可读值。区分仅展示和可调整，按 provider 能力路由增减或设值 |
| 列表、组合框、树、表格 | 映射选中、展开、层级、行列、集合位置及数量。虚拟列表保留可见节点的稳定身份与有效焦点 |
| 对话框、菜单、提示、Toast | 映射模态边界、关闭后的焦点恢复、必要的动态播报。隐藏背景和已销毁节点不可执行动作 |
| 输入框 | 由活动 textarea 承担文本编辑语义，同步标签和输入意图，避免重复朗读，保持受保护值不可见 |

按节点真实能力选择动作和参数，去掉仅取第一个动作的限制。操作时重新验证 provider、节点有效性和当前状态。按键转发、浏览器合成点击、DOM 与 UI 焦点回写都要防止重复。同步清除已移除的属性和关系。窗口缩放、页面滚动、设备恢复后，语义位置对齐已接受的布局。自动化检查可访问树与实际动作，人工验证桌面读屏、手机读屏和系统输入法。

<a name="gallery"></a>
## 7. W4　完整 Gallery、主题与异步示例

### 7.1 应用入口与依赖

以 [Gallery 共享库](../../../src/scoop.ui.component/examples/shadcn/src/Cone.toml)和 [GalleryScene](../../../src/scoop.ui.component/examples/shadcn/src/gallery.scoop) 为唯一页面实现。当前[目录模型](../../../src/scoop.ui.component/examples/shadcn/src/model.scoop)包含 78 项，其中 74 项是控件或功能示例，另有 Settings、Workspace、Data 和 Conversation 四个应用。以仓库实际枚举和目录为准。后续新增入口应同时出现在 Web。

| 位置，均相对 scoop-ui | 拟议变更 |
| --- | --- |
| `src/scoop.ui.style.{shadcn,macos,fluent,liquidglass}/Cone.toml` | 参考 [Material](../../../src/scoop.ui.style.material/Cone.toml) 为共享源码增加 `env = "wasmgc"`。检查清单、依赖和发行选源。保留 macOS 的 AppKit 源与系统取色仅在 Darwin 启用 |
| `src/scoop.ui.component/examples/shadcn/src` | 共享库继续包含全部页面、模型、样式和内嵌资源。移出原生异步依赖。桌面清单直接编译此目录，调整时同步验证两种消费方式 |
| `src/scoop.ui.component/examples/shadcn/web` | 新增独立 executable Cone 与静态页，按 [iOS 清单](../../../src/scoop.ui.component/examples/shadcn/ios/Cone.toml) 的相对路径 `../src` 依赖 `scoop.examples:ui-gallery`。列出入口实际导入的 core、std、platform、ui、style、window 等直接依赖 |
| 桌面、iOS 与 HarmonyOS 入口 | 继续使用各自的窗口与原生异步运行方式。在各自的宿主层提供下节两个操作，按直接导入补齐依赖 |

每次挂载创建一个 GalleryScene，在 `handle(Context(gallery.theme))` 范围建立 [UiHost](../../../src/scoop.ui/src/host/host.scoop) 并调用 `mountWindow`。在 `SceneConnected` 先准备窗口任务，再 `host.attach(window, …)` 创建 `gallery.root(scope)`，将返回的 UiWindow 交给 `gallery.bind`，让材质页操作真实窗口偏好。退出时 `gallery.bind(None)`，释放任务与 UI 根。检查连接失败时的部分初始化清理。采用 [Web 默认字体注册](../../../src/scoop.ui/platform/wasm/application.scoop)，避免传入没有字体的自建集合。

页面负责加载、画布 CSS、可见的错误提示、实际后端标识、关闭和手动重试。导航、搜索、主题和演示操作沿用 Scoop 控件。宽度小于 720 个逻辑像素时显示单栏目录或详情，达到 720 时使用双栏。检查 375、719、720 和宽屏布局，跨阈值时保留搜索、选择、编辑与必要的返回路径。

### 7.2 只解决示例实际依赖的异步操作

共享模型直接使用 `currentApplicationScope()` 和 `currentEventLoop().sleep(Duration)`。其中 TreeLoader 需要真实的 CoroutineScope，其余任务还要支持 Job 取消。建议在 Gallery 示例内部由宿主提供两个操作，分别取得作用域与挂起指定时长。用一个由 GalleryModel 持有的轻量对象传给五个模型，含 [Conversation 应用](../../../src/scoop.ui.component/examples/shadcn/src/app_conversation.scoop)自行构造的消息与问卷模型。绑定发生在首次挂载前，解绑后拒绝新任务。避免进程级当前窗口变量。

- **共享层**只依赖 core 的 CoroutineScope、Job 和 std 的 Duration。模型负责取消旧任务、版本检查和页面卸载。移除共享 `src/Cone.toml` 的两个 asyncio 依赖及对应导入。保留现有桌面测试直接构造模型的用法，在访问任务能力之前完成绑定即可。
- **原生宿主**分别传入取得现有应用作用域的函数及调用原生事件循环 sleep 的挂起函数。延迟到有效应用回调内取作用域。原有原生运行循环、取消和异常边界不变。
- **Web 宿主**在窗口线程用 [startCoroutine](https://github.com/scoop-lang/scoop/blob/main/sysroot/src/scoop.core/src/coroutine.scoop) 进入 [coroutineScope](https://github.com/scoop-lang/scoop/blob/main/sysroot/src/scoop.core/src/coroutine_scope.scoop)，作用域就绪后再挂载模型。作用域主体以可取消挂起等待关闭，不能在创建根组件后立即返回。只经公开 API 获得 scope，不直接调用内部构造器。若当前 Wasm 运行时缺少某一步，先用最小 Cone 复现并修复所需的 core 能力，范围止于这些调用。
- **等待**使用 [suspendCancellableCoroutine](https://github.com/scoop-lang/scoop/blob/main/sysroot/src/scoop.core/src/cancellable_coroutine.scoop) 和 [Window.createDeadline](../../../src/scoop.window/platform/shared/scene_window.scoop) 返回的 [WindowDeadline](../../../src/scoop.window/src/deadline.scoop)。为每个在途等待创建一个截止时间，按单调时钟加 Duration 安排。注册取消清理，若已取消则不再调度。到期先关闭 deadline，再 `tryResume`。调度失败关闭资源并 `tryResumeWithException`。取消与到期相遇只允许一个结果。窗口已有的最早截止时间调度负责合并定时器，无需逐帧检查。
- **退出**在 Closing 时停止接收新任务，取消作用域的 job，让取消处理关闭各 deadline，早于窗口批量退休。任务完成通知区分正常取消、示例预期失败和未处理异常。最后一种交回 UI 的应用错误路径。关闭后不回调已解绑的模型。页面切换只取消该页拥有的任务，窗口级 Toast 可以继续更新。GPU 恢复不重建任务作用域。

| 共享文件 | 必须保留的可观察行为 |
| --- | --- |
| [tree_model.scoop](../../../src/scoop.ui.component/examples/shadcn/src/tree_model.scoop) | 800 ms 后首次加载失败，再次尝试成功。移除 loader 终止旧请求 |
| [toast.scoop](../../../src/scoop.ui.component/examples/shadcn/src/toast.scoop) | 2 秒后切到成功或失败。提前关闭提示后，任务完成不会复活旧提示 |
| [message_model.scoop](../../../src/scoop.ui.component/examples/shadcn/src/message_model.scoop) | 每 180 ms 追加一段，共 12 段。图片另等 700 ms。并发、滚动、选择和中途停止可用 |
| [conversation_model.scoop](../../../src/scoop.ui.component/examples/shadcn/src/conversation_model.scoop) | 每 450 ms 更新一段，共 6 段。附件状态随进度改变。重启后旧任务不能结束新会话 |
| [questionnaire_model.scoop](../../../src/scoop.ui.component/examples/shadcn/src/questionnaire_model.scoop) | 900 ms 后提交完成。只有当前 revision 可以更新结果和 busy 状态 |

数值是现有示例设置的等待时间。浏览器计时可能延迟，自动化应观察顺序、次数和最终状态，避免依赖精确唤醒毫秒数。无需发起真实业务网络请求。

### 7.3 主题、字体与资源

- 五种风格为 shadcn、macOS、Material、Fluent 和 Liquid Glass。Web 采用共享主题的预设调色板，系统偏好走 W3。检查明暗、方向、字号、减少动态效果、减少透明度、对比度、输入草稿与浮层。材质页检查背景滚动、模糊、圆角、组合和实体回退，确认设备恢复后取到当帧背景。先核对着色器、滤镜与图像兼容性，遇到不支持的效果按已有材质策略回退并记录差异。
- 继续以 `--web-resource` 提供字体。装载器在启动前读取 `resources.json` 及全部资源，当前 Web UI 将受支持的字体文件注册到 `sans-serif`。核对每个主题实际请求的族名、字重、中文及 RTL 回退。现有 Roboto 加只含“是”的 CJK 测试子集不足以覆盖 Gallery。按界面和示例语料生成有合法再分发许可的字体集合，附源版本、许可证和子集清单。检查中文、希伯来或阿拉伯文字、组合字符、emoji 和缺字替代。说明任意用户输入的字体覆盖限制。
- Lucide 图标、[GIF 与 Sprite](../../../src/scoop.ui.component/examples/shadcn/src/gif_sprite_art.scoop)及应用插图使用现有资源路径。`assets/orbital-relay.gif` 由 `includeBytes` 嵌入，保留相对目录。检查播放、切页、后台暂停和资源释放。静态部署从非根 URL 启动，验证资源名、MIME、丢失字体及加载失败提示。

<a name="delivery"></a>
## 8. 构建、发布和效果验证

### 8.1 用同一条链路验证候选库与实际消费者

[prepare.py](https://github.com/scoop-lang/scoop/blob/main/tests/web/prepare.py)从 `sysroot/libraries/{base,ui}` 取源码，按发布流程暂存到临时 registry，离线构建四个应用。直接修改旁边的 scoop-ui 工作树不会改变这些输入。开发时让准备脚本显式接收候选库根目录，默认仍取锁定检出。候选与固定版本分开做验证，记录 Scoop、base、UI 和 emsdk 的实际版本。

- 把新增主题加入暂存清单。现有逻辑仅复制单个应用目录，对 Gallery 需要在临时目录保留同级 `src/` 和 `web/`，再构建 `web/`。字体、许可证与 Gallery 页面和编辑器页面分开输出。按版本解析所有正式库，示例私有共享库保持本地路径依赖。
- Scoop 主仓验证 CLI、链接、装载器、浏览器跨库组合和安装后的工具链。scoop-ui 验证每个受影响 Cone、候选库与 Gallery。采用已有 [Skia 准备过程](https://github.com/scoop-lang/scoop/blob/main/scripts/README.md)和[发行组件流程](https://github.com/scoop-lang/scoop/blob/main/scripts/distribution/README.md)。先让工具链支持新的 SDK 声明，再发布使用该声明的库，最后更新消费端及版本锁定。普通消费者只需已发布目标归档和相应 SDK。
- 旧版工具链遇到新 SDK 声明可能在清单检查阶段失败。发行说明写清最低工具链版本与旧库兼容组合。先用本地 registry 复验，再安排正式发布。不要将试验性 GL 声明直接放进尚无兼容工具链的公共包。

### 8.2 证明路径正确，再判断性能

1. **视觉与后端分开验证。** Raster 保留原有 2D 像素断言。WebGL 用浏览器合成后截图验证非对称图形、透明背景、文字、裁剪和交互后的局部变化。独立校验实际后端、绘制目标和没有整帧回读。通过外部测试包装浏览器调用或测试构建统计，避免把长期计数器或调试导出放入发行应用。截图验证不依赖 `preserveDrawingBuffer`。
2. **硬件记录与兼容测试分开。** 软件 WebGL 实现可用于链接与视觉回归。实际加速需要真机确认浏览器图形后端、硬件和驱动，记录浏览器及系统版本、供电和显示刷新率。无法判断时标为未知。WebGL 可用本身不能证明性能提升。
3. **同一发行产物切换后端。** 对同一设备、物理尺寸、字体和交互脚本比较强制 Raster 与 WebGL 2。分别测冷启动、热启动、静止、长列表滚动、编辑、图像动画、材质页和连续缩放。记录请求到首个正确画面、相邻呈现帧间隔中位数与 P95、主线程绘制和提交耗时、长帧、峰值内存、空闲帧数及关闭重挂后的趋势。异步提交耗时不能代表 GPU 完成时间。
4. **拆分体积与成本。** [B6 编辑器记录](https://github.com/scoop-lang/scoop/blob/main/docs/wasm/web/VALIDATION.md)的两个 Wasm 模块分别为 5,701,715 和 5,357,539 字节。首先重测同一个编辑器以分离 GL 链接增量，再报告 Gallery 的两个模块、JS、字体与其他资源的原始大小和实际传输量。记录新增离屏面与纹理占用，浏览器没有可靠显存数据时单列按尺寸估算值。
5. **默认策略。** W4 汇总[验收矩阵](IMPLEMENTATION-PLAN.md#matrix)。只有关键交互、恢复与回退可靠，目标真机的高像素负载有可复现改善，且启动和内存代价可以解释时，才建议将默认值从 raster 改成 auto。证据不足时保持显式选择，记录原因和待测设备。保留强制 Raster 作为兼容及排障路径。
