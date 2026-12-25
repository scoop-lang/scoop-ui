# scoop.window

原生应用与窗口库，提供应用主循环、窗口生命周期、输入、菜单、文件面板、拖放、无障碍和平台交互偏好。窗口与 renderer 分离，应用可以使用自己的绘制设备，也可接入 Surface／UiHost。

Android API 30 及以上支持 ARM64。把 [ScoopView](native/android/java/ScoopView.java) 及同目录配套 Java 源码纳入应用，使用 [JNI 桥](../scoop.ui.component/examples/shadcn/android/native/bridge.c) 传递窗口事件。主线程上的 `AndroidApplication` 连接一个逻辑窗口，分开处理 Activity、Surface 与焦点变化。触摸、手写笔、鼠标、输入法、纯文本剪贴板与无障碍使用 Android 系统接口。见 [Android Gallery](../scoop.ui.component/examples/shadcn/android/README.md)。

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

## 依赖与入门

在应用的 `Cone.toml` 中声明直接使用的库：

```toml
[dependencies]
"scoop:scoop.window" = "0.1.10"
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

窗口操作在 owner 线程执行，其他线程通过 ApplicationProxy.post 提交工作。输入保留原生事件的时间、位置、缩放、修饰键与相位；触控板手势与直接 Touch／Pen 是不同输入来源。

原生能力按平台报告，不用自绘界面冒充系统菜单、窗框或对话框。renderer 的 lease、GPU 工作和借用句柄在窗口实际销毁前收尾。macOS／Windows／Linux GNU 提供桌面主循环；iOS／HMOS 由各自场景宿主接入，调用方法见平台声明与示例。

Linux GNU 可通过 SCOOP_WINDOW_BACKEND 选择 Wayland 或 X11。Wayland 的全局定位、原生拖放或窗口状态应按实际能力使用，不推测任务栏位置。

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
