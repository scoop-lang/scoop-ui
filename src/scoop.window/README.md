# scoop.window

原生应用与窗口库，提供应用主循环、窗口生命周期、输入、菜单、文件面板、拖放、无障碍和平台交互偏好。窗口与 renderer 分离，应用可以使用自己的绘制设备，也可接入 Surface／UiHost。

Android API 30 及以上支持 ARM64。把 [ScoopView](native/android/java/ScoopView.java) 及同目录配套 Java 源码纳入应用，使用 [JNI 桥](../scoop.ui.component/examples/shadcn/android/native/bridge.c) 传递窗口事件。主线程上的 `AndroidApplication` 连接一个逻辑窗口，分开处理 Activity、Surface 与焦点变化。触摸、手写笔、鼠标、输入法、纯文本剪贴板与无障碍使用 Android 系统接口。见 [Android Gallery](../scoop.ui.component/examples/shadcn/android/README.md)。

Wasm GC 的 `Window.observeWebElement` 按窗口与挂载句柄投递画布子树消息。关闭订阅后，旧消息失效。原生 HTML 输入保留焦点、组合输入和剪贴板处理。遮挡区域仍走原有画布输入路径。

Web 目标用 `mountWindow(title, handler)` 绑定当前实例的画布。每个实例一个场景，初始化后由浏览器投递输入、截止时间和重绘。页面通过挂载结果的 close() 和 done 管理关闭。桌面多窗口和系统菜单只在相应平台提供。

从 0.1.5 起，Web 窗口通过 `Window.observeWebGLContext` 通知 WebGL 2 上下文丢失与恢复。使用 Surface 时由渲染器管理这项订阅。WebGPU 的设备丢失通过应用的 `done` 报告。

## 主要 API

| 需求 | 入口 |
| --- | --- |
| 应用与跨线程通知 | `Application`、`ActiveApplication`、`ApplicationHandler`、`ApplicationProxy` |
| 窗口与桌面几何 | `Window`、`WindowAttributes`、`WindowMetrics`、屏幕与工作区 |
| 输入和偏好 | `WindowEvent`、文字编辑批次、触点／手势、`interactionPreferences` |
| 菜单与文件面板 | `Menu`、原生 tracking、文件／目录选择 |
| 拖放 | 来源与目标、类型化数据、操作结果 |
| 无障碍与原生借用 | 语义树、文本／集合几何、native handle lease |

## 输入与手势

0.1.10 通过公开导入兼容原有输入 API。[scoop.input](../scoop.input/README.md) 统一定义键盘、指针、滚轮、触点、手写笔、手势及能力。窗口继续拥有事件队列与系统输入上下文。

读取 `window.inputCapabilities` 区分平台能力、已连接设备和窗口策略。调用 `window.setTouchGesturesEnabled(true)` 开启直接触摸变换。应用可使用跨平台的 `observeGestures`，在桌面上也可直接处理 `WindowEvent.Gesture`。`event.transformDelta` 每次组合更新只返回一个增量，`event.state.touchTransform` 包含累计位移、比例、角度、速度和手指数量。示例见 [chrome](examples/chrome/README.md)。

用 `observeTaps` 接收点按、双击和长按，`observeRelativeMotion` 接收窗口内指针移动量，`observePenHover` 接收笔悬停，`observeInputDevices` 接收设备快照变化。所有订阅都可独立关闭。

## 桌面保存格式

从 0.1.12 起，macOS、Windows 和 Linux 保存对话框会按 `SaveFileOptions.types` 中的扩展名顺序提供格式选择。把当前格式排在首位。切换格式时，系统对话框会更新文件名后缀。打开文件时仍按组合条件筛选。

## 依赖与入门

在应用的 `Cone.toml` 中声明直接使用的库：

```toml
[dependencies]
"scoop:scoop.window" = "0.2.1"
```

以下片段使用公开 API：

