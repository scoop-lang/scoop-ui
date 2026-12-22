# 鸿蒙 UI 实施记录

实施方案见 [UI-PLAN](UI-PLAN.md)。U1–U6 在 macOS ARM64、仓库 LLVM 22.1.8、Native SDK 26.0.1.120 / API 26 和 ARM64 模拟器验证。2026-11-30 增加同一宿主上的真机签名、Gallery 安装与实际出图验证，范围见末节；其他宿主和其他系统版本仍待验收。源码登记和资源包支持不代替实际运行结果。

## U1：正式图形与系统字体

2026-11-29 完成。正式 OHOS recipe 构建固定版本 Skia 与 FreeType，启用 EGL / GLES、HarfBuzz、ICU、SkParagraph、SVG 和图像解码。产物进入目标 sysroot，GUI 组件收集四个库（graphics、text、svg、Lucide）、Skia archive 及实际许可，base 仍为二十七库。宿主 recipe 根据目标合并 ELF archive，不依赖宿主 GTK / Fontconfig。

`scoop.graphics.native.hmos.GLESContext` 提供 owner 线程上的 EGL context、窗口目标与离屏目标，复用现有 GPU 资源接口。默认 display 与 ArkUI 共享，进程内保留；关闭独立 context / pbuffer 不调用 `eglTerminate`。字体管理器读取系统公开配置，使用 FreeType 读取字体，处理 generic、alias、字重、可变字体轴、locale 和有序缺字回退；不跨系统 Skia ABI 传递对象。应用注册字体继续按公共合同优先匹配。

验证范围与结果：

