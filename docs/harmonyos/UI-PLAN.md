# 鸿蒙 UI 库移植方案

2026-11-29。调研分支 `codex/hmos-ui-port`，从本地 `main` 的 `48bdb9768`（#282）创建。截至 2026-11-30，U1 的正式图形 / 字体资源、U2 的窗口 / Surface、U3 的真实 UI / 基础语义 / 异步桥、U4 的输入 / 编辑交互、U5 的完整语义 / 系统配置和 U6 的 UI 模板 / Gallery / 安装消费均已完成本轮本机与普通 HAP 验证。逐阶段进展与验证边界见[实施记录](UI-IMPLEMENTATION.md)。

实施分支为 `codex/hmos-ui`。按用户确定的本轮范围，保持以下功能与各宿主资源支持的设计，验证集中在本机 macOS ARM64 与鸿蒙 ARM64 模拟器；其他宿主和真机运行列为后续验收，不阻塞本轮本机交付。每个完整大项验证后提交、推送并合并 `origin/main`；通用编译器或底层缺口单独分支修复，经 PR 合入主线、更新工具链后继续。

推荐沿用 [iOS 自绘 UI 的分层](../ui/IOS-PORT.md)：ArkTS 提供应用与 XComponent 外壳，Scoop 继续运行现有 UiHost、布局、组件、文字编辑和语义模型，Skia 通过 EGL / GLES 呈现。正式首屏必须运行现有 `Label`、`Button`，以真实控件验证整个调用链。

## 1. 已有基础与本轮新证据