```scoop
import scoop.window.*

private object MainHandler : ApplicationHandler {
    public override fun onEvent(application: ActiveApplication, event: ApplicationEvent) {
        when (event) {
            case Resumed -> application.createWindow(windowAttributes { title = "Hello, Scoop" })
            case Window(_, WindowEvent.CloseRequested) -> application.requestExit()
            else -> {}
        }
    }
}

fun main() {
    Application().run(MainHandler)
}
```

## 使用约定

一个进程创建一次 Application，在主线程、活动 Job 之外启动并运行一次。Resumed 中创建桌面窗口，CloseRequested 由业务决定关窗或退出；默认关闭最后一个窗口仍继续运行，可选择 LastWindowPolicy.Exit。

macOS 收到 Dock 或 Finder 的重新打开请求时，会发送 `ApplicationEvent.ReopenRequested(hasVisibleWindows)`，并保留 AppKit 对已有窗口的默认处理。应用可在最后一个窗口关闭后用此事件创建起始窗口。窗口全部最小化时，可见窗口数也可能为零，因此应核对自己仍持有的窗口。普通焦点切换不会触发此事件。

从 0.1.13 起，Finder 与 Dock 打开文件时按顺序为每个本地路径发送 `ApplicationEvent.OpenFileRequested(path)`。在 macOS 引入 `scoop.window.platform.macos`，打开或保存成功后用 `active.noteRecentDocument(path)` 更新系统记录。`active.recentDocumentPaths()` 和 `active.clearRecentDocuments()` 读取和清空本应用的最近列表。

Windows 引入 `scoop.window.platform.windows` 后，可用 `active.addRecentJumpListLink(arguments, title, description)` 向任务栏提交指向当前程序的最近项目。应用应按 Windows 命令行规则引用参数，在应用选项和快捷方式中保持相同的 AppUserModelID。操作系统负责显示和管理记录。

窗口操作在 owner 线程执行，其他线程通过 ApplicationProxy.post 提交工作。输入保留原生事件的时间、位置、缩放、修饰键与相位；触控板手势与直接 Touch／Pen 是不同输入来源。

原生能力按平台报告，不用自绘界面冒充系统菜单、窗框或对话框。renderer 的 lease、GPU 工作和借用句柄在窗口实际销毁前收尾。macOS／Windows／Linux GNU 提供桌面主循环；iOS／HMOS 由各自场景宿主接入，调用方法见平台声明与示例。

Linux GNU 可通过 SCOOP_WINDOW_BACKEND 选择 Wayland 或 X11。Wayland 的全局定位、原生拖放或窗口状态应按实际能力使用，不推测任务栏位置。

## HarmonyOS 桌面窗口

UIAbility 创建并持有系统窗口。使用 `scoop-hmos` 桌面模板时，在 `ApplicationEvent.SceneConnected(window)` 接收这个窗口。不要在 `Resumed` 里再创建窗口。宿主可在转发连接事件之前调用 `active.setHarmonyHostServices` 与 `active.setHarmonyFrame`，后续用 `HarmonyApplication.update` 传入 `HarmonyViewState.frame`。宿主接口在 `scoop.window.hmos` 包中。

- 连接后可用 `window.setTitle`、`active.setControlFlow` 和 `active.proxy().post`。等待、连续轮询和一次性单调时钟截止时间共用 UIAbility 的事件循环。
- 在系统 `windowWillClose` 中暂缓关闭并调用 `window.requestClose()`，应用收到 `WindowEvent.CloseRequested`。宿主也可以通过 `HarmonyApplication.requestExit()` 提交 `ApplicationEvent.ExitRequested`。保留未保存文档时可继续编辑，确认退出再调用 `ActiveApplication.requestExit()`。实际关闭后由 UIAbility 断开场景，释放窗口和输入连接。
- `window.frameCapabilities.extendedContent` 为真时，用 `window.setFrame(WindowFrame.System(WindowContentMode.Extended))` 让内容延伸到标题栏。系统继续管理三键、边框、圆角和阴影。`systemTitlebarGestures` 为真时，标题区域的拖动和双击由系统处理。窗口不支持完全接管三键的 `WindowFrame.Client`。
- 在 `WindowEvent.FrameChanged` 和 `GeometryChanged` 后重读 `window.frameMetrics`。系统以 vp 提供三键整体矩形，库转换为内容逻辑坐标并放在 `systemButtonArea`。从逻辑内容宽度减去该矩形的 `origin.x` 即可取得右侧占用宽度。矩形尚未就绪或标题栏独立显示时为 `None`。不为单个按钮猜测位置。
- `window.requestMaximized` 与 `window.requestFullscreen` 只提交请求，收到事件后读取 `isMaximized` 与 `isFullscreen`。退出放映时，宿主仅还原本次请求改变的窗口状态。没有桌面能力的宿主返回 `RequestStatus.Unsupported`。

