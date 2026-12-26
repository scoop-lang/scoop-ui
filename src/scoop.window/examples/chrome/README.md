# Linux 自绘窗框与异形窗口

从仓库根目录构建。使用包含 GTK 4、libadwaita、X11、Xext 与 Skia 的 Linux SDK，按环境替换下方的 `sysroot`。

```sh
scoop build src/scoop.window --example chrome --release --sysroot sysroot -o /tmp/scoop-chrome
export WAYLAND_DISPLAY=wayland-0 GDK_BACKEND=wayland SCOOP_WINDOW_BACKEND=wayland
/tmp/scoop-chrome
```

如果需要在发布前联调源码，可在仓库根目录的 `Cone.toml` 临时加入以下配置。其他库也会使用本地窗口源码，联调结束后移除这组覆盖。

```toml
[overrides]
"scoop:scoop.input" = { path = "src/scoop.input" }
"scoop:scoop.window" = { path = "src/scoop.window" }
"scoop:scoop.surface" = { path = "src/scoop.surface" }
"scoop:scoop.ui.component" = { path = "src/scoop.ui.component" }
```

在 X11 会话中改用 `GDK_BACKEND=x11 SCOOP_WINDOW_BACKEND=x11 /tmp/scoop-chrome`。加 `--smoke` 自动往返切换四个选项，检查提交帧、窗框策略和圆环窗口尺寸后退出。

- 主窗口自绘标题栏和边框。拖动标题栏，切换 **GTK corners** 对比平台轮廓和无装饰模式。保留轮廓时可以单独开关 **GTK shadow**。
- 四个开关支持单指点按，抬指时切换。滑出开关、明显拖动或再放下一根手指都会取消这次点按。
- 在深色区域用单指或鼠标左键试单击、双击和长按。单击显示薄荷绿单圈，400 毫秒内在原处再点一次会变成紫色双圈。按住时进度环逐渐填满，满 500 毫秒会显示琥珀色时钟。松开后动画淡出，上方标签保留识别结果。
- 在深色区域用两指或更多手指捏合、旋转或同向滑动，也可以组合操作。蓝圈标出触点，表盘和箭头随手势变化，下方显示缩放比例、旋转角度和滑动方向与距离。松手后保留读数，点 **Reset** 复位。
- 把圆环拖到另一个应用上方。点击中孔、外边角或阴影应命中下层应用，拖动实色部分应移动圆环。关闭 **Hollow center** 后，中心也能拖动。
- 开启 **Pass all clicks through** 后，整个圆环都能穿透。关闭该选项即可恢复当前形状的输入。用主窗口的关闭按钮退出。

主窗口用 `setTouchGesturesEnabled(true)` 开启组合变换，从 `WindowEvent.Gesture` 一次读出变换量，保留原始触点绘制蓝圈。按钮和手势区共用 `TapGestureRecognizer`，按识别器给出的 `deadline` 唤醒窗口，手指静止时也能触发长按。触控板继续使用系统上报的相对增量和离散方向。识别规则见 [scoop.input](../../../scoop.input/README.md)。

[示例源码](src/main.scoop) 用一条奇偶填充路径绘制形状，并为同一帧放置 Input 和 Caption 区域。Surface 仅在帧获接受后发布区域。`requireInputRegion = true` 避免首帧前或缩放过程中出现短暂的矩形输入。软阴影单独绘制，始终在输入区外。

Wayland 使用透明缓冲和 GDK 输入区域。没有合成器的 X11 会话用 SHAPE 裁剪窗口，边缘为硬裁剪，此时不绘制软阴影。