主线已经支持独立的 `aarch64-unknown-linux-ohos`、`os = "hmos"`、C / C++ native-app、OHOS libc++ / unwind、ELF TLS、SDK 链接资源和二十七个非 UI 库。`scoop-hmos` 可以在 macOS / Linux / Windows 创建、构建和运行最小 HAP。UI 移植直接使用这些能力，不再沿用早期 musl 身份或外置编译包装。基础库和宿主覆盖见[执行方案](https://github.com/scoop-lang/scoop/blob/main/docs/harmonyos/EXECUTION-PLAN.md)。

[早期图形实验](UI-PORT.md)已验证现有 Skia 图形、中文和 emoji 排版、触摸、普通 GC 与前后台恢复；它没有运行 UiHost 或现有 Button，也没有完整的系统字体、输入法或无障碍后端。其 C++、unwind、RUNPATH 和目标身份问题已由 #282 的正式基础解决，实验结果仍可作为 EGL / Skia 的依据。

本轮另加了一个[可复现的宿主探针](https://github.com/scoop-lang/scoop/blob/main/spikes/harmonyos/ui/host_loop/README.md)，由当前正式 `scoop-hmos new/build` 生成并构建，保留原 Scoop 动态库计数器。环境为 macOS ARM64、SDK 26.0.1.120 / API 26、ARM64 模拟器 `OpenHarmony-7.0.0.105`。C++ 经格式检查与 `-Wall -Wextra -Werror` 编译，ArkTS、HAP 构建及 UI 自动验证通过。

| 本轮实测 | 对设计的影响 |
| --- | --- |
| `OH_NativeVSync_RequestFrame` 的回调线程不同于 NAPI / XComponent 主线程；`uv_async` 投递回到该主线程 | VSync 只能记录帧机会并唤醒 owner，不能直接进入 UiHost 或操作 owner 的 EGL context |
| `uv_poll_t` 成功监听 epoll 描述符，eventfd 触发后在主线程收到一次通知；停止 watch 后关闭成功 | 已有 HMOS `EventLoopNotification.ReadableDescriptor` 可以接入宿主 libuv 主循环，后续复用 `EventLoop.attach` |
| 首次请求收到一帧，空闲后刷新报告仍是一帧；再次请求变为两帧 | NativeVSync 的单次请求适合现有按需帧模型；正式需求合并、取消竞争和动画仍需验证 |
| XComponent 销毁与重建均在 owner 线程回调；创建数从 1 到 2，销毁数为 1，再收到第三帧；Scoop 计数仍为 1 | 渲染 Surface 可以独立于应用托管状态重建；本轮尚未验证正式 EGL renderer 的重建 |
| 字体查询返回 1 个目录、6 组通用字体、10 个别名、4 项字重映射、1 组含 137 条语言回退的配置；含 `und-Arab → Noto Naskh Arabic UI` | 可以使用系统公开配置实现 Skia 字体发现和语言回退；配置存在不等于匹配与绘制已正确 |
| `OH_ArkUI_GetContextFromNapiValue` 返回成功与非空 context；XComponent 的 accessibility provider 也取得成功 | 输入法绑定和虚拟语义树存在公开接入点；尚未 attach 输入法、注册语义节点或验证系统辅助动作 |

探针使用进程寿命的 VSync / dispatch 状态，故不承担正式窗口的回调退休与资源关闭验收。它监听的是自身创建的 epoll / eventfd，没有执行 Scoop `EventLoopSession`；不能将此结果记为窗口异步桥已实现。原始日志、布局 JSON 和 HAP 留在仓库外，仓库只保存探针源码与结果概要。

## 2. 库清单与依赖闭包

按当前生产 `Cone.toml` 计算，`scoop.ui.component` 的依赖闭包是 14 库。其中 `scoop.core`、`scoop.std`、`scoop.platform`、`scoop.math`、`scoop.charset` 已在 HMOS 的 27 库中，其余 9 库如下。测试和示例的依赖不计入生产闭包。

| 新增库 | 主要工作 |
| --- | --- |
| `scoop.graphics` | Skia OHOS 资源，独立于 GTK 的 EGL / GLES 设备、目标和 GPU 资源生命周期 |
| `scoop.graphics.text` | 系统字体管理器、默认家族、别名、字重和语言回退；复用排版与文字边界实现 |
| `scoop.graphics.svg` | 选入公共源码，链接同一 Skia，验证 SVG 解码、文本与绘制 |
| `scoop.icons.lucide` | 选入公共源码与图标资源，验证真实图标渲染 |
| `scoop.window` | UIAbility / XComponent 宿主、Window、事件、系统服务、输入法与无障碍 |
| `scoop.surface` | GLES renderer、帧需求 / VSync、提交和窗口输入连接 |
| `scoop.ui` | 接入公共 UiHost，移动端窗口集成、编辑菜单和语义发布 |
| `scoop.ui.component` | 复用控件；选入移动端 cursor / 交互适配，排除桌面原生集成 |
| `scoop.ui.style` | 选入公共样式接口与规则 |

首屏增加 `scoop.ui.style.shadcn`，共新增 **10 库**。`scoop.window.asyncio` 再增加 1 库；其余 `scoop.ui.style.macos`、`.fluent`、`.material`、`.liquidglass` 增加 4 库。完整现有 UI 集合因此新增 **15 库**，与 base 合计 **42 库**。当前异步窗口桥名为 `scoop.window.asyncio`。

多数公共库只需要正确的目标条件与验证。实际工作集中在 Skia / 字体、window / surface、输入法和无障碍。已有平台库继续补充 UI 的实际调用，不为目录命名额外建立空的 `scoop.os.hmos`。

## 3. 宿主、线程与生命周期

```mermaid
flowchart TB
    A[ArkTS UIAbility / XComponent] --> B[NAPI / C ABI 宿主桥]
    B --> C[scoop.window.hmos / owner mailbox]
    C --> D[UiHost / 现有组件与主题]
    D --> E[scoop.surface / 共享帧调度]
    E --> F[Skia / EGL / GLES / OHNativeWindow]
    V[NativeVSync 回调线程] --> Q[uv_async / owner 投递]
    Q --> C
    I[HMOS epoll 通知] --> P[宿主 uv_poll]
    P --> J[EventLoop.attach / window.asyncio]
    J --> C
```

系统拥有应用主循环。参考 [`UIKitApplication`](../../src/scoop.window/platform/ios/scene.scoop) 和 [`attachUIKitScene`](../../src/scoop.window.asyncio/platform/ios/application.scoop)，提供 HMOS 的宿主连接 / 断开入口，具体公开名字在实施时先写入窗口规范。HAP 不运行桌面的 `Application.run`，也不在主线程阻塞运行独立 `AsyncRuntime.run`。

**owner 统一为实际承载该 XComponent 的应用主线程。** Window、UiHost、Surface、EGL context、输入派发与几何发布都在 owner 上执行。NativeVSync 记录时间戳和帧机会，通过现有 owner mailbox 的原生唤醒回到该线程；`uv_async` 会合并通知，收到通知后应排空已有队列，不能假定一次唤醒只对应一个任务。窗口 deadline 映射宿主一次性定时唤醒，动画由真实帧需求驱动。

异步桥通过 `napi_get_uv_event_loop` 取得宿主 loop，用 `uv_poll_t` 观察现有 HMOS epoll descriptor，收到就绪后调用已有 `EventLoopSession` 的 pump。桥只借用 descriptor，不能自行读取 eventfd 或关闭 epoll。移除 watch 时先停止监听，`uv_close` 完成后再调用 remove 的完成回调，随后由已有 loop owner 释放自身资源。关闭继续使用 `requestClose / onClosed`，宿主在 `onClosed` 前保持事件循环可运行。

生命周期按真实对象分别处理：

1. **进程 / Scoop 模块：** 沿用一次 `scoop_app_init` 与进程内唯一 runtime，模块保留到进程退出。Ability / 页面销毁不等于 runtime shutdown。
2. **Ability / 页面连接：** 持有 Window 与 UiHost。普通前后台保留模型；页面真正断开时停止输入、编辑与语义注册，按已有 lease / 回调退出规则关闭内容，然后完成附着的异步 scope 取消。
3. **XComponent Surface：** 创建时取得窗口与像素尺寸，建立 EGLSurface / RenderTarget。销毁或失效时停止帧需求、取消当前接触序列并释放对应渲染资源；仍存活的宿主连接可在新 Surface 上恢复同一个 UI 模型。跨回调保存 OHNativeWindow 要按 `NativeObjectReference / Unreference` 管理实际引用，不能只保存裸指针。
4. **在途通知：** 撤销需求后允许有限的已排队通知结束，不得续订。退休窗口的 native 回调必须先停止、排空或转为只访问仍存活的 native 状态，再释放托管回调和句柄；需专门验证 RequestFrame 与 Destroy 交错，不能仅凭头文件猜测 Destroy 会排空所有用户回调。

原生回调进入托管代码继续使用 `ForeignCallback` 的 retain / release 与 attach-if-needed 契约。不能把普通静态 `FunPtr` 当成异步托管闭包，也不能让原生或托管异常穿越 C ABI。首个用例只连接一个页面窗口；按实例保存真实句柄即可，不预先建立通用多窗口管理框架。

## 4. 各层实施内容

### 4.1 Skia 构建、GLES 与 Surface

在 [Skia 构建入口](https://github.com/scoop-lang/scoop/blob/main/scripts/README.md#开发-sysroot)中支持 HMOS 目标。[早期实验](https://github.com/scoop-lang/scoop/blob/main/spikes/harmonyos/ui/README.md)记录了可参考的参数，正式构建使用配套 LLVM 的 Clang / LLD / llvm-ar、OHOS sysroot 和正常目标资源路径。

- 保持当前 Skia revision `f326a1e25fc736704063922b9ce76b527b1c5efe`，启用 Ganesh GLES / EGL、SkParagraph、HarfBuzz、ICU、SVG 与现有图像解码。Fontconfig、GTK、Metal、D3D 和本阶段不使用的 Vulkan 不进入该目标。
- GN 的 `target_os = "linux"` 只是上游构建选择；C、C++、汇编和链接都必须使用 OHOS target / sysroot。保留 PIC、ARM64 generic、原生 ELF TLS，以及当前 SDK libc++ 15 所需的 `_LIBCPP_ENABLE_EXPERIMENTAL`。
- 将该 Skia DEPS 所需的 FreeType `264b5fbf5b912b39f98d038bf75d39be0a73f21b` 纳入正式固定源码、构建和许可收集。当前 Linux recipe 依赖宿主 FreeType / Fontconfig，Windows recipe 使用 DirectWrite，不能当成已具备 OHOS 的 FreeType 供应。
- 构建 recipe 根据**目标**选择，macOS 上合并 OHOS ELF archive 使用 llvm-ar，Windows 宿主也不能套 COFF / DirectWrite recipe。原有输入更新与缓存复用规则保持，不增加来源审计或产物收据。

现有 [`graphics/native/linux/gles.cpp`](../../src/scoop.graphics/native/linux/gles.cpp) 和 [`src/platform/linux/gles.scoop`](../../src/scoop.graphics/src/platform/linux/gles.scoop) 混有 GDK context 激活与 GtkGLArea。只抽出 Linux GNU 与 HMOS 两个实际调用方需要的通用 Ganesh / GLES 操作，GTK 入口仍由 Linux 源选择；鸿蒙增加自己的窗口目标和设备激活实现。不能把整个 Linux 文件选进 HMOS。

正式 GPU 后端须覆盖上下文线程、像素格式 / 色彩空间 / alpha、上下翻转、离屏目标、图像读回、已有 native GPU 图像接口、提交完成和关闭顺序。当前 Linux 初始化还要求 EGL 1.5，需要核对鸿蒙实际版本与所用扩展。Surface 零尺寸、隐藏或暂不可用时返回现有 `Deferred` 并等待真实恢复；context loss 按既有错误与重建合同处理。

`scoop.surface` 复用共享 `WindowRenderer.configure / setFrameDemand / acquire` 与 frame scheduler，新增 `src/platform/hmos`、`native/hmos` 适配。一次 VSync 只提供一个帧机会；dirty / 动画 / 完成通知清空后不再请求下一帧。`eglSwapBuffers` 等平台提交被接受后才发布本帧的输入、光标和语义几何；目标失效则 `Discarded` 保留旧几何。普通停帧不强制每帧 `glFinish`，真正销毁 context / Surface 时按资源依赖收尾。依据：[帧调度](../surface/DESIGN.md#6-帧调度与平台协议)、[原生 GPU 图像接入](../ui/infrastructure/NATIVE-GPU.md)。

### 4.2 系统字体与文字

新增 `scoop.graphics.text/native/hmos`，实现现有 `st_system_fonts`、`st_system_family`、`st_data_faces` 平台入口。FreeType 负责文件与 face 读取，小型 SkFontMgr 适配把公开的系统配置映射到现有 FontCollection，复用公共 font catalog、HarfBuzz / SkParagraph 和文字查询代码。

`OH_Drawing_GetSystemFontConfigInfo` 提供字体目录、generic family、alias、weight adjust 和有序语言回退组。本轮已实际取得这些数据。必要的 face 描述可用 SDK 的 `GetSystemFontFullNamesByType` / font descriptor 接口补充，但它们尚未在本探针验证。复制所需数据后调用对应 Destroy，不把 SDK 的 OH_Drawing 类型强转为仓库固定 Skia 的 C++ 类型。

匹配要处理 sans / serif / monospace 默认家族、样式、别名、语言和缺字回退，保留应用注册字体的现有优先级。目录型 `SkFontMgr_New_Custom_Directory` 可以读取文件，但不足以单独实现系统回退；也不能把早期实验的三个固定文件名写成正式后端。

首批使用 `FontCollection(true)` 实际排版中文、emoji 和 SVG 文本；随后验证粗体 / 斜体、组合字符、不同语言的回退、阿拉伯文 shaping、RTL、TTC / 可变字体及自定义字体。系统配置变化后的更新沿实际通知处理，不在每帧扫描字体目录。

### 4.3 window、公共 UI 和主题

[`scoop.window/Cone.toml`](../../src/scoop.window/Cone.toml) 的 iOS 集合已将 identity、geometry、activity、owner mailbox、contact / pointer / gesture、keyboard、text snapshot / command 和 accessibility 模型与桌面应用分开。为 HMOS 选择这些公共源，增加 `platform/hmos` 与 `native/hmos`，实现宿主连接、原生句柄 lease、尺寸 / density、焦点、可见性、投递和系统服务。

坐标以现有窗口逻辑单位为准，XComponent 像素尺寸和输入位置只换算一次。记录稳定的触点 ID，正确处理 move / up / cancel、滚动接管、系统打断和窗口重建。保留平板硬件键盘、鼠标和快捷键的扩展入口；焦点与文字输入不能重复投递同一次输入。系统返回先交给实际页面导航 / 弹层语义，不能等同于退出整个 Scoop runtime。

`scoop.ui` 的 UiHost、布局、状态、事件路由、编辑模型和组件主体共用。iOS 的无桌面窗口集成、移动 cursor 适配可以按实际内容抽到移动端公共源；`platform/ios/text_menu.scoop` 依赖 `UIKitEditMenu`，不能一起选入 HMOS。鸿蒙需接通现有编辑命令和可用动作，再选择系统菜单或已有树内菜单。桌面标题栏、MenuBar、托盘和文件对话框继续按调用方选择，不填空实现。

首个真实页面使用 shadcn 主题、Label、Button、SVG 图标；后续加入 ScrollArea、Input、Popup 和其他现有控件。另外四个主题主要是公共绘制与资源选择，仍需验证 SkSL、模糊 / 背景采样、中文和触摸交互，不能仅以编译成功宣布主题可用。

### 4.4 输入法、剪贴板与键盘遮挡

SDK API 26 中，`OH_InputMethodController_AttachWithUIContext` 接收 `ArkUI_ContextHandle`（该接口 since 23），由 `OH_ArkUI_GetContextFromNapiValue` 从宿主的实际 UIContext 转换。不是把 `napi_value` 直接传给输入法。TextEditorProxy 的寿命覆盖 attach 到 detach；焦点切换、页面断开和失败路径都要释放实际注册。

把 insert / delete / selection、`SetPreviewText` 与 `FinishTextPreview` 映射到现有文本事务，明确 UTF-16 code unit 与 Scoop UTF-8 / grapheme 边界的换算。输入法同步查询读取已发布的文本快照；回调线程尚未实测，须先查明，再让编辑动作在 owner 上执行，避免跨线程直接修改 UiHost 或互相同步等待造成死锁。候选位置、光标和 selection 更新使用同一窗口坐标变换与最新有效编辑状态。

使用窗口 avoid-area / 键盘变化把实际遮挡交给现有 reveal / scroll 机制；浮动键盘不能一律当成全宽底部 inset。剪贴板先接纯文本，复用 window 的数据与编辑命令模型，通过公开 Pasteboard / UDMF API 处理系统允许的读写及实际错误。需验收系统粘贴授权 / 用户手势路径，而不是用读取失败返回空串掩盖问题。

关键用例是中文拼音组合、选词与提交恰一次，随后编辑含 emoji / 组合字符的文字；核对选区、连续删除、候选框、软键盘避让、复制粘贴、硬件快捷键与失焦。`uitest` 直接注入已提交文字不能替代真实输入法组合验收。

### 4.5 无障碍与系统配置

XComponent 的 `OH_NativeXComponent_GetNativeAccessibilityProvider` 和 `OH_ArkUI_AccessibilityProviderRegisterCallback` 可承载现有语义树。复用 Scoop 语义节点的稳定 ID、角色、名称、状态、父子顺序、几何和动作；首屏就接通 Label / Button 的基本语义与激活，随后扩展滚动、编辑、辅助焦点和文本查询。

原生查询读取已发布的不可变语义 / 几何快照，动作回到 owner。提供者的线程、同步返回要求和注销方式仍要实测；只有 provider 句柄不代表系统能发现任何 Scoop 控件。几何随 Accepted 帧发布，旋转、滚动、裁剪和缩放后与真实画面一致，不用矩形包围盒替代已有精确命中。

主题、density、系统字体比例、locale、窗口尺寸、方向和安全区从实际 UIAbility / UIContext / Window 通知更新；高对比度和减少动态效果等偏好按现有模型逐项核对 SDK 来源与行为。保持窗口实例与快照归属，不引入另一套无障碍树或通用配置中心。模拟器验收后，在真机验证屏幕朗读、按钮激活、滚动和文字编辑。

## 5. scoop-hmos、资源包与各宿主

执行 `scoop install scoop:scoop-hmos` 后，`scoop hmos new` 默认保留最小 native-app 计数器，可显式选择 `--template counter`；`--template ui` 已实现，生成 XComponent 宿主、C ABI 连接表、UI 生命周期桥和一个使用 shadcn、中文 Label 与 Button 的 UiHost 页面。两种模板共用跨宿主工具，应用直接编辑生成的 Scoop / ArkTS / C++ 文件。具体入口见[工具说明](https://github.com/scoop-lang/scoop-hmos#两种模板)。

最小模板使用 `OHOS_STL=none`。SDK 的 XComponent C++ 头引用 `<vector>`，正式 UI 宿主选择 SDK `c++_shared`；HAP 包含 Scoop 模块、NAPI 桥接与对应的 libc++ 动态库。NAPI 宿主与 Scoop 模块保持 C ABI 边界，Skia 与 Scoop 自身 C++ 继续使用正式 target 规定的运行库与 unwind；不跨 DSO 传 STL / Skia 对象或转移 C++ 分配的所有权。

[HMOS Gallery](../../src/scoop.ui.component/examples/shadcn/hmos/README.md)沿 iOS 示例的组织方式，在同级提供 native-app 宿主，消费现有 `examples/shadcn/src` 公共 Gallery Cone；通过窗口异步桥运行组件、主题和应用组合。

发行沿现有组件设计：

- 在 `scripts/release.toml` 的 HMOS 集合登记验证通过的 GUI 库，利用已有 `split_gui_cones` 分出 `lib-gui-aarch64-unknown-linux-ohos`，base 保持 27 库。
- `prepare_hmos_dependencies` 增加正式 Skia 准备；`DISTRIBUTION_TARGETS`、`assemble_gui_libraries` 与 `collect_gui_libraries` 接入 HMOS，收集 Skia / FreeType / Lucide 等实际许可，不引入 GTK / Fontconfig / 托盘资源。
- GUI 与现有 base / native 同为目标组件，可以由生产宿主构建一次，供六类宿主共享。宿主命令与 SDK 的 HDC / Hvigor 等工具仍按宿主选择。普通使用者安装预编译组件后不需要 GN、Skia 源码或 FreeType 构建环境。
- 本轮在 macOS ARM64 完成资源生产与模拟器用例。Linux x86-64 GNU、Windows x86-64、macOS x86-64、Linux ARM64 GNU 与 Linux x86-64 musl 共用相同的目标组件；这些宿主的新版 UI HAP 运行另列后续验收，不以基础计数器已通过或配置登记替代 UI 运行结果。
- 保留正常的输入变化、失败不发布和缓存命中测试；不通过移走编译器 / 源码证明缓存，也不要求每个宿主重新构建未变化的 GUI 资源。

本阶段仍以已验证的 API 26 / ARM64 为基线。头文件中部分接口的较早 `since` 不足以证明较低系统完整兼容。真机签名、安装与 GPU 行为单独验收；2026-11-30 已完成首轮签名 Gallery 部署与实际出图，范围及宿主兼容修复见[实施记录](UI-IMPLEMENTATION.md#真机首轮部署)。

## 6. 实施顺序与通过条件

每阶段先修订受影响的库规范，再改实现与相应编程材料。按已通过验证的阶段登记目标资源，不提前把完整 UI 后端列为已支持。

| 阶段 | 交付与主要入口 | 通过条件 |
| --- | --- | --- |
| U1 · 正式图形和字体资源 | Skia 的 OHOS 构建配置、FreeType / 许可、graphics / text / svg / icons 的源码条件与 native 适配 | 使用正式 OHOS target / sysroot 构建；普通 HAP 离屏色块、SVG 图标、中文 / emoji 像素及文字边界正确；使用系统字体集合而非三个实验别名；必要 GLES / GPU 合同通过 |
| U2 · 窗口与帧 | HMOS window 宿主、原生 lease、GLES Surface、owner mailbox、按需 VSync | 真实 SurfaceContent 出帧；静止不继续请求回调；动画可启停；resize / density、前后台、零尺寸、Surface 销毁重建、关闭时在途通知正确；Discarded 不发布新几何 |
| U3 · 真实 UI 与异步桥 | UiHost、Label / Button / 图标、shadcn、基本语义；`scoop.window.asyncio` 宿主 watch | 点击与辅助激活均恰加一次；旋转后命中对齐；后台恢复保留模型；I/O / timer 能唤醒 UI；关闭 scope 与移除 watch 完成，无已关闭对象回调 |
| U4 · 触摸、滚动与编辑 | 多指与取消、ScrollArea / Input、TextEditorProxy、剪贴板、编辑菜单与键盘避让 | 真正中文输入法组合 / 选词、emoji 删除和选区正确；拖动与轻点区分，取消不误点；浮动 / 软键盘、硬件快捷键、复制粘贴与失焦通过 |
| U5 · 完整语义与适配 | 滚动 / 编辑语义、辅助焦点、字体比例、主题 / locale、安全区和可变视口 | 系统能查询并操作 Scoop 语义树；放大文字、旋转、窗口尺寸变化后绘制 / 输入 / 焦点框一致；各主题和 Gallery 的实际控件组合通过 |
| U6 · 工具与安装交付 | 可选 UI 模板、共享 GUI 组件、HMOS Gallery、安装消费流程 | 本轮在 macOS ARM64 消费迁移后的预编译 sysroot，构建真实模板与 Gallery HAP，通过交互、生命周期和配置验证；六类宿主分别记录支持与运行状态；另已追加真机签名与 Gallery 出图验证，其他宿主、整包发行、DevEco GUI 和更多真机 GPU / 屏幕朗读场景仍待验收 |

U1 可以先用独立最小 HAP 验证，但 U3 的验收必须进入现有组件链，不继续扩充手写命中区域。U3 的异步桥已通过独立普通 HAP 的 TCP / timer、根取消、回调失败与 watch / 窗口 lease 退休验证；真实 UiHost / 控件、系统语义查询和外部线程辅助激活也已通过普通 UI HAP 验证。一般控件 / 布局 / 文字行为放在所属 Cone 的 release 测试；HAP 生命周期、输入法、无障碍和跨线程关闭用必要的宿主验证；编译产物、链接与 CLI 才使用对应 fixture。GC stress 仅用于独立的回调 / GC 定向用例，不用于完整图形初始化。

U1–U6 已通过本轮本机与模拟器验收。U4 已验证小艺真实选词提交、原生组合回调、长文本全局选区、剪贴板、滚动菜单与同窗文本拖放；窄键盘遮挡和 Unicode 快捷键通过公共宿主接口验证，实际浮动键盘及外接键盘布局仍待对应设备验收。完整编辑 / 滚动语义和系统配置已通过 U5；U6 已通过正式模板、Gallery、返回收起键盘、前后台及迁移安装目录后的构建消费。真机已追加首轮 Gallery 部署验证；其他宿主的新 UI HAP、整包发行与更广泛的真机 GPU / 屏幕朗读行为仍属于后续验收。

本方案不改变已确定的 PCRE2 关闭 JIT 和 TLS 信任规则。HiLog 后端、完整进程 / TTY / PTY、Vulkan 和其他新增系统服务继续留在各自后续范围。

## 7. 依据与规范入口

- 本地官方 API 26 SDK：`native_vsync/native_vsync.h`、`ace/xcomponent/native_interface_xcomponent.h`、`arkui/native_node_napi.h`、`arkui/native_interface_accessibility.h`、`native_drawing/drawing_text_typography.h`、`native_drawing/drawing_text_font_descriptor.h`、`inputmethod/inputmethod_controller_capi.h`、`inputmethod/inputmethod_text_editor_proxy_capi.h`、`database/pasteboard/oh_pasteboard.h`、`native_window/external_window.h`。本轮实际运行结果见第 1 节，其余接口以头文件存在和待验证方案区分。
- [native-app / ForeignCallback runtime 契约](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-RUNTIME-SPEC.md)、[实现与目标规范](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-IMPL-SPEC.md)、[窗口规范](../specs/SCOOP-WINDOW-SPEC.md)、[Surface 设计](../surface/DESIGN.md)、[UI 规范](../specs/SCOOP-UI-SPEC.md)、[编程材料更新工作流](https://github.com/scoop-lang/scoop/blob/main/docs/scoop-programming/UPDATE-WORKFLOW.md)。