### ArkUI 输入

在与 XComponent 对齐的父容器上监听 `onMouse`，将局部 vp 坐标传给 `app.dispatchMouse(window, HarmonyMouseInput(...))`。宿主要按平台枚举成员转换动作和按钮，不能直接透传平台整数。窗口库的动作编码为按下 0、抬起 1、移动 2、悬停 3、进入 4、离开 5、滚轮 6、取消 13。按下和抬起的按钮编码为左键 0、右键 1、中键 2、后退 3、前进 4。

轴事件的横纵轴值取反后以 vp 传入。可传入 Ctrl、Shift、Alt 和 Meta 的位掩码。按下和抬起共享点击次数，取消、隐藏、失焦或解绑会清理按键与拖动状态。

触摸默认保留 `WindowEvent.Contact`。仅处理桌面指针的画布可显式调用 `app.setTouchAsMouse(window, true)`，单指接触将改走左键指针通道。手写笔仍按触点交付。桌面鼠标事件和系统投射出的触摸事件不会触发两次点击。

在 `onKeyPreIme` 中仅拦截按住 Ctrl 且未按 Alt 的字母或数字快捷键，转发后消费该事件。其余按键在 `onKeyEvent` 中交给 `app.dispatchKey`。窗口按键码把 Ctrl 组合键还原为小写字母和主键盘数字，保留 Shift 等修饰键。普通数字键缺少 Unicode 时会补全数字。活动输入连接未组词时，普通可打印键通过 `TextInputEvent.Edit` 提交一次。请只从文本编辑批次插入文字，键盘事件可用于快捷键与导航。

## Linux 自绘窗框与异形窗口

用 `application.desktopCapabilities().frame` 查询当前后端。GTK 支持 `clientOutline` 时，可以隐藏原生标题栏，让应用绘制整个客户区，同时保留平台圆角、系统阴影和边缘缩放。

```scoop
val panel = application.createWindow(windowAttributes {
    frame = WindowFrame.Client
    clientOutline = WindowClientOutline.Platform
})
```

`panel.setClientOutline(WindowClientOutline.None)` 恢复无装饰模式。`setShadow` 单独控制平台阴影。自绘按钮可以按 `frameState` 给出的布局和可用操作排列。

异形窗口使用默认无装饰的 Client、透明背景和形状对应的输入区域。开启 `requireInputRegion` 后，首帧前以及区域失效期间，点击会穿过窗口。Wayland 用透明像素定义外观，X11 支持 SHAPE 时还可设置原生裁剪区域。Linux 构建需要 GTK 4、libadwaita 和 Xext 开发文件。

## 示例与参考

- [Linux 自绘窗框与可拖动圆环](examples/chrome/README.md)

- [Metal 窗口示例](examples/metal/README.md)
- [Windows DXGI 示例](examples/dxgi/README.md)
- [原生拖放示例](examples/drag-drop/README.md)
- [窗口规范](../../docs/specs/SCOOP-WINDOW-SPEC.md)
- [文件面板规范](../../docs/specs/SCOOP-WINDOW-DIALOGS-SPEC.md)
- [拖放规范](../../docs/specs/SCOOP-WINDOW-DRAG-DROP-SPEC.md)
- [无障碍规范](../../docs/specs/SCOOP-WINDOW-ACCESSIBILITY-SPEC.md)
