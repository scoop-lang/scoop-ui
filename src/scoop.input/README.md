# scoop.input

跨平台键盘、指针、滚轮、触点、手写笔和手势。可以用记录的输入序列独立运行，无需窗口、图形设备或事件循环。

```toml
[dependencies]
"scoop:scoop.input" = "0.1.1"
```

窗口应用直接依赖 [scoop.window](https://github.com/scoop-lang/scoop-ui/tree/main/src/scoop.window) 0.1.11 即可。原有的 `import scoop.window.*`、具名导入、枚举分支和构造参数仍然有效。两个包使用同一套类型。窗口拥有系统回调、键盘布局、输入法上下文、捕获与生命周期。输入库负责平台键码映射、快捷键匹配、坐标与事件、能力描述和识别算法。

## 窗口应用

```scoop
import scoop.window.*

fun listen(window: Window, update: (GestureDelta) -> Unit): Closeable {
    val caps = window.inputCapabilities
    if (caps.touchscreenGestures.magnify == InputSupport.Derived)
        window.setTouchGesturesEnabled(true)
    return window.observeGestures { event ->
        when (event.transformDelta) {
            case Some(val delta) -> update(delta)
            case None -> {}
        }
    }
}
```

触屏变换默认关闭。开启后保留原始 `ContactEvent`。桌面应用也可以在 `WindowEvent.Gesture` 中处理同一组事件，每个使用者只需选择一条路径。观察者在窗口所属线程工作，调用订阅的 `close()` 停止接收，关闭窗口也会清理订阅。参见 [chrome](https://github.com/scoop-lang/scoop-ui/tree/main/src/scoop.window/examples/chrome)。

- `event.origin` 区分系统手势与触屏推导。系统触控板事件继续沿用原生增量。滚轮不会触发捏合。
- `event.transformDelta` 在一组触屏事件上仅返回一次组合增量。将当前缩放乘以 `scale`，累加顺时针弧度 `rotation` 和逻辑位移 `panX`、`panY`。随后的配对事件返回 `None`。触控板上的独立缩放和旋转各有一次增量。
- 触屏事件的 `event.state.touchTransform` 保存本次手势的累计变换、手指数量和近期速度。坐标原点在内容区左上角，向右、向下为正。速度单位为逻辑坐标每秒。
- 原有 `Magnify` 和 `Rotate` 分支仍可各自处理相对缩放减一和旋转弧度。纯平移时两者可为零。快速平移结束后另发一次 `Swipe` 方向，不应再次加到位移。
- `window.observeTaps` 提供 `Tap`、`DoubleTap` 和 `LongPress`。首次点按立即报告，第二次符合条件时报告双击。长按由一次性截止时间触发，不依赖重绘。控件仍需检查命中范围和事件归属。
- `window.observeRelativeMotion` 从连续窗口坐标推导移动量。离开、取消、设备切换或比例变化会重置基准。该功能不会锁定鼠标，亦不提供硬件原始增量。
- `window.observePenHover` 报告悬停。笔尖接触从 `ContactState` 获取归一化压力和可选的 `pen` 数据。倾斜角用度表示，缺失值保留为 `None`。

## 能力与设备

`inputCapabilities()` 提供当前编译目标的后端能力。窗口的 `inputCapabilities` 另含设备快照和窗口开关。HarmonyOS 的 ArkUI 宿主支持原生鼠标位置和滚轮，相对位移按连续位置推导，设备是否已连接仍可能未知。支持级别为 `Native`、`Derived`、`Unsupported`、`Unknown`。可用设备以 `Some(true)`、`Some(false)` 或 `None` 报告，未知不等同于设备缺席。后端支持某轴时，具体设备仍可能没有该轴。

| 后端 | 触屏变换 | 原生触控板缩放、旋转、滑动 | 笔尖之外的笔数据 | 设备快照 |
| --- | --- | --- | --- | --- |
| GTK Wayland / X11 | 推导 | GDK 提供时可用 | 倾斜、橡皮擦、悬停 | 默认 seat |
| Win32 | 推导 | 未提供 | 倾斜、橡皮擦、悬停 | 系统指针、数字化仪、触点上限 |
| AppKit | 未提供 | 支持 | 未提供 | 未知 |
| Android | 推导 | 未提供 | 橡皮擦、悬停 | InputDevice |
| iOS / HarmonyOS | 推导 | 未提供 | 仅笔尖和可选压力 | 未知 |
| Web | 推导 | 未提供 | 倾斜、橡皮擦、悬停 | 浏览器报告的触点上限 |

`window.observeInputDevices` 在相关系统通知后比较快照，变化时才回调。GTK、Win32 和 Android 使用系统通知，Web 在画布布局变化时重新查询。设备列表可能仅代表逻辑座席，不能据此推断物理设备数量。系统保留的手势可能不会交给应用。

## 无窗口使用

为每个独立输入区域创建一个 `TransformGestureRecognizer`。按顺序接收 `contact(event)` 返回的边界事件，并在每批移动结束时接收 `flush()` 的返回值。相邻事件可携带 `ContactState.frameId`。触点重复更新或帧标识变化时，识别器先提交上一批。丢失焦点、取消捕获或停用时处理 `cancel(time)` 的返回值。

用至少两个同设备触点拟合平移、旋转和等比缩放。默认动作阈值为 4 个逻辑单位，手指数变化时重设基准并保留已报告的变换。平移达到 48 个逻辑单位、持续不超过 500 毫秒且没有明显缩放或旋转时，正常结束可产生滑动。可在构造时调整阈值。自定义路由可用 `fitContactTransform` 处理同一组已配对的局部坐标。

`TapGestureRecognizer` 返回单次命中的 `TapEvent`。在 `deadline` 到达时调用 `advance(now)`，结束输入时调用 `cancel()`。默认容差为 12 个逻辑单位，双击间隔为 400 毫秒，长按为 500 毫秒。`VelocityTracker` 和 `RelativeMotionTracker` 可单独使用。

```sh
scoop test src/scoop.input --release
```

键位映射来源见 [第三方说明](THIRD-PARTY.md)。