- 正式 Skia 构建、四个库的 release 预编译和 API 文档生成通过；HMOS GLES API 搜索结果包含正确的目标 import 路径。
- [普通 HAP 验证](https://github.com/scoop-lang/scoop/blob/main/tests/hmos-native-app/graphics/README.md)通过：复用十二个现有 Cone 测试方法，覆盖 GLES、GPU buffer、GPU image、跨 context、快照存活、关闭顺序、通用字体及多语言回退；另验证离屏像素、真实 SVG 图标、中文 / emoji 排版、UTF-8 边界和前后台恢复。
- 模拟器 shell：SVG 13 项、Lucide 1 项通过。graphics 的 83 项中，62 项通过，21 项因 shell 中 `eglInitialize` 失败而无法运行；text 的测试进程在系统动态库加载阶段被 shell namespace 阻止（`libark_jsruntime.so`），未进入断言。GUI 运行结果以上述普通 HAP 为准，没有将 shell 的完整 GPU / text 测试记为通过。
- macOS 通用系统字体回归 3 项通过，覆盖共享字体匹配改动及 native 编译选项。
- 资源打包与 recipe 测试 41 项完成（其中 5 项按宿主条件跳过），真实 GUI staging 验证四个 slib、Skia archive、FreeType / Lucide 许可收集。Python Ruff、native 严格编译和格式检查通过。

正式构建中暴露的 HMOS C++ 预处理参数问题已通过独立 [PR #287](https://github.com/scoop-lang/scoop/pull/287) 合入主线：预处理后的对象编译不再重复传系统头目录。真实 SDK 编译回归通过，本机工具链已更新后重新构建上述四库与 HAP。

原始日志和生成产物保存在仓库外的 `scoop-validation/hmos-ui-implementation-20261129`。HAP 验证结束自动卸载本次应用并清理生成工程和设备布局文件；可复用的依赖与构建缓存保留。

## U2：窗口与按需呈现

2026-11-29 完成。新增 `scoop.window.hmos.HarmonyApplication`，借用 NAPI 主线程的 libuv loop，连接逻辑 Window 与可替换 XComponent；Surface 使用正式 GLESContext、NativeWindow 引用和 native lease。公共帧调度与动画继续共用；NativeVSync 在回调线程只标记帧机会，经 libuv 和 owner mailbox 进入托管代码。进程寿命的 VSync 接收者不保存已退休窗口；每窗 libuv handle 关闭完成后才释放 native 状态。

普通 [窗口 HAP](https://github.com/scoop-lang/scoop/blob/main/tests/hmos-native-app/window/README.md)在 ARM64 模拟器 `7.0.0.107(SP8DEVC00E999R4P11)` 通过：真实 SurfaceContent 的色块 / 三角形裁剪像素、跨线程 post 与 owner 检查、单次 / 取消 deadline、空闲时实际 VSync 请求与回调均停止、动画、resize、零尺寸主动请求帧、density 变化导致 Discarded 且保留已接受的输入几何、Surface 重建保留模型、触摸、前后台和带在途通知的关闭。内容与 Window 各关闭一次，随后无新增绘制或请求。

两项设备行为已在后端闭合：模拟器 GL_STENCIL_BITS 返回 4，而实际 EGLConfig 为 8，窗口目标改为读取创建时的 EGL 配置；零高度布局不更新 XComponent 的 native Surface 尺寸，宿主通过 onAreaChange 发布 `HarmonyViewState.viewport`，Surface 与实际视口不一致时暂缓呈现。系统 Unicode 操作显式调用公开系统 ICU，避免同 Skia 内置 ICU 的同名符号混用。

window / surface 的 OHOS release 预编译、native 严格编译与格式检查、离线 API 文档及 HarmonyApplication / viewport 查询通过。GUI staging 收集六个 slib、Skia 和许可；HMOS 资源清单目前为 base 27 加 GUI 6，共 33 库。打包测试 5 项、macOS window 生产源码检查通过；后者仍报告原有的未使用绑定警告。输入法连接与 UTF-16 / UTF-8 转换已有实现，中文组合、剪贴板、硬件字符输入和无障碍尚未完成设备验收，不能用本阶段结果宣称这些服务已可用。U3–U6 继续推进。

## U3：异步宿主桥

2026-11-29 完成 U3 的 `scoop.window.asyncio` 部分。HarmonyEventLoopHost 借用 NAPI 主线程的 libuv loop，以 uv_poll 观察现有 epoll 后端；uv_close 完成后才交付 watch 移除。attachHarmonyWindow 在附着根作用域内创建 Window，关闭等待窗口销毁、子任务清理与 watch 退休。HarmonyApplication 的 onFailure 将 deadline / proxy 等宿主回调错误交给异步连接助手，最后保留在 onClosed 的结果中。

[普通 asyncio HAP](https://github.com/scoop-lang/scoop/blob/main/tests/hmos-native-app/asyncio/README.md)验证通过：真实 TCP / UDP、timer、窗口 deadline、Context 继承、后台线程经 proxy 唤醒、借用 fd 不被读取或关闭、安装失败及非内联注销。显式关闭、根取消和业务回调失败三条路径都完成在途 UDP 的异步清理及窗口 lease 释放，Window.Destroyed / onClosed 各一次，关闭后无业务回调；GC 后仍正确退休。

window / window.asyncio 的 OHOS release 构建、native 格式与严格编译、Python Ruff、离线 API 文档和两个 HMOS 入口的实际查询通过；macOS window.asyncio 生产检查通过。打包测试 5 项及真实 GUI staging 通过，发布清单增至 base 27 加 GUI 7，共 34 库。生成 HAP 工程、安装应用及设备布局已清理，日志仍在仓库外。UiHost / 基础控件与无障碍继续作为 U3 的下一部分实施，尚不宣称 U3 整体完成。

## U3：真实控件与基础语义

2026-11-29 完成 U3 的其余部分。OHOS 选入公共 UiHost、component、style 与 shadcn；iOS 的无桌面窗口集成、移动 cursor 和场景内拖放模型提取为两个移动平台共用。窗口增加基于 XComponent accessibility provider 的语义适配：原生查询读取不可变发布快照，外部线程的动作经 owner 队列执行；关闭 / 重绑退休旧实例，旧动作返回不可用。SDK 的 32 位节点 ID 单独映射现有语义身份，普通查询使用窗口局部物理坐标，由 ArkUI 加上 XComponent 的屏幕偏移。

[普通 UI HAP](https://github.com/scoop-lang/scoop/blob/main/tests/hmos-native-app/ui/README.md)在同一 API 26 模拟器通过：现有 Label、Button、Lucide 图标、中文与 emoji 实际出图；触摸和外部线程辅助激活各加一次；真实 TCP / timer 更新界面；resize 和真实横竖屏切换后按钮命中正确；Surface 重绑、前后台保留模型；空闲时 VSync 停止；关闭完成在途 UDP 清理、Window / UiHost 各关闭一次，后续辅助动作被拒绝。语义查询由系统 `uitest dumpLayout` 执行，动作由测试应用调用系统注册回调；完整屏幕朗读服务仍属于后续真机验收。

本批也接入纯文本系统剪贴板、原生编辑菜单、触觉和场景内拖放预览，使公共 UI 源码具有对应的平台实现；这些交互仍须在 U4 单独做设备验收，不能由首屏通过推定可用。独立 PRIMARY 选择区按移动平台合同返回无内容，不模拟平台不存在的服务。

window / surface / window.asyncio / ui / component / style / shadcn 的 OHOS release 构建、native 严格编译、Scoop 格式和 Python Ruff 通过；macOS UI、iOS window 生产源码检查通过。iOS UI 的独立检查因本机缺少 iOS 模拟器 charset 预编译库未执行完整，不计为通过。window API 文档及 HarmonyEditMenu 查询通过；准备脚本测试 8 项、真实 GUI staging 通过。当前发布集合为 base 27 加 GUI 11，共 38 库。HAP 工程、设备布局和安装应用均已清理，截图与日志保存在仓库外。

## U4：输入、滚动与编辑交互

2026-11-30 完成。宿主将实际 `napi_env` 交给 `HarmonyApplication.bind`，完整正文和全局选区通过公开 `inputMethod.changeSelection` 通知系统，避免 NDK 通知接口的 8,192 UTF-16 单元限制。原生 Attach / Detach 与异步通知按输入连接顺序执行；退休后在途通知只保留原生状态。TextEditorProxy 在主线程处理 UTF-16 / UTF-8 转换、组合接受、反向选区和字素删除。ArkTS 从获得焦点的 XComponent 的祖先节点转发带 Unicode 的按键，软件键盘发布相对于 Scoop 内容的真实遮挡矩形。

[普通输入 HAP](https://github.com/scoop-lang/scoop/blob/main/tests/hmos-native-app/input/README.md)从全新模板构建并完整验证通过：

- 小艺中文 QWERTY 实际触摸 `n`、`i`、候选“你”，正文只提交一次；在 10,000 字符文档末尾继续真实输入，查询与选区保留全局坐标。本版小艺在候选栏保存组合，没有调用 SetPreviewText；连续组合事务另由已注册的原生回调验证，二者不混记。
- emoji / 组合字素删除、反向 UTF-16 选区、非法代理对分割、完整长文查询；真实 Shift+Left / Backspace 与公共 Unicode Ctrl+A / repeat 接口；Surface 重绑合成释放按住的键。
- 授权后的纯文本剪贴板、空文本、中文 emoji、换行规范化及不支持格式错误；原生编辑菜单禁用动作、滚动到末项、激活恰一次且保持输入焦点；同窗选中文本移动到另一个真实 Input。
- 实际双指、ScrollArea 滚动接管且不误点、后台取消尚未结束的接触；底部编辑器随真实键盘滚动显露；窄遮挡矩形保留宽度；重绑保留模型，关闭后所有输入代理均退休（最终 attached = retired = 15）。

API 26 模拟器上的原生 Dialog 生命周期回调没有返回注册的 userdata，菜单改用实际 root 节点的布局 / 消失事件管理定位和退休。菜单可在键盘上方滚动；触觉请求的设备操作失败按现有合同返回 Unavailable，不宣称验证了物理振动。HDC 按键不提供 Unicode，公共字符接口验证不能替代真实外接键盘布局；窄遮挡注入也不替代真实浮动输入法模式。完整语义编辑 / 滚动与真机屏幕朗读继续在 U5 及后续设备验收处理。

受影响的 OHOS GUI 库 release 构建、生产与 HAP 原生代码严格编译 / 格式、Scoop 格式、Python Ruff、window API 文档生成和新增接口查询通过。资源集合仍为 38 库。原始日志和截图保存在仓库外，生成工程、安装应用及设备临时文件清理后继续复用依赖缓存。

## U5：完整语义与系统适配

2026-11-30 完成。原生语义批量查询按广度优先返回相邻兄弟节点，符合系统消费者的遍历方式，普通语义身份与焦点导航保持原顺序。滚动容器从实际可滚动的子滚动条投影动作；编辑器的辅助点击转为输入焦点。HarmonyViewState 增加可选 reduceMotion，字体比例和减少动态共同发布现有 InteractionPreferencesChanged。其余四套共享主题选入 HMOS，正式资源集合增至 base 27 加 GUI 15，共 42 库。

[语义与配置 HAP](https://github.com/scoop-lang/scoop/blob/main/tests/hmos-native-app/accessibility/README.md)从全新工程构建通过：系统查询多个编辑器、滚动区域与按钮；独立线程执行辅助焦点、清除、输入焦点、设置文字、反向 UTF-16 选择、光标与非法边界、受保护字段拒绝、按钮激活和双向滚动；节点原生 ID 保持稳定，关闭后旧动作被拒绝。参数动作通过测试自有的 SDK 参数读取适配进入实际注册回调，不等同于完整屏幕朗读服务验收。

正式应用配置 API 将字体比例从 1.0 改为 1.6，布局、语义边界和实际触摸一起更新；深色模式、阿拉伯语 RTL / locale 及恢复通过。配置必须消费 onConfigurationUpdate 的参数，同步通知中 context.config 可能仍是旧值。五套主题实际出图且保留文本和模型，Surface 重建后语义树仍完整。截图确认中文、emoji、RTL、主题颜色和几何变化；减少动态读取当前系统值，高对比度与减少透明度仍为 None，不从主题猜测。

window 及依赖、四套主题的 OHOS release 构建，生产 / 探针原生严格编译与格式、Scoop 格式及 Python Ruff 通过。 window API 文档生成与 reduceMotion 查询、准备脚本 8 项测试及实际 GUI staging 通过，收集 15 个 slib、Skia 和许可。旋转、density 与已呈现几何复用 U2 / U3 的验证；真实屏幕朗读、减少动态设置切换及其他设备仍列后续验收。临时 HAP 与安装应用已清理，日志和截图保留在仓库外。

## U6：UI 模板、Gallery 与安装消费

2026-11-30 完成本轮范围。`scoop hmos new --template ui` 创建真实 Scoop 组件页面、shadcn 主题、窗口异步连接与 ArkTS / XComponent 宿主；默认 `counter` 模板仍可独立使用。`src/app.scoop` 管理应用模型，`src/host.scoop` 管理连接与绘制资源，作者可直接修改。UI C++ 外壳选择 SDK `c++_shared`，通过 C ABI 调用 Scoop；进程内只初始化模块一次，不跨动态库传递 STL / Skia 对象。

[正式模板 HAP](https://github.com/scoop-lang/scoop/blob/main/tests/hmos-native-app/template/README.md)由交付命令创建，使用迁移后的预编译目标 sysroot 构建并验证通过：无启动辅助定时器的首屏 / 中文、实际按钮计数、前后台、Surface 重建、完整 Window 关闭后重连、窄视口、横竖屏、1.6 倍字号后的触摸、深色模式与阿拉伯语 RTL。计数最终为 7；HAP 恰好包含 Scoop 模块、NAPI 桥接和 SDK libc++ 三个动态库。再次构建复用未变化的 Scoop 共享库，源码和工具一直保留。

这一用例发现旧验证页的 ArkTS 定时刷新掩盖了 libuv 启动问题：`uv_poll_start` 的待提交注册未立即进入系统 loop。HMOS watch 现在持有 `uv_async`，在安装和移除时唤醒系统 libuv；poll 与 async 两个 handle 全部关闭后才报告移除完成。更新后，移除了首帧辅助延时的 [asyncio HAP](https://github.com/scoop-lang/scoop/blob/main/tests/hmos-native-app/asyncio/README.md)重新通过借用 fd、TCP / UDP / timer、线程唤醒、安装失败、非内联退休，以及显式关闭 / 根取消 / 回调失败三条清理路径。正式模板不再依赖 ArkTS 轮询。

[HMOS Gallery](../../src/scoop.ui.component/examples/shadcn/hmos/README.md)复用公共 Gallery Cone 和同一宿主。[交付工程验证](https://github.com/scoop-lang/scoop/blob/main/tests/hmos-native-app/gallery/README.md)通过真实系统语义查询与触摸：目录 / 详情导航、Button 计数、实际小艺拼音选词提交为“Scoop你”、主题切换保留正文、Material 明暗与 RTL、Liquid Glass 材质及背景滚动、前后台恢复后的页面和输入模型保持。检查背景变化时只比较实际 glass-backdrop 区域，排除系统时钟。当前测试覆盖这些组件组合；其他页面由公共 Gallery 提供，未将每个页面在鸿蒙逐项手测记为通过。

Gallery 也暴露了自绘编辑器的返回键差异：ArkUI 不会自动替 Scoop 的原生输入连接收起键盘。模板在 onBackPress 查询实际 Window 的键盘可见性，显示时请求系统隐藏并消费这次返回；不根据固定键盘高度猜测，也不重复注入字符。键盘隐藏后页面与正文仍在；其他返回沿 ArkUI 页面处理。实际窗口配置、已避免的安全区、Surface 重绑、减少动态和未知偏好继续按 U4 / U5 合同转发。

正式 base / GUI 组装入口验证 27 加 15 库、四种 runtime、Skia 及所需许可；目标资源复制到独立安装根并迁移目录后，模板与 Gallery 均成功消费。sources 组装保留 Gallery 作者源码与相对路径集成，排除工程本机 SDK 配置、Hvigor / OHPM 缓存和构建输出。源码打包测试 6 项、工具 Rust 测试 6 项（含真实 PM 的 UI / counter 多成员选择及作者文件保留）、Rust 格式 / Clippy、Python Ruff、生产原生严格编译与 Scoop 格式通过。这里只验证实际目标组件组装和消费，没有将其记为六宿主整包发行或 DevEco GUI 验收。

| 宿主 | 当前资源 / 工具支持 | 本轮新版 UI HAP 运行 |
| --- | --- | --- |
| macOS ARM64 | 生产公共 HMOS base / GUI / native 组件，使用独立工程工具 [scoop-hmos](https://github.com/scoop-lang/scoop-hmos) | 模板与 Gallery 构建、安装、交互通过 |
| macOS x86-64 | 登记相同目标组件 | 后续验收 |
| Linux x86-64 GNU | 登记相同目标组件；原计数器已在前期验证 | 后续验收 |
| Linux ARM64 GNU | 登记相同目标组件 | 后续验收 |
| Linux x86-64 musl | 登记相同目标组件 | 后续验收 |
| Windows x86-64 | 登记相同目标组件；原计数器已在前期验证 | 后续验收 |

U1–U6 的本轮本机 / API 26 ARM64 模拟器范围完成。真机签名与 GPU、完整屏幕朗读、实际浮动输入法、外接键盘布局、减少动态设置切换，以及其他宿主运行继续独立验收。HiLog、完整进程 / TTY / PTY 和 Vulkan 保持原先的后续范围。日志与截图保存在仓库外；临时诊断工程、安装应用和设备临时文件清理，复用的依赖与构建缓存保留。

## 真机首轮部署

2026-11-30，在 ALN-AL80、HarmonyOS 7.0.0.111(SP10C00E111R4P3) / API 26 上完成 Gallery 的开发签名、安装和实际出图。使用官方 DevEco CLI 1.3.0-stable，用户完成账号授权后由 `signature generate` 生成调试证书和 profile；`scoop-hmos run --profile release --device <设备>` 消费工程签名配置。签名工程及材料保存在仓库外，Gallery 留在手机上供手动操作。

首次启动暴露真机宿主差异：把 Scoop 的 epoll fd 加入 NAPI libuv 的 backend 时，`epoll_ctl` 与 `uv_poll_init` 都返回 `ELOOP`；独立 epoll 嵌套以及 `poll` 观察该 fd 均成功。HarmonyEventLoopHost 现为每个 watch 使用阻塞等待线程，经 `uv_async` 在 owner 交付就绪；每次回调结束前不重新观察，私有 eventfd 用于唤醒并退休等待线程。所有 HMOS 设备使用同一实现，不改变 asyncio 的 epoll / eventfd / timerfd 后端。

原生严格编译、Scoop 格式和 Python Ruff 通过。更新后的 asyncio HAP 在 API 26 模拟器通过就绪及空闲 watch 的非内联注销、借用 fd 保留、非法安装、TCP / UDP / timer、窗口 deadline、跨线程唤醒，以及显式关闭 / 根取消 / 回调失败清理。真机签名 Gallery 重装后持续运行，读取到 Liquid Glass 页面语义节点并确认控件列表实际渲染；后续日志未再出现本次启动异常。此轮只覆盖真机部署、基本图形呈现与手动操作入口，真机完整输入法、屏幕朗读、外接键盘及更广泛 GPU 场景仍待专门验收。

## 真机 Typography 长按与拖放

2026-11-30，在同一真机复现 Typography 选择文字后界面停止响应：进程仍存活，长按菜单请求触觉时，未声明振动权限的 Gallery 收到 `PERMISSION_DENIED (201)`。原实现将其抛成 WindowException，导致 UI 会话收尾、语义树撤销，外壳保留最后一帧。HMOS 触觉现将权限缺失与设备操作不可用统一返回 Unavailable，其他原生错误仍报告；UI 模板与 Gallery 同时声明 `ohos.permission.VIBRATE`。

先保留真机包的无权限配置，连续三轮长按、全选整段和实际拖动均完成，拖动预览已截图确认，随后页面宽度按钮仍正常响应。日志确认系统仍返回 201，但不再触发 UI 会话错误。移除仓库外临时桥接日志、加入权限并重新签名安装后，同样三轮操作和页面宽度切换再次通过，Gallery 保留在 Typography 页面。正式包的触觉请求仍收到 DEVICE_OPERATION_FAILED（14600101），按 Unavailable 降级，未将此轮记为物理振动通过。未引入正式 HiLog backend。

模拟器使用同一输入 HAP 定向验证连续三次文字移动，每次开始、落下和源正文删除各一次；移除 VIBRATE 并重新安装后，连续三次触觉请求返回 Unavailable，随后编辑和正常关闭通过。完整输入脚本本轮在剪贴板步骤未取得页面报告，未计为整套通过；真实拼音及按键步骤此前已在本轮运行完成。窗口与受影响 GUI 库 release 构建、原生严格编译、Scoop / Rust 格式、Clippy、Ruff、工具 6 项测试以及更新的窗口 API 文档查询通过。原始日志、截图和测试工程均保存在仓库外。
