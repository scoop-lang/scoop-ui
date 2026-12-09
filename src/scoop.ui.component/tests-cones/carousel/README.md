# 轮播触摸与鼠标验证

使用已准备的开发 sysroot 和当前配套库产物运行：

```sh
scoop test src/scoop.ui.component --test-cone carousel --filter 'contact carousel' --release
```

鼠标和触点共用吸附、方向、绑定拒绝／替换、键盘、子项点击、取消与停帧场景。另用真实队列中的两根触点验证关闭 hover／focus 暂停后仍暂停自动播放、最后结束后重新等待完整 interval。

`--filter 'native swipe carousel'` 单独运行 27 步原生离散滑动场景，覆盖 LTR／RTL、垂直方向、边界与 loop、nativeSwipe 开关、enabled、绑定拒绝，以及活动鼠标拖动被原生 swipe 接替后不重复提交、静止停帧和卸载。它复用相同真实轮播与原生事件队列。

触点载荷通过受控 native 队列进入实际 Window、Surface 和 UI，等待实际呈现；不代替真实触屏／笔或 Windows／GTK 原生入口验收。每个 Application 用例需要独立进程，鼠标场景用 `--filter 'native carousel'` 选择；桌面须允许窗口呈现与聚焦。验证结果见[交互实施记录](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/ui/interaction-polish/PROGRESS.md)。
