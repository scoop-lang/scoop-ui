# Scoop 桌面窗口库规范

状态：基础架构与 macOS／Windows GUI 骨架已实现，Linux GNU Wayland／X11 后端按第 12 节接入并验证。实现基线日期：2026-10-30；第 11 节的 GUI 输入扩展于 2026-10-31 实现，Darwin 两目标验证通过，Win32 同步共享合同但本轮未执行 Windows 验证。本文件描述普通 Cone `scoop.window` 与 `scoop.window.asyncio` 的当前合同及后续平台设计方向；实际交付与验证范围见[窗口库实施记录](../windowing/PROGRESS.md)、[目标扩展实施记录](https://github.com/scoop-lang/scoop/blob/main/docs/target-refactor/PROGRESS.md)和 [GUI 实施记录](../surface/PROGRESS.md)。依据 [设计](../windowing/DESIGN.md)与 [winit 能力映射](../windowing/WINIT-MAPPING.md)。

2026-11-01 补充第 4.1～4.3 节的多窗口、模态和窗框能力边界；本次是文档更新，没有新增窗口 API 或运行验收结论。

2026-12-04 按[系统窗后毛玻璃设计](../windowing/SYSTEM-BACKDROP.md)先行修订第 4.5／10 节，规定窗口 capability、Windows DWM 属性动态查询及 blur 创建偏好回退。对应实现和平台验收按该批次记录。

后续公共键位、编辑命令、剪贴板与 IME 合同的演进见 [控件基础平台设计](../ui/component-foundations/PLATFORM.md)，当前仅完成设计；本文件中的现行合同在对应实施批次开始时先行修订。

## Web 画布窗口

同一 HTMLCanvasElement 同时只能由一个挂载者占用。基础窗口绑定不预先选取画布的上下文类型。WebGL 设备丢失时阻止默认销毁并暂停帧投递，经已有事件分发通知渲染器。恢复时按最新指标请求新帧，隐藏和零尺寸仍暂停。Web 专用的 `Window.observeWebGLContext(callback: (Boolean) -> Unit): Closeable` 在丢失时传入 true、恢复时传入 false，注册时不主动调用。关闭订阅或窗口后不投递迟到的通知。页面拥有画布元素和原始样式。

`wasm32-unknown-wasmgc` 通过混合程序的装载选项 `canvas` 关联本次实例的一张 HTMLCanvasElement。应用在该实例的浏览器事件线程运行，支持一个逻辑窗口。页面负责元素位置与 CSS 尺寸。窗口观察元素、可见性和设备像素比变化，发布逻辑尺寸、按 LogicalSize.toPhysical 规则向上取整的非负物理尺寸和实际 DPR。零尺寸或隐藏时暂停呈现。输入以画布内容区为原点，按 CSS 坐标和 DPR 提供逻辑及物理位置。指针捕获丢失或失焦时取消对应交互。键盘和修饰键进入现有快捷键匹配，浏览器保留的组合键可能不投递。Web 的 `Window.preventBrowserKeyDefault()` 在窗口同步派发可取消按键期间阻止这一次 DOM 默认动作，不影响后续输入。编辑控件处理的导航和删除等命令避免再经浏览器执行一次。窗口后端为 WindowBackend.Web，无法映射的键以 NativeKeyCode.Web 保存 DOM 键名。

挂载发出首批启动事件，随后返回宿主。代理投递、截止时间、重绘需求分别唤醒下一轮工作，复用同一事件队列、截止时间和窗口活动快照。重绘请求按窗口合并，在帧开始前消费本次需求。投递使用 §14.3 的托管回调，每次事件都恢复注册快照。关闭先禁止新事件，取消观察、计时和动画帧，在活动投递退出后通知窗口 Closing、Destroyed 和应用 Exiting，最终释放注册。重复关闭无害。原生多窗口、桌面菜单、模态对话框、系统拖放和原生句柄不在该后端的接口范围内。

### Web 指针与窗口活动

同一鼠标按钮在相邻按下间隔不超过 500 ms、位移不超过 4 个 CSS 像素时连续计数，释放沿用按下的计数。移动越界、换键、拖动、失焦或取消终止计数。触摸与笔保留各自的 ContactId。意外丢失捕获只终止对应序列一次。画布、编辑器、菜单和语义树共享焦点域，窗口失焦与页面隐藏均清理活动指针。

Web wheel 的行增量保留行单位。像素与页增量先按内容区逻辑尺寸换算，再乘 DPR，符号沿用 Window 约定。浏览器缩放、不可取消或只能延后处理的 wheel 留给页面。同步路由后仅在确有消费或显式拦截时使用 Web 专用的 `Window.preventBrowserWheelDefault()` 取消默认动作。

浏览器使用 CSS 实现 CursorIcon 和可见性。指针离开及关闭时恢复宿主光标。深浅主题、减少动态效果随媒体查询更新，变化通知沿用 ThemeChanged 事件与偏好订阅。未处理的窗口回调异常通过标准错误报告已有异常消息与栈状态。

## 1. 分层与目标

window 依赖 core／std／platform；window.asyncio 另依赖 asyncio。Darwin AArch64／amd64 的 AppKit 后端和三个 Windows x86_64 target 的 Win32 后端已实现；Windows 窗口 API 要求 Windows 10 1703 起的 Per-Monitor V2。Linux GNU x86_64 的 Wayland／X11 接入按第 12 节实施，进展与实际验证范围见 [Linux GUI 实施记录](../linux-gui/PROGRESS.md)。两个库及其原生薄层、测试、示例均以普通 Cone 组织，窗口逻辑不进入编译器或 runtime。

最初的 GUI 骨架包含应用／窗口与基础属性、基础输入／IME、DPI／显示器快照、渲染句柄和 I/O 集成。全屏窗口控制见第 4.4 节。独占全屏和视频模式切换属于后续扩展。

公共应用对象不暴露 fd、HWND、XID、dispatch queue 或 ring。现有 Job／CoroutineScope、Context、ForeignCallback、时间、路径与异常规则继续适用；窗口库不承担布局、排版、绘制设备、I/O 调度或另一套任务树。

原生菜单、popup 及跨 Cone 菜单借用的实施合同见[菜单规范](SCOOP-WINDOW-MENUS-SPEC.md)。托盘另由单向依赖 window 的 scoop.tray 提供，普通 window 和 UI 不引入托盘系统依赖。完整桌面扩展的实际进度见[实施记录](../desktop-ui/PROGRESS.md)。

## 2. 应用与线程

Application 构造接收 ApplicationOptions 并取得独立快照，run 接收 ApplicationHandler。handler 只有 `onEvent(application: ActiveApplication, event: ApplicationEvent)` 一个分发入口。每进程一个 Application、一次 run；入口要求进程主线程和当前 Job 外。构造只建立 managed 状态，接受 run 后才建立原生应用；启动失败消费已取得资源且不能重用该 Application。基础库不认识 I/O Context，集成入口另由 PlatformEventLoop.attach 拒绝活动 I/O EventLoop binding。ActiveApplication 负责 createWindow、monitors、primaryMonitor、setControlFlow、requestExit。可选 applicationId 在首窗前设置原生应用关联，ActiveApplication.applicationId 暴露原快照；具体平台含义与部署一致性见[桌面集成规范](SCOOP-DESKTOP-SPEC.md)。

同一 Application 的 handler、proxy 与集成回调共享一个稳定的 ActiveApplication 引用；它表达相同运行 owner，不在每次派发时重新创建包装对象。引用稳定不延长运行期，关闭后各操作仍遵守原有状态检查。

ApplicationProxy 提供跨线程 post 与 requestExit；post 为 `(ActiveApplication) -> Unit`，返回 Boolean，异步排队。false 表示拒绝且不保留闭包；true 不保证之后关闭时仍执行。关闭停止业务投递，清理通知继续处理。所有原生窗口操作只在 owner 线程；WindowId／DeviceId／MonitorId 和不可变快照可跨线程保存。

ControlFlow 为 Wait／Poll／WaitUntil(MonotonicInstant)，默认 Wait。截止时间取自 MonotonicTimeSource.now() 所在的系统单调时钟域。每轮消费有限快照，新增事件进入后续轮；锁内不执行用户代码，不递归调用 handler。OS 必须立即得到的普通查询使用已发布 native 状态，不等待可挂起的用户处理。accessibility 同步动作的有限 owner 入口是明确例外，遵守[无障碍接口规范](SCOOP-WINDOW-ACCESSIBILITY-SPEC.md)；不得据此重入业务、布局或事件循环。

有限业务批次也必须给原生输入、绘制和定时消息留出处理机会。Win32 的普通 PeekMessage 优先返回 posted 消息，持续的应用唤醒不能据此饿死鼠标／触摸、窗框操作、WM_PAINT 或 WM_TIMER；每轮分别处理有限原生类别与普通队列，再进入等待。原生输入与 TranslateMessage 生成的字符保留正常队列次序，不能因只取硬件输入而让后续按键越过尚未交付的字符。

run Context 在业务回调中恢复，外线程 post 不替换该 Context。用户异常终止业务派发并开始有序收尾；native bridge 捕获异常，不跨 C／ObjC 栈展开。最终清理通知继续执行，异常记录后继续关闭其他资源。

### 2.1 窗口所属的一次性定时回调

`Window.createDeadline(callback: () -> Unit)` 创建尚未排期的 WindowDeadline，提供 schedule(MonotonicInstant)、cancel()、close()、isScheduled 和 isClosed。创建、查询、排期与取消使用窗口 owner 线程。WaitUntil 和 schedule 在替换原排期前规范化时间，越界时保留原排期。schedule 替换之前的排期，已到期的时间也异步进入后续批次，不内联 callback。cancel 与 close 幂等，close 后不能再次 schedule。

每个排期至多调用一次。进入到期批次时先清除本次排期，再按到期时间、同时间按登记顺序交付；callback 可以重新排期自己、取消别的登记或关闭窗口。已经进入当前快照但尚未调用的旧回调，在 cancel、重新 schedule 或 close 后跳过，不重放错过的次数。隐藏、遮挡或零 drawable 不阻止业务回调；回调本身不自动请求重绘。

WindowDeadline 和 ControlFlow.WaitUntil 共用现有宿主原生定时器，只安排最近的实际期限，不建立周期轮询、另一个事件循环或计时线程。内部期限唤醒使用 NewEvents(Wake)，只有应用当前 WaitUntil 真正到期才产生 NewEvents(Deadline) 并恢复 Wait；内部回调不能取消或提前触发应用期限。普通事件到来时也可消费已经到期的登记。

回调沿同一业务派发入口恢复 run／附着 I/O Context，异常按普通 handler 失败开始完整关闭。窗口进入 Closing 时立即关闭其登记，取消未调用的快照；应用退出同样撤销全部排期。登记不取得 native window lease，不延迟窗口销毁。首批用于 UI 基础交互中的离屏动画完成和后续编辑定时工作，按该批次先验证 macOS aarch64，其余目标留到对应验收。

### 2.2 GUI 文本剪贴板

公共 `ActiveApplication.clipboard` 和 `Window.clipboard` 取得同一个应用 owner 上的轻量 `Clipboard` 入口。`readText(mediaType: String = "text/plain"): String?` 读取指定文本格式；没有该格式返回 None，已有空文本返回 Some("")。`writeText(text: String)` 以标准纯文本替换剪贴板当前内容；`writeTexts(representations: List<ClipboardText>)` 同时提供同一项内容的多个文本表示，ClipboardText 包含 mediaType 和 text。调用方可提供所见纯文本及 `text/markdown` 源片段，接收方按自己的格式优先级读取，不将普通文字猜测成 Markdown。

mediaType 是无参数的具体 `text/<subtype>` MIME 名称，按 ASCII 小写规范化；空 subtype、通配符、非 ASCII、空白或参数报 IllegalArgumentException。writeTexts 要求非空列表且规范化后没有重复格式，在接触原生剪贴板之前检查所有格式和正文。所有表示采用 Unicode 文本，保留非 BMP 字符与组合序列，不做 Unicode 规范化。text/plain 的 CRLF 和独立 CR 统一为 LF，由后端处理原生行尾；其他文本格式保留实际换行。写入在修改剪贴板之前以 IllegalArgumentException 拒绝内嵌 U+0000；读取到属于文本内容的 NUL 时抛出 WindowException(Unsupported)，不能截短。原生转换或写入失败抛出 WindowException(NativeFailure)，不能把失败当成成功的空文本。

取得入口及每次读写均要求应用 owner 线程和仍运行、未开始退出的 Application；线程错误为 IllegalStateException，应用已退出为 WindowException(InvalidState)。Clipboard 不取得 native window lease，也不需要 close；从窗口取得的入口不依赖窗口寿命，窗口关闭后，只要应用仍运行就可继续使用。它不解析 Markdown／HTML，不提供终端 OSC52、剪贴板历史或跨线程代理；需要跨线程请求时使用现有 ApplicationProxy。

公共声明、owner 检查、文本归一化和 NUL 合同位于共享源码；后端只转换及读写原生格式，不向上层暴露借用。读取结果独立复制，成功与异常路径均释放临时存储。macOS 通过 NSPasteboard 接入，纯文本使用标准字符串类型，其他 MIME 经 UniformTypeIdentifiers 映射为有效 UTI；Linux 使用 GdkClipboard 的 MIME 格式；Windows 纯文本使用 CF_UNICODETEXT，其他文本使用 MIME 名称注册的 UTF-8 文本格式。多个表示先在 native 临时对象中准备，再替换系统剪贴板；不存在进程私有的内容回退。剪切的上层编辑必须先成功写出，再修改文档；参数或写前转换失败不改变剪贴板，实际原生写入失败不承诺 OS 无法提供的回滚。

桌面 Clipboard.readPng() 在显式粘贴时读取系统图片，返回独立的 PNG 字节数组；没有图像表示时返回 None。macOS 也接受系统 TIFF，Windows 也接受系统位图，GTK 使用系统提供的 PNG 转换。调用与普通剪贴板读取遵守相同的应用生命周期和线程约束。iOS 接受 UIPasteboard 的 PNG 或图像；HarmonyOS 当前系统适配仅提供纯文本，读取 PNG 报告 Unsupported。

Windows 写入使用应用已有的隐藏宿主窗口取得 clipboard owner，不使用空 HWND 执行 EmptyClipboard／SetClipboardData；因此该入口无需依赖仍存活的业务窗口。

iOS 在显式读写时访问 `UIPasteboard.generalPasteboard`。写入把所有文本表示放入同一个系统条目，纯文本以 UTF-8 提供，其他表示通过 UniformTypeIdentifiers 映射其 MIME 类型。读取纯文本也接受 UIKit 能转换成字符串的系统表示。窗口建立、焦点变化与查询编辑命令可用性均不预读剪贴板。iOS 的 PRIMARY 选区报告不可用。

#### 2.2.1 PRIMARY 选区

`ActiveApplication.primarySelection` 与 `Window.primarySelection` 返回独立的 PrimarySelection 入口，不使用普通 Clipboard 作为回退。isAvailable 表示当前显示后端有原生 PRIMARY；defaultPasteEnabled 结合该能力与平台中键粘贴设置。readText() 区分无正文的 None 和已有空正文的 Some("")；claimText(text) 返回可关闭的 PrimarySelectionClaim，不可用返回 None，真实传输或写入错误仍报 WindowException。正文沿普通纯文本的 UTF-8、换行与 NUL 合同处理。

claim 的 isCurrent 只表示它仍是当前原生选区内容的本地拥有者，不承诺接收进程已经读取。再次发布、外部拥有者接替或应用退出后旧 claim 不再 current；关闭只撤下这一 claim 仍拥有的内容，不能清掉后来的拥有者。claim 不持有窗口 lease，调用方按实际文本宿主生命期关闭；应用收尾释放仍持有的原生内容。获取、读写、查询与关闭沿同一 owner 线程，应用退出后 claim 可幂等关闭，普通读写仍拒绝。

GTK 使用 gdk_display_get_primary_clipboard、GdkContentProvider 与真实内容所有权。GTK 4.18 在缺少 Wayland primary-selection 协议时返回普通 GdkClipboard 的进程内缓冲；该对象不算原生 PRIMARY，入口报告不可用。X11／Wayland 的实际跨程序传输分别验收，不自行实现另一套选区协议。macOS／Windows 不提供这一缓冲，明确返回不可用，不冒充普通剪贴板。

#### 2.2.2 系统文本服务

ActiveApplication.textServices 返回与活动应用同线程的 SystemTextServices。capabilities 分别报告 spelling、grammar、automaticReplacement、dictionary、services；能力表示存在公共调用入口，不承诺已安装某种语言、服务提供者或词典。checkText(text, TextCheckingOptions(spelling=true, grammar=true, replacements=false, language=None)) 返回 TextCheckFinding 数组，包含绝对 UTF-8 range、kind（Spelling／Grammar／Replacement）、description 和 suggestions。结果只描述传入的不可变正文，不持有或修改编辑模型；应用负责将结果绑定到原 revision，不能对已变正文直接应用旧范围。不支持的检查种类不产生伪造结果。

macOS 使用 NSSpellChecker 的独立检查接口，显式检查支持拼写、语法细节和替换建议；replacements 只启用系统当前允许的拼写更正、引号、破折号和文本替换。Windows 使用 ISpellChecker，对语言实际提供的拼写错误、建议及更正结果逐项转换；未安装语言返回空结果，缺少语法公共提供者不报告 grammar 能力。GTK 不附带跨应用文本检查器，本轮明确报告不可用，应用可沿现有 TextEditPolicy 和范围装饰接入自己的检查器。不建立隐藏 NSTextView、另一份可写文档或另一套撤销历史。

文本 Services 的发现与选择使用[原生菜单规范](SCOOP-WINDOW-MENUS-SPEC.md)的 MenuItemKind.TextServices：AppKit 在真实子菜单展示时填充适用服务，不能把展示前的空 itemArray 当作没有提供者，也不提供依赖该数组的名称枚举 API。返回文本经 MenuActivation.textServiceResult 交给调用方。performService(name, text) 仍可按已知服务名称使用独立临时 pasteboard 发送文本，成功后返回其正文，提供者拒绝返回 None；两种入口均不读写普通 Clipboard／PRIMARY、不隐式写回模型。系统选择的翻译等提供者取决于实际安装，不声明存在独立通用的翻译 API。应用关闭后 SystemTextServices 方法报 InvalidState。

Window.showTextDefinition(text, anchor) 使用调用方提供的当前可见内容坐标，在平台词典入口显示只读查询；无入口返回 false。调用方负责受保护文本及 Accepted 几何的资格。听写继续经同一原生文本输入连接产生 Commit／Preedit；不伪造一个未公开的启动听写命令。上述服务的真实提供者及系统 UI 在对应平台另行验收。

Window.requestHapticFeedback(pattern=Generic) 返回 HapticFeedbackRequest（Requested／Unavailable／Unsupported），pattern 为 Generic、Alignment 或 LevelChange。Requested 只表示已调用原生反馈入口，不承诺机器连接了支持设备或一定产生感觉；不提供虚假的设备检测。macOS 使用 NSHapticFeedbackManager.defaultPerformer，隐藏、关闭中或输入被阻塞的窗口不请求；Windows／GTK 无对应普通窗口的公共统一入口时返回 Unsupported。HMOS 使用系统 vibrator，宿主可声明 `ohos.permission.VIBRATE`；未获得权限或设备操作不可用时返回 Unavailable，不能让可选触觉中断文字选择等正常交互；参数等其他原生错误仍报告 WindowException。调用方决定何时请求并提供关闭选项，不用声音、振动窗口或持续定时器替代触觉。

### 2.3 窗口活动状态观察

`Window.activity` 返回自有 `WindowActivity(focused, visible, occluded)` 快照；活动状态的读取独立于窗口几何、最大化和主题解析，原生平台可以只查询这三个实际状态。重绘交付同样只需判断可见性、遮挡和实际非零视口。`observeActivity(callback)` 返回 Closeable 登记，创建时记录当前快照，不内联调用 callback。窗口 owner 线程在原生 Focused／Occluded／GeometryChanged 事件派发前、setVisible 实际操作后比较当前快照，仅值变化时同步通知。回调可以读取状态、取消自身登记或关闭窗口；取消后不再接收当前批次余下通知，后注册的观察者不加入正在派发的批次。回调异常遵守所在普通业务调用的失败处理。

观察不增加窗口 lease、线程、定时器或 redraw。close 幂等；窗口进入 Closing 时撤销全部登记并释放回调，不再读取已销毁窗口。此入口服务需要准确暂停剩余时间的 UI 通知，不能用焦点控件或绘制是否发生来推测窗口活动状态。

### 2.4 系统交互偏好

`ActiveApplication.interactionPreferences` 和 `Window.interactionPreferences` 返回应用 owner 已发布的不可变 `InteractionPreferences` 快照。字段为 `autoHideScrollbars: Boolean?`、`reduceMotion: Boolean?`、`highContrast: Boolean?`、`reduceTransparency: Boolean?`、`textScaleFactor: Double?`、`caretBlinkInterval: Duration?`、`caretWidthPixels: Int?`、`caretAspectRatio: Double?`、`doubleClickInterval: Duration?`。None 表示该平台没有可用的公开值，Some(false) 表示系统明确关闭对应偏好；正文字体缩放与物理显示器 DPI 分别表达，不从主题名或字体大小猜测系统值。

caretBlinkInterval 是一次显示／隐藏切换的间隔，零表示常显；原生整周期在边界除以二。caretWidthPixels 是系统实际给出的物理像素宽度，caretAspectRatio 是系统给出的光标宽高比，两者不以假定字号互相转换。非零时间、缩放、宽度与宽高比必须为有效正值；未知值交给 UI 的明确默认配置，不在 Window 层伪造 OS 值。

`observeInteractionPreferences(callback: (InteractionPreferences) -> Unit): Closeable` 在 ActiveApplication 与 Window 上登记应用级观察者。取得快照和登记要求 owner 线程、应用仍运行且未开始退出；从 Window 取得入口不延长该窗口生命周期。登记不内联通知，当前值直接从属性读取。原生变化经普通事件队列进入 owner；发布完整快照后，只在值确实变化时通知当时的观察者，再发送 `ApplicationEvent.InteractionPreferencesChanged(snapshot)`。回调可读取新值、注销自己或其他观察者、登记新观察者及请求退出；新登记不进入当前批次，被关闭的登记立即停止通知。回调沿正常业务派发与异常处理，不递归进入 handler。退出清空观察者，close 在 owner 上幂等，已保留的值快照仍可普通读取。

AppKit 读取 NSScroller.preferredScrollerStyle、NSWorkspace 的减少动画／提高对比度／减少透明度、NSEvent.doubleClickInterval，订阅公开偏好通知及应用重新激活。没有公开独立数值的 caret／文字缩放保持 None。Windows 读取 UISettings 的自动隐藏、文字缩放与高级效果，及 SystemParametersInfo／GetCaretBlinkTime／GetDoubleClickTime 的实际设置；WinRT 接口缺失时只将对应值标为未知，已可用的 Win32 设置继续提供。GTK 读取 overlay scrolling、动画、cursor blink／周期／宽高比和双击时间，并读取 AdwStyleManager 的高对比度；GTK 4.18 没有明确公开值的减少透明度和独立文字缩放保持 None。所有后端通过系统通知更新，没有逐帧查询或设置轮询。

## 3. 事件模型

ApplicationEvent 类别为：NewEvents(StartCause)、Resumed、Suspended、MemoryWarning、Window(WindowId, WindowEvent)、MonitorsChanged、InteractionPreferencesChanged(InteractionPreferences)、AboutToWait、ExitRequested(ExitReason)、Exiting。启动在创建业务窗口之前发送一次 Resumed；失焦不等于 Suspended，AppKit 不捏造没有收到的 suspended／memory warning。proxy 使用类型化闭包，不另设无类型 user-event payload。全局 Device 事件属于后续设备输入扩展。

WindowEvent 类别为：CloseRequested、Closing、Destroyed、GeometryChanged(WindowMetrics)、FrameChanged、Moved(DesktopPosition)、Focused(Boolean)、Occluded(Boolean)、ThemeChanged(Theme?)、Keyboard(KeyEvent)、ModifiersChanged(Modifiers)、Pointer(PointerEvent)、Contact(ContactEvent)、Gesture(GestureEvent)、TextInput(TextInputEvent)。RedrawRequested 为独立窗口事件。payload 为自有值，不携带 OS 回调栈的借出指针。平台专有激活结果随对应能力后续增加；数据拖放使用独立会话合同。

NewEvents 原因区分 Init、Poll、Wake 与 Deadline；平台没有信息时不伪造输入硬件时间。允许合并 redraw、连续 geometry 和 pointer move，但不得跨过按键／按钮、IME 编辑、焦点、close 等顺序边界；Commit、drop、button、touch 的开始／结束及 lifecycle 不得丢弃。

## 4. 窗口与显示器

WindowAttributes、Window 的能力与方法分组见映射表，当前阶段只提供其中标为本期的已实施接口。请求返回 Applied／Requested／Unsupported；Requested 不保证系统采纳，实际状态由通知／快照决定。查询无法知道时返回 None；不把 desired state 写成 observed state。创建所需属性不支持时明确失败，不悄悄改变含义；第 4.5 节的 blur 明确为可选外观偏好，功能缺失时使用普通窗口背景。

WindowException 保留 WindowErrorKind、operation、backend 和可选 native code；类别包含 Unsupported、Unavailable、PermissionDenied、InvalidState、ResourceBusy、Disconnected、NativeFailure。参数错误使用现有参数异常；backend 随实际后端提供，按实际显示系统为 AppKit／Win32／X11／Wayland，不假定原生 code 都是 errno；Win32 保留 DWORD／HRESULT 的 32-bit 数值。能力提示不替代实际操作错误。

WindowId、DeviceId、MonitorId 为不同值类型，只在一次 Application 生命周期内比较，不暴露原生身份，不复用活过的编号。本阶段 Monitor 为不可变快照，保存 id、可选 name／desktopBounds／workArea／refreshRateMilliHertz、physicalSize 与 scaleFactor；不持有原生指针。workArea 只保存平台实际给出的工作区，不以完整屏幕范围填补缺失值。ActiveApplication.monitors／primaryMonitor 与 Window.currentMonitor 在 owner 上获取快照，后者及 primaryMonitor 可为 None。AppKit 用 NSScreen 的桌面矩形和 backing 转换，CoreGraphics 未给出正刷新率时返回 None，不把最大可用刷新率当作实际刷新率。显示器变更通知刷新当前身份集合，已观察到离开的身份退休；再次出现分配新编号。后续加入视频模式及控制请求时再定义对应活动句柄的失效行为。

LogicalPosition／LogicalSize／LogicalRect 采用有限 Double，内容坐标左上原点、向右／向下递增。PhysicalSize 为非负 Int 像素尺寸；PhysicalPosition 允许小数。DesktopPosition／DesktopRect 仅用于同一显示系统的全局桌面坐标，不允许通过单个窗口 DPI 在混合 DPI 桌面上换算。

WindowMetrics 包含 logicalSize、physicalSize、scaleFactor，scaleFactor 必须有限且为正；首个原生配置前 metrics 为 None，GeometryChanged 原子发布完整快照。请求与实际配置分离；渲染所需像素向上取整，零 drawable 大小不得申请或提交帧。

窗口级别为 Normal／AlwaysOnTop／AlwaysOnBottom。平台专有选项放在 platform 子包。

尺寸约束分别保存可选 min／max，非负且 min 不大于 max；创建尺寸必须满足约束。运行中收紧约束时请求调整当前内容大小，实际结果由 GeometryChanged 确认。resize increments 为可选的有限正尺寸，None 恢复平台默认。属性在创建返回前复制并应用，再按 visible／activation 请求显示窗口；不会先显示一个忽略所需属性的窗口。

请求窗口激活或焦点返回 Requested，只表示请求已提交；AppKit 的协作式应用激活不保证立即或最终取得焦点。实际焦点以 Focused 事件和 isFocused 为准。

AppKit 使用原生内容尺寸／桌面坐标、titlebar 按钮、window level、miniaturize／zoom、appearance 与 NSVisualEffectView。改变装饰、resizable 或 full-size-content 的 style mask 后恢复输入 view 为 first responder，保证键盘路由连续。模糊背景放在 renderer 宿主 view 后面，关闭模糊时恢复独立的 transparent 设置。content protection 使用系统分享提示，返回 Requested，不保证屏幕捕获系统遵守该提示。macOS 的 activation policy 和 titlebar／full-size-content 选项位于 platform.macos；应用标识只查询实际 main bundle，命令行进程没有 bundle identifier 时返回 None。

### 4.1 多窗口

多窗口在 AppKit、Win32、X11 和 Wayland 后端均已实现。一个 Application 可以多次调用 ActiveApplication.createWindow，创建共享同一 owner 线程和原生事件循环的多个独立窗口；每个窗口有自己的 WindowId、状态、输入、重绘需求和 native lease。ApplicationEvent.Window(id, event) 指明事件归属，不为每个窗口另建 Application 或主循环。

createWindow 默认创建非模态的独立顶层窗口，也可通过 WindowRelation.Owned 建立固定的原生归属关系，通过 WindowRole.Tool 请求工具面板。关系、相对叠放、可见性意图与后代先销毁的合同见[归属与模态规范](SCOOP-WINDOW-MODAL-SPEC.md)。最后一个窗口实际 Destroyed 后，LastWindowPolicy.Exit 才触发应用退出；默认 KeepRunning，详见第 7 节。

现有 [Darwin 测试](../../src/scoop.window/tests/application.scoop)与 [Win32 测试](../../src/scoop.window/test-windows/application.scoop)包含双窗口、不同 WindowId、分别请求销毁和重复销毁的用例。它们不构成模态窗口或父子窗口关系的实现证明。

### 4.2 装饰与窗口外观

当前创建属性与运行中操作包括：

| 能力 | WindowAttributes | Window 操作 |
| --- | --- | --- |
| 原生／自绘窗框与内容延伸 | frame | setFrame |
| 交互式调整大小 | resizable | setResizable |
| 关闭／最小化／最大化按钮可用性 | buttons | setEnabledButtons |
| 普通／置顶／置底层级 | level | setWindowLevel |
| 透明背景 | transparent | setTransparent |
| 系统窗后毛玻璃 | blur | setBlur |
| 系统阴影 | shadow | setShadow |
| 显示／隐藏 | visible | setVisible |

WindowFrame 与 resizable 是独立属性。Client 默认去除宿主装饰，可通过 clientOutline 选择保留平台轮廓。窗框模式、实际几何、区域、外观和系统操作以[窗框规范](SCOOP-WINDOW-FRAME-SPEC.md)为准。

macOS 的 TitlebarOptions 提供 transparent、titleHidden，通过 WindowAttributesBuilder.macOSTitlebar 配置创建值，或通过 Window.setMacOSTitlebar 更新现有窗口；内容延伸统一使用 WindowFrame.System(WindowContentMode.Extended)。无装饰窗口仍可成为 key／main window，沿用第 5 节的输入规则。透明背景属性不替代 renderer 的实际 alpha 呈现能力。

窗口层级与模态是不同属性：AlwaysOnTop／AlwaysOnBottom 只改变叠放策略，不禁止其他窗口输入，也不建立窗口归属。

### 4.3 模态与系统窗框操作

showModal 从隐藏的既有窗口创建 ModalSession，区分 Owner／Application 输入范围与 Automatic／SeparateWindow／Sheet 展示。实际能力、原生输入限制、唯一完成、焦点请求及关闭依赖见[归属与模态规范](SCOOP-WINDOW-MODAL-SPEC.md)。第 8～10 节的原生循环接入继续承担嵌套展示期间的 I/O 与控制推进，不能递归执行 managed pump。

原生文件／目录面板由 ActiveApplication.openFile／openFiles／saveFile／selectDirectory 提供，目标明确区分 Owner 与 Application，返回 FileDialogSession<T> 和 Path 结果。选项、无损路径、原生取消与关闭依赖见[文件对话框规范](SCOOP-WINDOW-DIALOGS-SPEC.md)。

自绘窗框的 beginMove／beginResize／showWindowMenu 使用当前真实输入上下文；原生命中、区域失效与能力差异见[窗框规范第 3～4 节](SCOOP-WINDOW-FRAME-SPEC.md#3-自有区域)。

窗口归属、模态输入限制、焦点与系统拖移／缩放由 scoop.window 提供；UI 负责内容、控件及结果交付。不得在组件中通过临时屏蔽几个输入回调或设置置顶来代替窗口模态。实施时分别验证窗口模态／应用模态、其他窗口的交互、关闭及焦点恢复、自绘窗框拖移／缩放，以及真实原生循环中的 asyncio 推进。

### 4.4 全屏

`Window.requestFullscreen(value: Boolean): RequestStatus` 在窗口 owner 上请求进入（true）或退出（false）全屏。全屏使用窗口所在的显示器及其当前视频模式。请求进入或退出不会重建窗口、替换内容宿主或改变 `WindowId`。独立普通窗口可以请求全屏，归属窗口和工具窗口返回 Unsupported。切换要求窗口已显示、未最小化且未被模态输入限制；违反窗口状态要求时抛出 WindowException。对已处于目标状态的窗口重复请求可以安全执行。

`Window.isFullscreen: Boolean` 在 owner 上读取实际状态。返回 Requested 后，以此属性确认结果。AppKit 过渡期间保留上一次完成的状态，重复请求正在过渡的目标不会再次触发切换，逆向请求报告 ResourceBusy。退出全屏后恢复普通窗口布局。应用可在 `WindowEvent.FrameChanged` 后重新读取状态与窗框度量，几何变化继续由 `WindowEvent.GeometryChanged` 报告。窗口关闭按第 7 节收尾。

AppKit 使用系统全屏空间及窗口委托，也观察用户通过系统按钮发起的切换。GTK 在 Wayland／X11 上提交全屏请求，以 GDK 的实际 toplevel 状态为准。全屏期间收起宿主标题栏和菜单栏，并去除客户区边框。Win32 使用覆盖显示器边界的无边框窗口，保存并恢复窗口位置、尺寸和最大化状态。全屏期间隐藏原生菜单栏，退出时恢复仍绑定的菜单。Win32 全屏期间的普通定位、内容尺寸和最大化请求返回 Unsupported。选择其他显示器、独占全屏和改变视频模式另行定义。

### 4.5 系统窗后毛玻璃

`Window.backdropCapabilities(): WindowBackdropCapabilities` 在 owner 线程查询当前原生窗口，返回不可变快照 `WindowBackdropCapabilities(blur: Boolean)`。它只描述当前后端／窗口是否提供系统背景请求入口，不表示屏幕上正在显示透明模糊。查询不创建其他窗口、不临时启用效果，也不加入应用级 DesktopCapabilities；关闭后查询和跨线程直接查询沿普通窗口状态规则拒绝。

`Window.setBlur(value: Boolean): RequestStatus` 启停整个内容背景的系统毛玻璃。原生配置成功返回 Applied；功能缺失时，启用返回 Unsupported 并保留原配置，关闭没有效果的窗口返回 Applied。调用方无需先查询 capability；setter 以实际原生结果为准。真实原生失败仍抛 WindowException，并保留原生错误码，不把所有失败吞成 Unsupported。

创建属性 `blur` 默认 false，true 为在首次显示前尝试启用系统效果的可选偏好。Unsupported 不提升为创建异常，窗口继续按其余属性创建；默认 transparent=false 时使用普通不透明背景。实际资源或原生错误仍清理并报告。未成功启用的偏好不登记为后台重试任务。需要运行中修改时，应用显式调用 setter。

blur 与 transparent 的用户请求独立。成功安装 blur 时由窗口宿主协调效果所需透明配置；关闭后恢复 transparent、frame 和全屏状态所决定的宿主背景。功能缺失不留下额外透明或窗框变更。普通背景必须承接 renderer 的透明区域；显式 transparent=true 继续使用独立透明合同。

AppKit 复用 NSVisualEffectView 的 UnderWindowBackground 材质、BehindWindow 合成与 FollowsWindowActiveState。Win32 按第 10 节接入 DWM Desktop Acrylic。Linux Wayland／X11、UIKit 与 HarmonyOS 本批次报告 blur=false，启用 Unsupported，关闭 Applied，创建偏好回退；不增加这些平台的原生效果实现。

系统负责窗后取样、模糊、材质、焦点及系统偏好的呈现策略，不向 Scoop 提供背景像素或纹理。不增加 UI／graphics 的窗后采样、时钟或持续帧请求。capability 与原生配置值不能替代最终视觉状态；系统采用实色背景时不伪造另一种采样效果。窗口关闭与 native lease／renderer 顺序仍遵守第 6～7 节。

## 5. 输入与文本

文本连接的输入用途、软键盘请求与实际遮挡通知见[输入用途规范](SCOOP-WINDOW-TEXT-INPUT-PURPOSE-SPEC.md)。这些能力不改变系统激活策略或输入事务。

KeyEvent 分离 PhysicalKey、LogicalKey、KeyLocation、state、repeat、modifiers 和 synthetic，并保存有序 `textCommands: Array<TextEditCommand>`（手工构造时缺省为空）；LogicalKey 支持 Named／Character(String)／Dead／Unidentified，未知 native 键码保留实际编码来源，Darwin keyCode、Windows 扩展 scan code 或 Windows virtual key。修饰键含 Shift、Control、Alt、Super、锁定状态和可取得的左右侧信息。`Modifiers.altGraph: Boolean?` 保存已确定的文本修饰语义，None 表示未知，macOS 为 Some(false)；Linux 从当前 XKB 的 LevelThree／Mode_switch 文本修饰状态产生 Some(true) 或 Some(false)，缺少 keymap 时为 None。Super 始终是实际 Command／Win 键，不能用 Windows Control 冒充 Super。Function 表示实际 Fn 状态，不把 AppKit 为方向键等附加的功能键类别标志作为额外修饰键。

TextEditCommand 表达 Move(TextMovement, extendSelection)、Delete(TextDeletion)、Copy／Cut／Paste／SelectAll、Undo／Redo、InsertNewline／InsertTab／InsertBacktab 和 Cancel。TextMovement 区分逻辑 Backward／Forward、视觉 Left／Right、Up／Down、逻辑／视觉词移动、视觉行的逻辑／视觉两端、逻辑段落和文档两端及 PageUp／PageDown；TextDeletion 表达前后 grapheme、词、当前视觉行或逻辑段落的两端。Window 只保存原生语义，不执行排版、选择或文档修改。

AppKit 的 doCommandBySelector 在当前 keyDown 解释中产生上述命令；多个 selector 按原顺序放在同一 Keyboard 事件内。命令只出现在真实按下／重复事件，keyup、synthetic release 与修饰状态事件没有命令。Window 在原生命令为空且该键未被输入法消费时，补充宿主的标准编辑映射；macOS 包括 Command 的复制／剪切／粘贴／选择／撤销／重做和行／文档导航、Control 编辑键、Option 词／段落导航以及普通编辑键。未知 selector 不伪造命令，但仍可使用该键已确定的标准映射。Linux 在 window 层产生 Ctrl 的复制／剪切／粘贴／选择／撤销／重做、词和文档导航以及普通编辑命令；Home／End 对应行边界，Ctrl+Home／End 对应文档边界。AltGraph 文本输入不产生 Ctrl 编辑命令或快捷键。空列表表示没有编辑含义，上层不得再添加平台键位表；Windows 标准映射由该平台后续批次实现。所有命令沿同一 capture／target／bubble／default 路由，preventDefault 同时阻止对应默认编辑，字符插入仍只由 TextInputEvent 交付。

Window 公共 `LogicalKey.matchesShortcut(other)` 比较已收到的逻辑键，不监听或注册系统 hotkey。Character 使用平台的 Unicode 无 locale 大小写比较，保留重音区别并识别规范等价；Linux 通过 `scoop.text.backend` 的 Unicode 18 完整 casefold 后 NFC 比较。Named 和 Unidentified 按值比较，Dead 不作为快捷键字符。此查询只消费值，不要求活动窗口或抢占焦点，也不从文本编辑结果反推按键。

`ShortcutKey` 为 Logical(LogicalKey)／Physical(PhysicalKey)。不可变 `ShortcutModifiers` 保存 primary、shift、control、alt、superKey、function 六个布尔值，默认均为 false。`ShortcutChord(key, modifiers = ShortcutModifiers())` 保存完整描述，构造时拒绝 Dead 和空 Character；`shortcutChord(key) { ... }` 用 ShortcutModifiersBuilder 同步构造同一描述，配置块不执行动作。Primary 在 macOS 展开为 Super，在 Linux 和 Windows 合同中展开为 Control；解析后按集合合并，不能要求同一个修饰键按两次。完整匹配忽略锁定及左右侧信息，未指定的其他修饰键不得出现；明确的 AltGraph 文本修饰不匹配普通快捷键。

`ShortcutChord.matches(event)` 比较键和解析后的完整修饰集合，不判断 keydown、repeat、synthetic 或路由；`equivalentTo(other)` 比较同一种 logical／physical 语义下的解析后组合。两个操作复用同一平台解析，surface 负责绑定、冲突、输入资格和动作。

`Window.shortcutLabel(chord): ShortcutLabel` 在 owner 线程和活动窗口上查询当前键盘布局，返回只读 `parts: Array<String>` 与 `separator: String` 值快照；不保留 native 借用。macOS 修饰键按 Control、Option、Shift、Command、Fn 排列，使用 ⌃／⌥／⇧／⌘／fn，separator 为空串，重复的 Primary／Super 只出现一次。Logical 字符保持绑定字符；Physical 字符按当前键盘布局查询，无字符映射时使用明确物理键名称；已知非字符键使用本平台标签，未知键使用 Unknown。查询不改变输入源、焦点或当前组合。Linux 修饰键按 Ctrl、Alt、Shift、Super、Fn 排列，separator 为 "+"；Physical 字符通过当前 XKB keymap 的无修饰布局查询，非字符键使用 Linux 标签。macOS 和 Linux 均实现标签查询，Windows 后端按同一入口补齐。

AppKit 使用实际 NSEvent keyCode 和当前布局产生的字符；Command／Control 快捷键不产生普通文本提交。无装饰窗口仍可成为 key／main window，接收键盘不依赖原生标题栏。已交付的按下状态在失焦时补发 synthetic release，清空按住的修饰键并保留已知锁定状态；没有硬件来源的设备 id 为 None。CapsLock 通知表达锁定状态，不伪造物理按键释放。指针同时携带同次 native 事件的逻辑／物理位置与 scale，两种位置均以内容区左上为原点，物理位置由该次窗口 backing scale 换算；不能直接混入 backing surface 的底部原点。精确滚轮的 AppKit points 转换为物理 PixelDelta，普通滚轮保持 LineDelta，普通 phase 和 momentumPhase 分别保留。光标基础图标使用 NSCursor，可见性只在本窗口内容区域生效，退出该区域、失焦或销毁时平衡系统 hide／unhide。

文字统一由 `TextInputEvent.Edit(TextInputBatch)` 中的 Commit 操作交付；普通键、compose、IME 不得重复插入。TextInputEvent 只有 Enabled(connection?)／Disabled(connection?)／Edit。TextInputConnection 由 WindowId 与该窗口递增的输入连接 generation 组成；macOS／Windows 开启时均交付 Some(connection)，重复开关不重建连接，Disabled 保留结束的连接身份。一次 AppKit 输入解释或一个 Windows TSF 原子编辑事务形成一个编辑批次，以一个事件调用 handler。范围为 UTF-8 字节区间且位于字符边界，平台 UTF-16 索引在 native 边界转换；非法 native 范围触发状态重同步，不越界访问。

owner 线程上的 setImeAllowed 与 setImeCursorArea 保留无需文档快照的基础接入。公共 `publishTextInputState(connection, state, after: TextInputOrigin? = None): Boolean`，把 TextInputState 的文本、selection、marked range 和 revision 独立复制给当前原生连接；caretRect 不在此调用中发布。连接已结束或被替换时返回 false，窗口关闭及线程规则与其他窗口操作一致，跨窗口连接或非法范围属于参数错误。相同连接的 revision 不倒退，相同 revision 不改变文档内容、选择或组合；重新开启连接可发布新的文档基线。公共检查和声明位于共享源码，后端负责复制与原生查询；macOS 通过 NSTextInputClient、Windows 通过 TSF 文档存储、Linux 通过 GtkIMContext 接入同一合同。没有发布快照时，原生 surrounding 查询返回 unavailable。

原生 Edit 的可选 origin 为 TextInputOrigin(connection, sequence)，sequence 只表达同一输入连接中已经排队的批次顺序。应用处理完一批后，把它的 origin 随已生效 state 传入 after；已经处理的序号不倒退、不越过该连接实际排队的末项。非原生纯值批次及不参与文档事务的普通 Win32 字符批次为 None。native 只保存最新已发布文档、当前原生事务的临时投影以及已经排队和已经处理的两个序号，不保留文档历史或建立另一套编辑状态。普通 CurrentSelection 批次可连续排队；在较早批次尚未处理完时，无法确定的 surrounding 查询返回 unavailable，不能把预测的未来 revision 当作已应用版本。

NSTextInputClient／ITextStoreACP 的同步查询读取原生不可变文档副本；同一次原生解释或 TSF 编辑事务内允许对其临时副本依次投影本批操作。macOS attributedSubstring 返回已知、完整 UTF-16 标量范围的纯文本 attributed string 及 actualRange；Windows GetText 按 UTF-16 单元读取已知 ACP 范围，允许 surrogate 跨缓冲区分段返回，文本、run 长度与下一读取位置必须描述同一已返回区间。selection／marked 的文档范围保留实际 native 组合信息；修改文档或转换为 UTF-8 的范围仍须位于完整字符边界。未知范围、尚未同步的 surrounding、编辑范围切断 surrogate 或缺少布局时返回平台 unavailable 结果，不回调 managed handler、不布局、不挂起。

IME 接入默认关闭；setImeAllowed 成功改变开关时产生 Enabled／Disabled，重复设置相同值不重复通知，Enabled 先于该次开启产生的编辑。关闭接入先撤销组合；失焦也撤销组合，但保留接入开关。setImeCursorArea 接受有限、非负尺寸的内容区逻辑矩形，包含矩形端点溢出检查；公共 clearImeCursorArea 撤销它。候选窗使用原生客户区到屏幕坐标转换后的位置。公共文档接入使用 `publishTextInputCaret(connection, revision, area: LogicalRect?): Boolean`：只有当前连接、所有较早原生编辑已处理且 revision 与已发布文档一致时才接收，None 明确撤销几何。文档改变、待处理原生编辑和连接结束立即使旧几何不可用。macOS firstRect 与 Windows GetTextExt 只报告确知的活动 cursor 位置；macOS characterIndex 与 Windows GetACPFromPoint 只在该有效 caret 矩形内报告其索引，其他范围／位置返回 unavailable，不编造整个文档的布局。

接入开启后，普通 keyDown 先调用 AppKit 的 interpretKeyEvents，再决定是否交付 Keyboard。组合处理、确认及取消已消费的键不再交给应用执行普通编辑；doCommandBySelector 可要求交付应用命令，但同次解释已经改变／提交／取消组合时不再次交付确认或取消键，即使命令早于该次组合编辑产生也如此。Command／Control 快捷键继续直接交付 Keyboard，缺省编辑映射使用实际修饰信息，不能产生第二次文本插入；keyup 只释放此前已交付的按下状态。

TextInputState 是应用可选用的纯值编辑辅助，包含 surroundingText、selection、markedRange?、caretRect、revision；只有调用上述发布入口才成为 OS 可查询的文档副本。selection 保存 anchor／cursor，不能排序后丢失选择活动端；markedRange 为 Utf8Range。只修改候选窗位置不推进应用文本 revision。`String.utf8Slice(Utf8Range)` 复用同一范围检查返回文本片段，供选区读取和编辑差量使用。组合与真实编辑状态由上层编辑器持有，窗口库不负责排版或 grapheme 导航。

TextInputBatch 保存可选 baseRevision、origin 与有序的 TextInputOperation 数组；纯值 apply 只解释编辑和 baseRevision，连接归属与原生批次完成由宿主处理。Utf8Range 是非负、半开的 Long 字节区间，start 不大于 end；Utf8Selection 的两端均非负。操作如下：

| 变体 | 载荷与语义 |
| --- | --- |
| ClearPreedit | 清除当前组合状态 |
| Preedit | text、可选 selection（相对 preedit，保留活动端）、replacement；空 text 清除组合 |
| Commit | text、replacement；replacement 为 CurrentSelection 或 Range(Utf8Range)，范围引用该批前序操作产生的临时文本 |
| DeleteSurrounding | beforeBytes、afterBytes；相对当前 selection 两侧，须校验长度与字符边界 |
| SetSelection | 文档坐标的 Utf8Selection，保留活动端方向；只改变选区，不替换正文。存在 marked range 时两端须留在该范围内；先 ClearPreedit 可接受组合后再选择其他正文 |

纯值批次开始时核对 baseRevision，按顺序在临时文本上解释范围，整批通过后发布一次新快照。任何范围或 revision 失效均拒绝整批，不能部分应用。AppKit 的 CurrentSelection Preedit／Commit 保持 baseRevision=None；只有引用实际已发布文档的显式范围使本批携带该文档的 baseRevision。取消组合产生空 Preedit，删除应用正在显示的组合内容；上层编辑器可据其组合事务恢复替换前基线。unmarkText 表示接受已经显示的组合，产生 ClearPreedit 而保留正文；它与 cancelComposition 不同，不能把接受组合变成删除或第二次插入。原生 insertText 接受实际纯文本及显式替换，包括空字符串和换行，普通未解释按键的 fallback 仍过滤控制键。原生 UTF-16 选区必须合法且不切断 surrogate pair，非法批次拒绝并撤销组合。

AppKit 的 NSNotFound replacement 表示替换当前 marked segment 或应用选区。没有文档快照时，显式 replacement 只能引用已知 native marked segment，归一为整段 CurrentSelection 替换，选区先平移再转 UTF-8。有文档快照时，显式 replacement 使用文档坐标，按本批前序操作的临时文本转成 UTF-8；若较早排队编辑尚未处理或范围未知，则拒绝整批，不能退回 marked 局部索引或重新解释旧范围。过期的 managed baseRevision 同样拒绝整批，由宿主关闭到 Disabled 后用当前 state 重开连接。无效 native 批次丢弃全部待交付操作；仅在批次开始前已有 native preedit 时产生一次空 Preedit 撤销它，不能因拒绝一个新组合而误删应用原选区。

`TextInputState.apply(batch)` 提供上述字节编辑规则的纯值实现，供输入归一和应用同步快照使用，不承担文档布局。CurrentSelection 在存在 marked range 时替换组合文本，否则替换 selection；ClearPreedit 只清除 marked 标记。Preedit 插入后设置 marked range，并把相对 selection 平移到新文本；Commit 清除组合，光标落在插入末尾。DeleteSurrounding 删除 selection 之前／之后指定字节，保留选区正文与活动端方向，清除组合标记。SetSelection 使用该批前序操作之后的文档坐标，保留正文和 marked range；原生文档选择携带 baseRevision，不以插入空字符串模拟选择。成功批次统一使 revision 加一，空批次保持原值；过期 revision 报 IllegalStateException，非法范围、尺寸或 revision 溢出报 IllegalArgumentException，原快照保持不变。

Pointer 区分位置、按钮、进入／离开、滚轮；滚轮区分行／像素并保留相位。DeviceId 不可得时为 None。失焦清理组合与按下状态，必要的补发 release 标记 synthetic。后续 raw motion 使用设备单位，Touch 保留 contact id、phase 和可选压力；原始接触不被已识别手势替代。

WindowEvent.Gesture(GestureEvent) 默认交付系统识别的手势。GestureEvent.Magnify(PointerState, GesturePhase, Double) 的值为相对缩放增量，当前事件的缩放倍率是 1 + delta；Rotate 的同形载荷使用顺时针为正的弧度增量。两者的 GesturePhase 为 None／Began／Changed／Ended／Cancelled；None 表示系统未提供序列相位，该事件独立消费。GestureEvent.Swipe(PointerState, Double, Double) 是离散方向动作，x 向右、y 向下；方向值不冒充像素位移、速度或接触轨迹。PointerState 保存位置、DPI、修饰键、时间、可得设备身份和可选的触屏变换快照，不修改鼠标按钮状态或伪造触点。

AppKit 的 magnifyWithEvent／rotateWithEvent／swipeWithEvent 在 Window input 内转换；旋转角度和 swipe 的坐标方向只在平台边界转换一次。连续缩放／旋转分别维护实际活动状态；失焦、模态、菜单跟踪或系统窗口操作取消仍活动的序列，重复取消不再发事件，结束／取消后的迟到更新不重启序列。无原生独立手势流的平台继续报告实际取得的滚轮／接触事实，不从普通滚轮合成缩放或 swipe。触点归属与控件间的手势竞争由 Surface／UI 的输入消费层负责。

[scoop.input](../../src/scoop.input/README.md) 提供输入类型、各平台键码映射、变换拟合、点按、速度及相对位移。scoop.window 公开重导出这些类型，已有构造参数、导入路径、枚举分支与无 GC 指针值继续有效。Window.inputCapabilities 分开报告后端支持、设备快照和触屏识别策略。未知的设备与可选轴使用 None。

开启 Window.setTouchGesturesEnabled(true) 后，原始 Contact 仍按序交付。每批触点在同一窗口、同一设备、同一缩放比例下聚合，产生配对的 Magnify 和 Rotate。两者共享累计变换和中心点，只有 Magnify 的 transformDelta 携带组合增量。Swipe 仍单独报告方向。加减手指时重新建立基准，少于两指时结束。捕获取消、失焦、模态阻断、系统操作、停用及无效变换终止识别。关闭窗口清理会话和订阅。跨平台观察入口为 Window.observeGestures。桌面 WindowEvent.Gesture 与观察入口交付同一事件，应用按需选用一个。Surface 只把 Native 事件转入原生手势路由。

Window.observeTaps 在原始触点分发后识别点按、双击和长按。长按复用窗口单次截止时间。Window.observeRelativeMotion 从相邻逻辑位置推导移动量。笔悬停经 Window.observePenHover 送达，不建立触点。Window.observeInputDevices 在收到平台通知后比较设备快照，变化时回调。

WindowEvent.Contact 交付直接接触的 Began／Moved／Ended(ContactState) 和 Cancelled(ContactId, PointerCancelReason, InputTime)。ContactState 保存 id、kind: ContactKind.Touch／Pen、位置快照 pointer: PointerState 和 pressure: Double?。ContactId 是窗口内一次实际接触的身份，结束后平台可以复用数值；不能跨窗口比较或把它当作永久设备身份。pointer 保存发生时的逻辑／物理位置、DPI、修饰键、时间及可得设备身份，pressure 仅在系统提供有效的归一化 0～1 值时为 Some。笔尖接触与鼠标按钮保持不同来源；不以触点合成鼠标 hover 或按钮。

Windows 使用 WM_POINTER 及 GetPointerInfo／GetPointerTouchInfo／GetPointerPenInfo；原生取消标记和捕获变化终止对应接触。整个原生 pointer 序列保持一致的默认处理，兼容鼠标消息按实际设备来源去重，不再次进入 UI 队列；原生消息处理路径保留，后续触摸 OLE 来源须从系统要求的合成鼠标入口启动。GTK 使用原始 GdkTouchEvent 序列和笔尖事件，表面坐标转换到实际内容视图；已接收的接触不再由 GtkGestureClick 发出另一份点击。原始触点不经平台内建手势枚举裁剪。

无活动 Began 的更新和结束不新建接触；接触取消、窗口失焦、模态或系统接管后清理活动记录，迟到输入不复活。单接触捕获丢失只取消该接触，普通鼠标捕获变化不终止无关触点。AppKit 触控板归一化位置不冒充窗口中的直接触屏坐标；没有实际接触事件时不伪造 Contact。

平台输入沿原 Application 队列与 owner 交付。native 事件头保存窗口、种类和观察时间；载荷按窗口事件、键盘、修饰键、鼠标、接触与原生手势分别保存，不把不同输入的字段叠加到一份无名参数表。三平台共用 native 输入结构和对应的 Scoop CLayout 声明；公共解码只处理 Scoop 的输入种类与相位，平台键码和修饰位通过各自的既有适配函数解释。原生输入附件由输入模块管理，复制、交付及释放仍遵守原系统窗口操作／拖放的时序。

平台 input 模块负责键盘／鼠标／接触／原生手势采集、输入状态初始化与释放、焦点切换的输入收尾以及原生输入附件。Windows 和 GTK 的窗口输入状态随原窗口保存；GTK 的布局与修饰键来源状态仍随 Application 保存。AppKit 沿 SWView 的原生 responder 与对象寿命维护状态，不增加平行宿主。销毁时先停止相应回调，再释放输入资源；窗口事件循环、模态过滤和原生默认处理顺序保持，文本模块继续拥有 IME 文档事务。新增输入继续沿同一平台边界转换，公共识别算法由 scoop.input 提供，控件间归属由 Surface／UI 承担。

滚动相位使用 Window 自己的 None／MayBegin／Began／Stationary／Changed／Ended／Cancelled 编码。AppKit 在平台入口显式转换 NSEventPhase；GTK 的连续滚动开始、更新和结束分别转换为 Began／Changed／Ended，传统 wheel 或没有原生阶段的事件保持 None。PixelDelta 使用当前事件 scale 对应的物理像素；AppKit／GTK 的逻辑表面像素只在平台入口乘一次 scale，Surface 转为局部逻辑像素时再除一次，LineDelta 不随 DPI 缩放。contact 与 momentum 相位独立，不把 begin／end 合并成一个普通滚动更新。

PointerEvent.Button 的 clicks 是本次按下的连续点击次数，至少为 1；与该按下配对的释放沿用同一次数，不因其间的移动、其他按钮或下一次计数变化而改写。不同窗口各自记录；按钮变化、失焦、系统操作／捕获取消、超时、超出点击距离或实际拖动结束旧多击序列。四次及更多点击保留实际次数，上层编辑器可统一按三击选择单位处理。

AppKit 继续使用 NSEvent.clickCount；GTK 使用 GtkGestureClick 的 pressed／released 次数，不在 Window 重算固定 0.5 秒／5 像素阈值。GTK 4.18 自身按 gtk-double-click-time、gtk-double-click-distance、gtk-dnd-drag-threshold 及设备／按钮变化结束计数；显式 Window 输入取消还重置该控制器，普通 Left 不取消按下，拖动后的 Up 保留原次数。

Win32 在原生 down／double-click／up 消息上补足 3、4 等连续计数，使用 GetMessageTime 的同源毫秒差、GetDoubleClickTime 及 GetSystemMetrics 的双击矩形。比较点使用屏幕物理像素，不使用内容逻辑坐标，窗口移动和 DPI 变化不会把不同屏幕位置当成同一点；双击矩形宽／高按中心点展开。SM_CXDRAG／SM_CYDRAG 为按下位置各方向的物理容差，移动越界只结束多击计数，继续当前按下／拖动／释放路由。已结束按下的正常 ReleaseCapture 不清空多击历史，异常捕获丢失和显式取消则清空。系统已标记的双击可作为首次可见输入的计数 2；已明确取消的序列不因该标记恢复。当前 Win32 鼠标入口仍为 DeviceId=None 的系统聚合指针，不伪造独立硬件身份。

这些计数不建立新的 timer／轮询；Windows 只在输入处理时读取阈值，GTK 沿现有控制器生命周期运行。Windows 连续次数达到 Int.MAX_VALUE 后保持该值，不溢出或回到 1。平台消息时间的局部比较不改变公共 InputTime 仍可为 Observed 的合同。原生次数的验收必须经过真实平台输入路径；直接提交 count=3 只验证编辑器消费，不能证明平台计数正确。阈值来源见 [GetSystemMetrics](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getsystemmetrics)；GTK 的取消与 released 配对行为以 [GTK 4.18 GtkGestureClick 实现](https://gitlab.gnome.org/GNOME/gtk/-/blob/4.18.0/gtk/gtkgestureclick.c)为基线。

ScrollDelta 的 x／y 表示内容在窗口坐标系中的位移：正 x 向右，正 y 向下。滚动容器将其取反为 offset，因此查看更右方／下方的内容分别对应负 x／y。后端以 OS 已应用用户滚动方向设置的事件为准，只归一坐标含义，不再次应用自然滚动设置；GTK 两轴取反，Win32 水平轴取反、垂直轴保留，AppKit 保留原生内容位移。LineDelta 和 PixelDelta 的单位／比例与相位合同不变。

后续光标捕获使用 None／Confined／Locked，warp 与相对输入分离；custom cursor 的 RGBA 与 hotspot 在创建时复制。移动／resize／系统窗口菜单请求需要有效输入上下文的平台，由后端保留原生 serial 并核对，不能靠定时回调伪造用户操作。

## 6. 绘制与 native 句柄

requestRedraw 合并 dirty，RedrawRequested 不递归触发；隐藏、遮挡或零尺寸时保留 pending redraw，恢复后再处理。prePresentNotify 是提交前通知，不能等价为 present、vsync 或 GPU 完成。图形设备与渲染管线由上层 renderer 管理。

native 子包提供 Unsafe 的 acquireNativeWindow，返回 NativeWindowLease；handle 按目标声明为 `NativeWindowHandle.AppKit(nsWindow: Ptr<Unit>, nsView: Ptr<Unit>)` 或 `NativeWindowHandle.Win32(hwnd: Ptr<Unit>, hinstance: Ptr<Unit>)`。当前目标不声明其他后端的句柄变体。取得 lease 和查询 handle 只在 owner 上进行，lease 保活窗口和 display connection；窗口 Closing 后不能取得新 lease。

lease.close 可跨线程且幂等，原子结束借用并把实际释放排入 owner 内部收尾队列，不直接在调用线程操作 GUI，不依赖已经停止接受业务的 ApplicationProxy。调用后不能再使用 handle；队列实际消费前继续保活原生对象。GC release 不得代替这个显式操作。

已有 lease 阻止库主动销毁原生窗口，但不保证显示服务器永远可用，也不扩展平台图形对象的线程权限。renderer 先结束 surface 及有关原生使用，再释放 lease；GC release 不调用窗口 API。lease 不授权在隐藏、零尺寸、待配置或 Closing 时提交帧。

NativeApplicationLease.acquireWindow 可接收可选 requestClose 回调，服务独立桌面资源的窗口绑定。窗口进入 Closing 时将回调排入 owner 收尾队列，最多交付一次；借用者必须停止原生使用并 close lease。显式先关闭 lease 会取消未交付回调，回调只负责现有资源收尾，不取得新的窗口借用。原有不带回调的调用行为保持不变。

## 7. 窗口及应用关闭

`Window.requestClose(): Boolean` 从业务代码排队一次普通 CloseRequested，供自绘窗口关闭按钮沿同一退出确认入口工作；它不直接 requestDestroy。返回 true 表示已接受排队。窗口受模态限制、关闭按钮禁用或应用不再接受业务工作时返回 false；交付时再次检查窗口仍可处理关闭请求，失效后不交付旧请求。实际销毁继续由应用明确决定。

独立托盘 Cone 所需的 NativeApplicationLease、显示器 workArea 及系统栏查询合同见[托盘规范](SCOOP-TRAY-SPEC.md)。这些入口复用既有 owner／mailbox／关闭通路；window 不引入托盘类型或 Linux 托盘依赖。

状态为 PendingConfigure／Open／Closing／Destroyed。CloseRequested 只表示意图；requestDestroy 幂等、非阻塞，先进入 Closing／通知并拒绝新业务，等 Closing 已交付、callback 和 lease 均退休后实际销毁并发一次 Destroyed。Closing 后不再交付业务输入／重绘；迟到原生事件按 id 和 phase 丢弃，Destroyed 为该窗口的最后事件。

ApplicationOptions.lastWindowPolicy 为 KeepRunning／Exit，默认 KeepRunning。桌面应用在 owner 线程开始退出时，`ActiveApplication.isExiting` 立即变为 true，在发出 Exiting 事件之前即可读取。退出先停止业务投递，发送 Exiting／Closing；随后继续服务 native cleanup、窗口销毁和可选 I/O 根收尾。所有窗口、watch、native callback、集成 session 均完成后，才停止主循环并返回／抛错。清理错误不阻止其他资源关闭，按 ResourceUseException 保留正文与清理失败。

在用户显式退出、handler 失败、安装失败和显示连接失联中都必须消费已经取得的资源。OS 强制终止和无法返回的 native 工作不承诺完整或有界关闭；不能通过 GC 或提前关闭句柄伪装成功。

## 8. asyncio 集成

Application.runWithAsyncio(handler) 是独立 Cone 的扩展，复用 eventLoop().attach 与 EventLoopSession。业务 handler 及 proxy 消息在 session 根 Context 和 owner 的 LoopExecutor 上运行，currentEventLoop 与 currentApplicationScope 可用。应用作用域保存该 executor；从其他 executor 调用捕获的应用作用域 launch／async，默认子任务仍排队到 owner。调用方须在发布前准备好任务状态，不把 launch 返回当成正文已经执行。根取消及时触发窗口收尾控制，不等 onClosed 才开始释放窗口；退出时 requestClose，继续原生循环至 onClosed。Exiting／Closing／Destroyed 在 owner 收尾 Context 执行，没有活动业务 scope。用于派发通知的内部唤醒不得循环生成 NewEvents／AboutToWait。

原始 Application.run 不初始化 io_uring；集成入口继承 asyncio 的平台要求。应用作用域的协程在任意真实挂起后都由保存的 execution 排队回 owner，包括第三方 continuation、Channel 和 blocking 的完成。显式 withExecutor／launch(executor) 可将工作交给后台 executor；EventLoop binding 仍表示 I/O 服务归属，其完成返回调用者的 executor。后台协程通过 withExecutor(loop.executor) 执行 owner 操作；普通线程／native callback 使用 proxy，或向已捕获的应用作用域启动任务。普通 Context binding 本身不切换线程，Canvas、窗口和可变 UI 状态仍只能由 owner 操作。

`scoop.window.native` 为当前集成 Cone 提供以下公开低层接口，不暴露 internal owner：

- `@Unsafe Application.runAttached(handler, attach: (ApplicationHost) -> ApplicationAttachment)` 与 run 共用单次入口；原生宿主可服务后、首个业务事件前调用 attach。安装失败回滚所有原生资源。
- ApplicationAttachment 是普通接口，`post(block: () -> Unit): Boolean` 投递业务闭包，`requestClose()` 请求现有 session 收尾；基础库不依赖 CoroutineScope／EventLoop 类型。
- ApplicationHost 提供 `isCurrentThread()`、`@Unsafe watchReadable(descriptor: Int, ready: () -> Unit): ApplicationWatch` 和 `@Unsafe watchWindowsEvent(event: Ptr<Unit>, ready: () -> Unit): ApplicationWatch`；选择与实际后端不匹配的通知在借用前报参数异常。监听不读取、复位或关闭借入 fd／HANDLE，不内联 ready。ApplicationWatch.remove 在 owner 上注销，当前 ready 退出、排队通知退休后回调一次。
- `postControl(block: () -> Unit): Boolean` 在关闭业务队列后继续接受收尾工作；控制闭包用 `requestExit()` 在 owner 开始关闭。`complete(failure: Throwable?)` 由 session.onClosed 在 owner 调用一次。无窗口时仍等待附着完成、watch 注销和已接受控制工作执行完。

WindowLoopHost 将这些实际操作适配为[asyncio 规范 11.3](https://github.com/scoop-lang/scoop-base-cones/blob/main/docs/specs/SCOOP-ASYNCIO-SPEC.md#113-宿主接入合同)的 EventLoopNotification／watch。根取消订阅只排入控制队列，不跨线程直接操作窗口；集成 scope 仅在业务回调期间绑定。通知派发与纯 I/O／watch 维护唤醒不自行产生新一轮 NewEvents／AboutToWait，避免空闲自唤醒。

## 9. 构建与验收边界

Darwin 使用语言规范 12.2.1、实现规范 2.7 的普通 native Objective-C `.m`／ARC 与 framework 声明。AppKit backend 由 NSApplication 正常循环驱动，以 stop 和唤醒返回；不调用 terminate。通知监听以 dispatch READ source 观察 fd，通过 common／tracking／modal modes 的 CFRunLoopSource 在 owner 派发；等待消费时暂停重复通知，注销先平衡暂停并等待 cancel handler，再退休 owner source。渲染层自行管理实际 layer／surface。

本阶段以所属 Cone 的 scoop.test 验证值、输入归一、API、真实 AppKit／Win32、native callback 与 asyncio 收尾；native 编译／链接／诊断使用必要的 compiler fixture。真实 surface 示例用单独 renderer Cone 消费 native lease。显示器热插拔、混合 DPI、输入法候选交互与真实用户拖动等依赖实际硬件／桌面输入的验收单独记录，不能用合成事件冒充。Linux／其他平台验收留待后续。

依赖 AppKit key window 与真实输入上下文的测试由所属 native 辅助 Cone 明确激活测试应用并请求测试窗口成为 key window，再以实际焦点和原生事件推进用例；不能把普通协作式 requestFocus 请求当成必然获得焦点的测试准备。

## 10. Win32 后端

Windows 窗口使用 Unicode HWND，创建前确认 owner 线程使用 Per-Monitor V2。尚未设置进程 DPI 时设置并确认；启动环境或宿主已经使用 Per-Monitor V1 时，沿 Win32 的混合 DPI 能力仅把当前创建线程升级到 V2，不再尝试改写已确定的进程默认值，既有 HWND 保留其创建时的 awareness。System Aware 等会虚拟化坐标的已配置模式仍明确失败，不改变现有 UI 的坐标合同。每次 WM_DPICHANGED 使用建议窗口矩形并重新读取内容像素尺寸，原子发布完整 metrics。内容逻辑坐标以窗口 DPI 换算；DesktopPosition／DesktopRect 使用物理虚拟桌面坐标。最小化提供零 drawable，隐藏／最小化期间保留 dirty；Windows 不提供普通顶层窗口完整遮挡查询，isOccluded 只报告系统可确认的最小化或 DWM cloaked 状态。

通知的启动入口也会在 Application 之前创建 COM／消息窗口，因此与应用创建共用原生 DPI 准备函数，先确定 owner 使用 Per-Monitor V2 再创建该入口的 HWND。后续应用创建读取同一个线程／进程模式，不以已有隐藏窗口为理由改变 DPI 合同；见[系统通知规范](SCOOP-DESKTOP-NOTIFICATION-SPEC.md)。

窗口属性通过正常 Win32／DWM API 实施，原生返回值在边界保留并转换为 WindowException。native 薄层的创建结果同时返回资源和状态码；setter 以状态码报告失败，不使用另一个错误缓存。主题建议使用 DWM 支持的暗色标题栏属性；缺少该属性时返回 Unsupported。透明背景供实际 renderer 使用，不承诺所有渲染设备都有 alpha 支持。

系统毛玻璃通过 DWMWA_SYSTEMBACKDROP_TYPE（38）设置 DWMSBT_TRANSIENTWINDOW（3），关闭使用 DWMSBT_NONE（1）。不使用从 Windows 8 起已无模糊效果的 DwmEnableBlurBehindWindow 或未文档化的 composition attribute。DwmGetWindowAttribute／DwmSetWindowAttribute 已存在于 Windows 10 基线；新增属性不增加 Windows 11 专用函数导入，也不提高窗口库部署基线。

backdropCapabilities 在实际 HWND 上以正确的 32-bit 载荷查询属性 38。成功表示入口可用；固定属性和正确载荷下的 E_INVALIDARG、E_NOTIMPL、HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED) 及 DWM_E_COMPOSITIONDISABLED 归类为功能不可用。setter 对同类拒绝返回 Unsupported；其他 HRESULT 保留为真实错误。查询不依赖 Windows 版本字符串、SDK 版本或 DwmIsCompositionEnabled 的兼容性 manifest 返回值。默认关闭且没有已安装效果时不调用新属性，因此旧 Windows 能继续创建普通窗口。

blur 配置与独立 transparent 意图分开。原生属性成功后协调客户区边距与宿主背景；失败恢复旧属性和边距，恢复失败仍报告原生错误。无 blur、非显式透明的 HWND 提供系统窗口底色，安装系统背景或显式透明时不以实色覆盖；启停只使宿主背景失效一次。系统透明效果关闭、高对比度或失焦可能采用实色背景，不改变接口能力的含义，不建立应用采样循环。

内容保护使用 Win32 的 `WDA_MONITOR` 显示提示，提交成功返回 `Requested`。会话缺少桌面合成且系统拒绝启用提示时，`setContentProtected(true)` 返回 `Unsupported`，创建时显式要求保护会失败。在同一会话中，如果系统确认窗口已经是 `WDA_NONE`，关闭保护返回 `Requested`，因此也可以使用默认属性创建普通窗口。其他设置错误保留 Win32 错误码。

DWM 报告桌面合成已关闭时，普通系统边框和不透明的自绘边框仍可切换，两者需要的合成边距均为零。要求延伸标题栏或透明背景时返回 `Unsupported`，通过创建属性要求这些效果则以 `WindowErrorKind.Unsupported` 失败。

服务会话也可以接收普通的 `WM_CHAR` 输入。如果会话无法启动 TSF，`setImeAllowed(true)` 以 `WindowErrorKind.Unavailable` 失败。生命周期测试在可见窗口站验证 TSF 启用、关闭与窗口连续重绘，在不可见窗口站验证隐藏窗口收到输入、保留重绘请求并完成关闭。

键盘的物理位置来自扩展 scan code，NumLock 与 Pause 按 Win32 的扩展位区分；Lang1／Lang2 不混同 Kana／转换键，当前键集合没有对应项时保留 WindowsScanCode。同值的 VK_KANA／VK_HANGUL 只在 scan code 明确识别 Kana 时命名，否则保留 WindowsVirtualKey。逻辑文字查询当前布局且不改变系统 dead-key 状态。普通文字由 WM_CHAR／WM_UNICHAR 交付；完整 IME 文档连接只使用 TSF，不保留 IMM32 组合／候选窗后端或运行时降级。TSF 提交、WM_CHAR 与 WM_IME_CHAR 不得重复交付同一文本；失焦／禁用取消组合并补发已交付按下键的 synthetic release。

owner 线程持有 ITfThreadMgr 和 TfClientId，每窗口管理 ITfDocumentMgr、context stack 与焦点。应用实现 ITextStoreACP 及必要的 composition／edit sink，系统提供 ITfContext。COM/C++ 对象不跨 Scoop ABI。连接启用、焦点、禁用、restart 与销毁均核对 connection generation；旧连接的迟到回调不能修改新状态。当前文档模型为纯文本、单选区；不为 TSF 富文本属性、embedded object 或多选区增加另一套公共模型，无法由公共批次表达的操作原子拒绝。

ITextStoreACP 的 ACP 范围是 UTF-16 单元范围；需要转换为 Scoop UTF-8 字节范围的编辑操作在 native 边界检查，切断 surrogate 或越界时拒绝整个操作。RequestLock 遵守 TSF 同步／异步锁规则；锁内只访问原生快照或临时投影，不调用 managed handler、布局或挂起。每个原子编辑事务按实际顺序投影文本操作，再生成一个带 connection／sequence 的 TextInputBatch；显式范围携带快照 baseRevision，无快照或范围未知时返回 unavailable，不能退回局部猜测。无效事务不部分交付；publishTextInputState(after=origin) 后才推进已处理序号，事务外存在未确认编辑时 surrounding／caret 查询不可用。

QueryInsert 返回当前文档内可替换的区间，不把待插入长度加进查询结果；InsertTextAtSelection 的 QUERYONLY 同样只查询当前替换区间，不改变文本、选择、组合或编辑序号，NOQUERY 允许省略区间输出。TSF 自身调用产生的文本／选择修改通过调用结果与同一个编辑批次交付，不在锁内反向发送 OnTextChange／OnSelectionChange；应用主动发布的修改仍按既有发布路径通知。同步锁不能重入时通过 session 结果拒绝；成功的同步锁取代此前待交付的异步请求，但保留该回调中新请求的后续锁。

composition 的开始、范围更新、提交、取消和 unmark 归一到现有 Preedit／Commit／ClearPreedit 操作；取消删除应用正在显示的组合，unmark 保留正文并仅清除组合标记。一个连接只有一个 composition 写入者。候选窗和点命中使用当前 revision 对应的已发布 caret，经客户区／DPI 转换回答 GetTextExt／GetACPFromPoint；文档变化、待确认编辑、连接结束、窗口尺寸或 DPI 变化立即使旧几何失效。

宿主使用 MsgWaitForMultipleObjectsEx 与 owner HWND。线程池 wait 一次只投递一个 HWND 就绪消息，owner 回调退出后重新监听；remove 停止 native wait 并等候 worker 退出，在 owner 排队消息和活动 ready 退休后报告完成，HANDLE 始终由 asyncio loop 持有。截止时间只安装所需原生 timer，Wait 不做周期轮询。真实系统 dialog、menu、move／size 循环继续派发 HWND 消息，因此能推进 asyncio；会进入模态的操作排在当前业务回调和 session pump 返回后。

## 11. Surface 基础层所需输入扩展

本节是 [Surface 基础架构](../surface/DESIGN.md)所需的输入合同。共享表示、AppKit 后端及 Cone 测试已实现；已有 Win32 后端同步 ABI 和事件映射，验证范围见 [实施记录](../surface/PROGRESS.md)。绘图、段落布局、动画、区域命中和帧源仍属于 graphics／surface，边界见 [Surface 设计](../surface/DESIGN.md)。

### 11.1 鼠标序列取消

新增 PointerEvent.Cancelled，携带 PointerCancelReason 与 InputTime。当前窗口鼠标模型只有一个聚合指针序列，取消结束该窗口已经交付的整个按下按钮集合，不伪造未知位置、按钮 Up 或 touch contact id。理由覆盖 FocusLost、CaptureLost、SystemOperation 与 Modal；窗口 Closing 的上层清理由 GUI 生命周期通知处理，不在 Closing 后另发业务输入事件。

失焦或原生侧确认捕获／跟踪中断时，先取消仍活动的鼠标序列，再交付相应的后续状态通知。正常最后一个 Up 已结束序列时不重复取消；原生取消和失焦归一只结束一次。PointerEvent.Left 仅表示离开内容区，滚轮 ScrollPhase.Cancelled 仅结束滚轮相位，两者均不替代鼠标序列取消。

AppKit 至少覆盖窗口／应用失焦；对系统可观察的原生跟踪中断报告 CaptureLost。mouseDragged 与正常 mouseUp 继续原按下序列，不能用 mouseExited 代替中断。Win32 将 WM_CAPTURECHANGED／WM_CANCELMODE 中的异常丢失映射为取消；正常 ReleaseCapture 也会触发消息，必须区分正常结束，避免抢在最后一个 Up 前取消。同一窗口已经持有捕获时，继续按下其他鼠标按钮沿用该捕获，不重复调用 SetCapture 而打断现有按钮集合。这里不增加 Confined／Locked 光标能力，也不把鼠标序列固定目标的 GUI 路由移入 window。

### 11.2 输入单调时间

InputTime 的两个变体分别为 `Event(MonotonicInstant)` 和 `Observed(MonotonicInstant)`。前者保存已可靠映射到系统单调时钟的原生发生时间，后者保存原生接收边界的采样时间。`mark()` 取出内联的时间点，可以直接与帧时间、窗口 deadline 或 MonotonicTimeSource.now() 比较。Event 描述时间来源，精度取决于平台。

PointerState 与 KeyEvent 均携带 InputTime，取消事件独立携带；平台缺少时间信息、无法可靠归一或生成 synthetic 事件时使用 Observed。不能用晚到业务 handler 的处理时刻替代原生接收时间，不用墙上时钟，也不把预测呈现时间当作输入时间。

原生捕获的秒／纳秒读数直接构造 MonotonicInstant。NSEvent.timestamp、Windows 消息时间等只有完成来源与原点转换后才能成为 Event；不能把外观相似的计数直接互减，不能假定系统睡眠前后仍使用同一未经验证的偏移。首批后端明确交付 Observed 也符合合同。

输入时间随原始 payload 保存；合并连续移动时保留最终被交付样本的位置、scale 与时间，不跨按钮／焦点／取消等顺序边界合并。相关验证覆盖来源标记、同源运算和排队延迟，不以精确计时断言替代事件顺序验收。


## 12. Linux Wayland 与 X11 后端

Linux 桌面接入首先面向 `x86_64-unknown-linux-gnu`，复用第 2～8 节的应用、事件、关闭、lease、deadline 和 asyncio 合同。`SCOOP_WINDOW_BACKEND=wayland` 或 `x11` 显式选择后端；未设置时有 WAYLAND_DISPLAY 则选择 Wayland，否则选择 X11。显式选择或已选显示连接失败正常报错，不静默改用另一个显示服务器。`WindowBackend` 报告实际 Wayland／X11；原始 Application.run 不初始化 io_uring。

Linux 窗口由 GTK 4.18 及以上与 libadwaita 1.4 及以上承载，X11／Wayland 仍是实际显示协议。装饰窗口使用 `AdwWindow`、`AdwToolbarView` 与 `AdwHeaderBar`；标题栏、圆角、阴影与桌面窗口按钮遵循 libadwaita。内容区保留 Scoop 自绘，不把普通组件改成 GTK 控件。窗口库本身不创建 GPU context，渲染器在取得 native lease 后挂载内容 widget。

GTK 的 GMainContext、eventfd 唤醒、最近 deadline 和借入的 readable fd 共用 owner 上的 poll 等待，不增加轮询线程。GTK signal 只更新原生快照或排队事件；业务 handler 在 GMainContext dispatch 之外执行，剪贴板的同步读取也不递归进入业务 handler。watch 不读取或关闭借入的 descriptor，remove 在活动回调及本轮就绪快照退休后完成。

GTK 在首次内容分配前取得的焦点先保存在原生快照中；首次 GeometryChanged 使窗口进入 Open 后，再交付当前 Focused 状态。Surface 的初始逻辑焦点因此能与 OS 焦点一致，不要求用户先切换到其他窗口再返回。

GTK 原生 popup 的输入转移仍属于同一宿主窗口，按[菜单规范](SCOOP-WINDOW-MENUS-SPEC.md#3-动作与快捷键)结合实际 toplevel 状态与 mapped 子菜单报告 Focused；避免把菜单取得输入误报为文本目标失焦，同时保留真正窗口失活的取消行为。

GTK 的 toplevel `suspended` 状态按窗口 Occluded 报告，恢复时同步清除。compositor 暂停发送帧时，上层由已有的不可绘制处理和有限 deadline 收束动画与交互，不继续等待不会到达的帧。

窗口 metrics 使用 GTK 实际分配的内容尺寸，排除标题栏和阴影；首次分配前为 None。内容尺寸请求按 GTK 的实际测量结果补入标题栏与窗口 CSS 内边距，不把这些装饰扣在应用请求的内容区内；窗口管理器及原生最小尺寸的约束仍由 GeometryChanged 确认。物理尺寸采用内容 widget 的整数 scale factor，与 GtkGLArea framebuffer 相同；分数桌面缩放由 GTK／compositor 合成，不把它再次乘入 framebuffer。内容尺寸分配和 widget 的 scale-factor 通知都更新同一完整 metrics；只有缩放变化、逻辑尺寸不变时，也发布 GeometryChanged，使渲染配置、输入场景和文本几何继续更新。显示器信息来自 GdkMonitor，输出移除时身份退休。Wayland 没有全局窗口位置或主显示器约定，相应查询返回 None。

GTK 原始接触事件与原生鼠标控制器采用相同的内容逻辑坐标：先从 GdkEvent 的 surface 位置减去 GtkNative 的 surface translation，再通过 widget 变换进入实际内容视图。标题栏与阴影只扣除一次，不把桌面位置或分数显示比例乘入局部位置；物理接触位置使用该次窗口的 backing scale 换算。

X11 的 outerBounds 查询实际原生顶层外框：沿 X11 窗口树取得 WM frame，读取其当前几何并转换到 GDK 桌面坐标；不能取得时返回 None。位置请求也以外框左上角的桌面坐标表达，在 WM 声明支持时使用 EWMH `_NET_MOVERESIZE_WINDOW` 的 NorthWest gravity，否则沿现有 X11 移动请求交给 WM。请求坐标先转换为 X11 原生单位，成功仍只代表 Requested。托盘定位使用这份实际外框尺寸，不以内容区冒充窗口尺寸。

GTK 按实际内容分配执行最小尺寸、最大尺寸和交互缩放步长。最大尺寸和步长在分配后尝试校正，同一目标不会反复请求。最大化、平铺和全屏由窗口管理器决定，最终以 GeometryChanged 为准。libadwaita 1.6 起可对单个窗口覆盖明暗配色变量，传 None 恢复跟随系统。

Wayland 可在合成器允许时请求最小化，`isMinimized` 返回 None，`requestMinimized(false)` 返回 Unsupported。X11 使用其窗口管理协议请求层级、位置与 attention。GTK 后端对内容保护、背景模糊和当前协议缺失的操作返回 Unsupported。显式要求不支持的创建属性会使创建失败。

GDK 交付的触控板捏合和旋转转换为每次事件的相对缩放与角度增量。滑动在序列正常结束时交付一次方向。失焦或取消会结束活动序列。

默认内容背景由 libadwaita 提供，透明窗口通过去掉该窗口和内容区背景实现；平台轮廓启用时由 GTK 合成圆角和阴影。renderer 负责正确的预乘 alpha 像素。X11 透明需要实际合成器支持，window 不自行启动合成器。

物理键使用 Linux evdev 编码，未知物理键为 NativeKeyCode.LinuxEvdev，未知逻辑键保留 XkbKeysym。逻辑键和布局来自 GDK 键盘事件，普通组合键与输入法使用 GtkIMContext；正文只经 TextInputBatch 交付一次。失焦取消组合和鼠标序列，并补发已经交付按下键的 synthetic release。重复键和指针滚动节奏由 GTK 处理，不另起重复计时器。输入保留原生接收边界的 Observed 单调时间。

文本剪贴板使用 GdkClipboard 的 MIME 表示，读取实际所有者的内容，不以本地副本伪造成功。多个文本表示由同一个 content provider 提供，纯文本同时使用 GDK 的标准字符串转换。GtkIMContext 的 commit、preedit 与 delete-surrounding 接入已有编辑批次；surrounding、selection 与 caret 只使用匹配连接／revision 的已发布快照。GTK 仅提供其实际输入法能力，Scoop 不重写 XIM 或 Wayland text-input 协议。

Linux native handle 为 `Gtk(window: Ptr<Unit>, view: Ptr<Unit>)`，分别是 GtkWindow 与可挂载渲染 widget 的内容容器。它们是借用对象，lease 保活窗口与显示连接；需要原始 GDK／X11／Wayland 对象的调用方通过 GTK 公共接口取得，不能绕过 GTK 向其 surface 单独提交 EGL buffer。renderer 先卸载内容 widget 和帧回调，再释放 lease。macOS AppKit 和 Windows Win32 的句柄及实现不变。

按真实桌面协议分别验证创建／属性／多窗口、DPI、输入／编辑、剪贴板、deadline、watch、跨线程投递和延迟 lease 关闭；合成事件仅证明归一与路由。显示器热插拔、真实输入法候选窗与硬件刷新行为单独记录，不能用合成事件声称完成。

### 创建配置的接收者入口

构造配置遵守 [库 API 风格](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-API-STYLE.md)：接收者回调同步执行一次，标量赋值替换、嵌套块基于当前值修改，异常不发布部分结果。以下结果的 copy(configure) 返回独立描述，原值不变；资源、模型与普通／suspend 函数按原有引用合同保存，构造不执行这些动作。

| 结果 | 构造入口与全部配置字段 |
| --- | --- |
| WindowAttributes | `windowAttributes(configure: WindowAttributesBuilder.() -> Unit = {})`；title: String = "Scoop"；size: LogicalSize = LogicalSize(800.0, 600.0)；visible: Boolean = true；frame: WindowFrame = WindowFrame.System(WindowContentMode.Standard)；resizable: Boolean = true；transparent: Boolean = false；requestActivation: Boolean = true；constraints: WindowSizeConstraints = WindowSizeConstraints()；position: DesktopPosition? = None；resizeIncrements: LogicalSize? = None；buttons: WindowButtons = WindowButtons()；level: WindowLevel = WindowLevel.Normal；theme: Theme? = None；blur: Boolean = false；contentProtected: Boolean = false；shadow: WindowShadow = WindowShadow.System、clientOutline: WindowClientOutline = WindowClientOutline.None、requireInputRegion: Boolean = false |
| ApplicationOptions | `applicationOptions(configure: ApplicationOptionsBuilder.() -> Unit = {})`；lastWindowPolicy: LastWindowPolicy = LastWindowPolicy.KeepRunning；applicationId: String? = None |

表中有新构造入口的 class 构造器内部化，不保留长参数重载、旧 companion 方法工厂或转发别名。Builder 构造器内部化。协议 struct 与少量小型完整值保留普通构造，copy 和父级配置成员直接复用同一值模型，不为它们另设顶层工厂。所有字段类型、默认策略和非法组合的领域检查仍以上文合同为准。

WindowAttributes 和 ApplicationOptions 发布只读值；完整修改通过 copy 产生新配置。macOS 的 ApplicationOptionsBuilder.macOSActivationPolicy 属性与 WindowAttributesBuilder.macOSTitlebar(TitlebarOptionsBuilder.() -> Unit) 配置平台字段；macOSTitlebar 块基于当前 flags，三个布尔字段默认 false。创建配置上的 setMacOSActivationPolicy／setMacOSTitlebar 删除，Window.setMacOSTitlebar 仍是对现有窗口的显式操作。配置不激活应用、不请求焦点、不创建窗口；Application／ActiveApplication.createWindow 的执行合同不变。


## 13. 数据拖放

Window 的标准格式、操作协商、接收资源与同步边界见[数据拖放规范](SCOOP-WINDOW-DRAG-DROP-SPEC.md)。三个桌面后端提供 registerDropTarget 和从当前真实输入启动的 beginDrag；源结果报告系统实际接受的操作，不自动删除来源。UI 接收沿 Accepted 路由。Touch／Pen 来源沿各平台公开入口启动，Windows 等待真实的系统兼容鼠标入口；真实设备与跨程序验收继续按交互打磨计划集中执行。

## 14. iOS 场景宿主

在 `aarch64-apple-ios` 和 `aarch64-apple-ios-sim` 上，UIKit 管理应用主循环。Scoop 的 `native-app` 在进程初始化时创建一个 `scoop.window.ios.UIKitApplication(handler)`。场景代理在主线程将本次连接的 `UIWindowScene` 交给其 Unsafe `connect(scene)`，并在断开时调用 `disconnect(scene)`。每次连接分配一个新的 `WindowId`，其 `UIWindow` 和内容 `UIView` 由这一连接持有。`ApplicationEvent.SceneConnected(window)` 在视图安装后交付，宿主可在此事件中挂载内容。失活和再次激活沿用同一窗口与内容。系统断开场景时先交付 `Closing`，既有 native 租约归还后交付 `Destroyed`。

UIKit 主循环上的窗口事件、定时器、编辑菜单、无障碍动作、Metal 帧通知和异步 I/O 交付共用运行时规范 3.5 的宿主线程登记。第一次独立交付创建的登记可供其他组件复用。场景断开只关闭场景资源。Metal 完成线程将需要的通知排回主循环。

需要结构化异步任务的场景用 `scoop.window.asyncio.attachUIKitScene(scene, handler, onClosed)` 连接。在主队列的 `EventLoopSession` 根作用域内创建窗口及其原生回调，因此场景事件、绘制和输入沿用附着时的 Context 与 `currentApplicationScope()`。返回的 Closeable 随场景断开关闭；普通前后台切换保留任务。会话退出时先退休窗口，子任务取消与清理完成后在主线程报告结果。

`ApplicationProxy.post` 从其他线程唤醒主队列。一次性 `WindowDeadline` 使用单调时钟，和桌面共享排序、取消及关闭语义。窗口的逻辑尺寸取自内容视图的 bounds，像素尺寸由视图显示比例换算并向上取整。`WindowMetrics.safeAreaInsets` 以视图逻辑点记录上、左、下、右边距，桌面窗口默认四边为零。iPadOS 26 及以上使用系统按垂直方向避让窗口控件的安全区域，系统关闭、最小化和缩放按钮获得的顶部空间也计入快照。旋转、显示比例或安全区变化均触发几何更新。桥接到渲染器时，通过 `NativeWindowLease.handle.UIKit` 在有效租期内读取 `UIWindow`、`UIView`。应用退出、桌面窗体装饰与桌面菜单由桌面目标提供。iOS 的结构化任务使用主队列场景附着入口。

UIKit 将直接触摸和 Pencil 交给内容视图。一次接触只发布一条 `WindowEvent.Contact` 序列；同时按下的触点各有独立标识。坐标为视图逻辑点和同一显示比例换算出的像素。仅在设备提供压力时上报归一化数值。取消触摸、失焦和场景失活时退休相应标识，晚到的移动或抬起不重新开始序列。接收时间取与窗口截止时间同源的单调时钟。

外接键盘按 `UIKey.keyCode` 的 USB HID usage 识别物理位置，未知值保留为 `NativeKeyCode.UsbHidUsage`。逻辑字符来自 UIKit 当前布局，命名键、按下、释放及修饰状态沿用公共模型。焦点离开时补发已交付按键的释放。iOS 的 `ShortcutModifiers.primary` 对应 Command，显示采用 Apple 修饰键符号。系统组合输入和响应者的编辑动作分别使用文本事务和编辑命令通道。[UIKit 硬件按键](https://developer.apple.com/documentation/uikit/handling-key-presses-made-on-a-physical-keyboard)

UIKit 的文本连接复用 `TextInputState`、`TextInputBatch` 和 UTF-8 字节范围。自绘内容视图为当前编辑器持有一个 UIKit 文本响应者；系统维护 marked text、选区与输入法交互，已发布的应用文本和已接受的光标几何供它查询。程序回写不产生新一轮用户编辑。每次连接使用独立的批次序号；关闭或替换连接后，旧的状态和光标发布返回 false。输入目的和软件键盘请求作用于当前连接，实际遮挡在内容视图的逻辑坐标中报告。浮动键盘按与该窗口的实际交集处理。

Scoop 焦点目标可独立发布 `Window.textCommandAvailability`。UIKit 的标准剪切、复制、粘贴、全选、删除以及 undo manager 按该快照查询可用性，每次已启用的动作交付一个 `WindowEvent.TextCommand`。只读内容无需开启键盘便可接收复制。Scoop 编辑器拥有撤销历史，系统响应者的文本投影与应用回写不另建一份用户操作。

UIKit 窗口在有前台焦点时可用反馈生成器提交触觉请求；返回 `Requested` 表示已向 UIKit 提交，设备与用户设置决定实际反馈。

## 15. HarmonyOS 宿主与 XComponent

文本输入使用 API 26 的 TextEditorProxy owner 线程回调。SetPreviewText 更新已有组合范围，InsertText 提交一次替换，FinishTextPreview 只接受已显示的组合，不再次插入正文；native 临时文本用于同一连接连续回调的 UTF-16 查询，应用按批次 origin 回写已经生效的状态。文档范围转换为 UTF-8 前检查完整标量边界，删除按真实 grapheme 边界扩展。SDK 要求的私有命令回调也必须注册；未约定的私有命令明确返回拒绝，不将其解释为普通编辑或伪造成功。关闭、失焦与解绑撤销连接，旧代理不再查询或修改当前编辑器。

需要文本输入的宿主在 `bind` 时提供同一 owner 的 `napi_env`。完整文本与选区通过公开 `inputMethod.getController().changeSelection` 通知系统；C 接口同名通知的 8K 上限不成为 Scoop 文档上限，也不通过截断正文或改变全局选区规避。通知按调用顺序执行，原生 Attach / Detach 与通知共用顺序；旧通知完成后才把系统连接交给新编辑器。退休连接的待发通知撤销，在途通知只保留其原生连接到完成，不再访问已关闭的窗口或托管对象。系统异步通知失败按原生回调失败处理。

同一次原生选择回调中的接受组合与 SetSelection 合成一个批次。失焦、后台或 Surface 消失时，先交付新的窗口活动状态，再交付输入连接 Disabled，避免仍看到旧焦点的编辑器在退休过程中重新 attach。

`HarmonyApplication.dispatchKey(window, HarmonyKeyInput)` 接收 XComponent 焦点路径上的 ArkTS `onKeyEvent` 中尚未被输入法消费的按键。宿主应在 XComponent 连接后请求其原生焦点，并在包围它的 ArkTS 容器接收冒泡按键；不能只依赖 Surface 型 XComponent 的通用 `onKeyEvent` 回调。输入保留 SDK keyCode、按下状态、系统 Unicode 和实际修饰键；Unicode 为零时不猜测键盘布局。native 只形成 Keyboard / ModifiersChanged，不把字符再次转成 Commit。按下集合负责 repeat 和失焦时的 synthetic release。宿主只转发这一路事件，不同时安装旧 XComponent native key callback，因为该旧接口不提供系统 Unicode，且两路转发会重复交付。平台返回事件继续由实际页面导航处理。

`HarmonyApplication.updateSoftwareKeyboard(window, state)` 发布系统键盘通知；Shown 的矩形为实际键盘与 XComponent 的重叠，使用窗口内容逻辑坐标。宿主结合 keyboardDidShow / keyboardDidHide、窗口 avoid-area 与组件布局通知更新它，浮动键盘保留原矩形，不扩成全宽底边。无法得到位置时使用 Shown(None)，不能从键盘可见推造高度。文本代理的可见性回调补充没有几何的状态，已有可见矩形在重复 Shown 通知时保留；Hidden 和连接结束清除遮挡。上层继续用既有 reveal / scroll 机制避让。

`aarch64-unknown-linux-ohos` 使用系统 UIAbility / ArkUI 主循环。`scoop.window.hmos.HarmonyApplication(loop, handler)` 的 Unsafe 构造接收 NAPI 主线程的 `uv_loop_t`，在同一 owner 上调用 `connect()` 创建一个逻辑 Window 并交付 `SceneConnected`。Unsafe `bind(window, component, context, surface = None, environment = None)` 将实际 `OH_NativeXComponent`、`ArkUI_ContextHandle` 与可选的 `napi_env` 绑定到该窗口；宿主已收到 SurfaceCreated 时一并传入仍有引用的 surface，避免丢失首次创建事件。不使用文本输入的窗口可省略 environment；使用时它必须在绑定与在途系统通知结束前保持有效。`unbind(window)` 只退休这次 XComponent 绑定与 Surface，窗口和内容根继续存在。新的组件可以重新绑定到同一 Window。`disconnect(window)` 才开始 Window 的 Closing / Destroyed；`close()` 退休整个应用注册，系统主循环继续运行。各操作检查窗口归属和 owner 线程。

宿主通过 `update(window, HarmonyViewState)` 发布实际显示比例、前台 / 焦点状态、主题与逻辑安全区。可选 `viewport: PhysicalSize?` 发布实际布局视口；未提供时使用 XComponent 的 Surface 尺寸。宿主应从 onAreaChange 换算并提供视口，因为系统可能不为零尺寸布局更新原生 Surface。窗口 metrics 使用该视口除以显示比例得到逻辑尺寸；触摸位置同样只换算一次。Surface 实际尺寸与视口尚不一致时暂缓绘制，Surface 不存在、零尺寸或后台时不可呈现；几何 / 活动状态变化通过公共事件发布。进程中的 Scoop 模块保持初始化，Surface 或页面重建不重新初始化 runtime。

`HarmonyViewState.textScaleFactor` 来自实际 Configuration 的 fontSizeScale，与显示 density 分开；可选 `reduceMotion: Boolean?` 来自公开 accessibility 的 animation-reduce 查询 / 通知。两者更新现有 InteractionPreferences，变化时交付公共偏好事件；无法取得系统值的可选偏好保持 None，不根据主题猜测高对比度或透明度偏好。宿主在配置通知与布局变化时重新发布主题、density 和安全区。安全区是系统 avoid-area 与实际内容视口的相交边缘；外壳已经避开的系统栏不能再次作为 Scoop inset。

应用语言 / locale 与布局方向由宿主从 Configuration / i18n 交给应用内容，使用已有 TextStyle.locale 和 direction(content, LayoutDirection)；它们不改变 Window 的输入坐标。应用需要在语言变化时更新自己的文本、主题文字样式与方向，不在窗口库中另建本地化中心。

HMOS accessibility provider 的递归预取结果按广度优先排列，使同一父节点的孩子连续出现；系统批量查询依赖该排列来遍历兄弟节点。节点的父子顺序、稳定身份和辅助焦点导航仍沿用公共语义树，不能为查询排列改变阅读顺序。原生快照应明确发布节点可见性与 opacity，不能依赖 SDK ElementInfo 的透明默认值。

输入框的辅助激活映射到公共 Focus 动作，辅助焦点与实际编辑焦点分别查询。Scroll / 可滚动输入框把实际子滚动条的能力暴露为系统 scrollForward / scrollBackward，优先使用纵轴，再用横轴；不选择 ignored 或没有真实范围的轴。系统选择与光标位置使用完整正文的 UTF-16 标量边界，受保护正文不对辅助文本查询暴露内容。

`NativeWindowLease.handle.HarmonyOS(host)` 借用这一窗口连接的原生状态。渲染器用窗口库原生头中的 C 接口取得有引用的 `OHNativeWindow`、实际像素配置及 Surface 代次；lease 防止连接状态销毁，原生对象引用防止跨回调借用失效。绑定替换、Surface 销毁、尺寸或显示比例改变都会使已取得的旧配置失效。原生回调表具有静态存储期，解绑先撤销组件到连接的关联，晚到的回调无法再找到已退休连接。

owner mailbox 使用宿主 libuv 的 `uv_async` 合并唤醒并排空队列；WindowDeadline 使用单次 `uv_timer`。关闭先清除托管回调，再关闭 native handle；native 状态保留到 `uv_close` 完成，不让已释放的 ForeignCallback 被再次调用。XComponent / VSync 回调不得跨 C ABI 抛出异常。目标的输入法、剪贴板、无障碍和系统偏好遵守前述公共模型，按[鸿蒙 UI 实施记录](../harmonyos/UI-IMPLEMENTATION.md)区分已验证范围。

窗口事件、编辑菜单、无障碍动作、Surface 与异步 I/O 在 owner 线程上交付托管回调时，共用运行时规范 3.5 的宿主线程登记。回调返回后恢复原 mode，退出本次根与 Context；同一 attachment 可复用仍有效的 TLAB。原生 VSync 与 I/O 等待线程只唤醒 owner。POSIX 线程退出时由 runtime 解除其持有的登记。关闭 Window、Surface 或 HarmonyApplication 只退休相应 UI 资源，不结束仍存活的 owner 线程；native-app 进程终止沿运行时规范 2.8.1 的进程生命周期处理，不依赖进程退出析构。

HMOS 的剪贴板通过 Pasteboard / UDMF 提供 `text/plain`，其他文本 MIME 返回 Unsupported；读取保留系统授权错误，空剪贴板与已有空字符串仍有区别。需要读取剪贴板的 HAP 声明 `ohos.permission.READ_PASTEBOARD`，并由宿主通过系统权限流程取得授权。平台没有独立 PRIMARY selection，因此该能力报告不可用。触觉使用 `VIBRATOR_USAGE_TOUCH` 提交短振动，声明 `ohos.permission.VIBRATE` 的宿主可使用该服务；Requested 只表示系统接受请求。SDK 报告 PERMISSION_DENIED 或 DEVICE_OPERATION_FAILED 时返回 Unavailable，不能据此推断设备不存在；参数错误和其他原生错误按正常失败返回。

`scoop.window.hmos.HarmonyEditMenu` 在当前 ArkUI UIContext 中呈现原生按钮组成的编辑菜单，采用公共标准命令模板和调用方标签；没有系统专用菜单模板时，PreferSystem 按已有合同回退到 Standard。动作使用实时可用性并回到窗口 owner 执行。关闭或解绑先断开托管回调，原生节点在消失通知和 libuv 退休完成后释放。场景内拖放复用移动端接触捕获、payload 与 DropTarget 协商，只在同一个 Scoop 窗口中交付；可选预览使用实际 ArkUI 图像，不声明跨应用拖放能力。

编辑菜单与拖放预览保留原编辑窗口的键盘焦点。Overlay 的公共坐标仍为 XComponent 局部逻辑坐标；显示后根据原生内容节点的实际屏幕位置换算平移，包含外壳偏移。后续拖动更新节点平移，不重复调用只在 show 前有效的对话框对齐配置。

编辑菜单按实际键盘矩形选择未被遮挡的区域，空间不足时由原生滚动容器承载命令，保证列表中的后续命令仍可访问。

`scoop.window.asyncio.hmos.HarmonyEventLoopHost(loop)` 接受同一 NAPI 主线程的 `uv_loop_t`，只借用并监听 asyncio 的 `ReadableDescriptor`，不读取 eventfd 或关闭 epoll。每个 watch 的原生线程以阻塞 `poll` 观察可读性，经 `uv_async` 回到 owner 执行 ready；回调返回前不重复交付同一次就绪，不依赖 ArkTS 轮询或系统允许继续嵌套 epoll。安装失败不留下等待线程或回调。移除唤醒并退休等待线程，在线程已回收且异步 handle 的 `uv_close` 完成后交付一次完成，此后不能再进入 ready。宿主必须继续运行到 `EventLoopSession.onClosed`，不在主线程调用阻塞的 run。

`scoop.window.asyncio.attachHarmonyWindow(loop, handler, onConnected, onClosed)` 返回 Closeable。在附着会话的根作用域中异步创建 HarmonyApplication / Window，再调用 `onConnected(application, window)`；窗口事件、绘制及输入继承该作用域，能够调用 `currentApplicationScope()`。宿主在 onConnected 中绑定仍然有效的 XComponent / context / Surface；连接前负责保留这些借用对象。关闭或业务失败开始退休窗口并取消根作用域，普通前后台和 Surface 重建不取消任务。onClosed 在 Window.Destroyed 已处理、子任务和 watch 已退休后调用一次；保留业务与清理失败，不让异常穿过 C 回调。关闭请求与所有窗口操作仍在 owner 线程进行。

HarmonyApplication 构造可传 `onFailure: ((Throwable) -> Unit)?`，接收宿主 pump 中未被业务处理的异常，包括 deadline、proxy 投递及原生派发。回调在 owner 上执行，负责关闭应用或明确处理失败，不能再次抛错；未提供时保留未处理原生回调失败的终止行为。异步连接助手使用此入口将失败合并到 onClosed 的结果。

文本连接通过实际 ArkUI_ContextHandle 调用 `OH_InputMethodController_AttachWithUIContext`，并用 `OH_TextEditorProxy_SetCallbackInMainThread(true)` 将编辑与查询固定在 owner 上；GetTextConfig 在调用 Attach 的同一线程执行。系统 UTF-16 位置转换为公共 UTF-8 字节范围，不能切开代理对；连续删除按完整字素边界生成替换。已发布文本与系统待应用投影分开，原生批次按连接与序号确认；程序发布不生成新编辑。关闭连接先 Detach，再删除回调关联及 TextEditorProxy，旧连接的状态或几何发布返回 false。候选矩形从逻辑内容位置按显示比例和宿主提供的屏幕原点换算为物理屏幕坐标。

## 16. Android 宿主

Android ARM64 从 API 30 起提供 `WindowBackend.Android` 和 `NativeWindowHandle.Android(host)`。Java 的 Activity 持有 SurfaceView 和主 Looper，宿主在普通 JNI 方法里调用一次 `scoop_app_init`。Scoop 通过 `scoop.window.asyncio.attachAndroidWindow` 在当前 Looper 附着异步作用域并连接窗口。主线程用 ALooper 监听 epoll、eventfd 和 timerfd，业务线程通过已有 ApplicationProxy 投递。所有 JNI 局部引用只在当前调用内使用，绑定期持有的 View 全局引用在解绑时释放。

`scoop.window.android.AndroidApplication` 处理宿主传入的 View 绑定、Surface 更换、尺寸与密度、系统外观、焦点、触点、键盘和文本编辑。窗口内容尺寸按物理像素除以 density 计算。Surface 销毁、应用进入后台或失去焦点时撤销活跃输入，暂停无效绘制。更换 Surface 保留逻辑窗口及内容树。Activity 销毁时退休窗口与异步作用域，进程级入口函数表继续有效。

Android 触点按 pointer ID 分派，手势途中新增和离开的触点分别处理，取消时结束全部活跃触点。文本连接使用 InputConnection 提供 UTF-16 选区和组合区，原生事件转换为 Scoop 的 UTF-8 字节区间，不能拆分代理对。剪贴板和文本操作通过当前 View 访问。桌面托盘和桌面窗口管理接口不参与 Android 构建。

鼠标悬停、离开和滚轮沿用公共 PointerEvent，滚轮使用行单位。Android View 的 PointerIcon 按 CursorIcon 映射，文本区域在系统指针进入和移出时恢复正确形状。来自触摸屏的接触事件不再重复投递为鼠标事件。
