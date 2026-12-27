# scoop.ui

声明式 UI 的组件与状态基础层。View 描述界面，Component 负责组合与生命周期，Element 负责测量和场景输出；UiHost 将这些内容接到已有 Window、Surface、输入和字体资源。标准控件由 `scoop.ui.component` 提供。

浏览器入口沿用 runUiApplication，返回后由宿主继续投递事件。通过构建选项 --web-resource 传入字体，页面向 app.mjs 的默认导出传递 canvas、write 和可选的 renderer。默认使用 raster。选择 webgl2 或 auto 时可从返回对象的 renderer 读取实际后端。完整多主题示例见 [Gallery](../scoop.ui.component/examples/shadcn/web/README.md)。等待返回的挂载对象，调用 close() 关闭并等待 done。完整示例见[浏览器编辑器](https://github.com/scoop-lang/scoop-ui/tree/codex/wasmgc-web/examples/wasm-editor)。

## 主要 API

| 需求 | 入口 |
| --- | --- |
| 描述与组合 | `View`、`Component`、`Element`、`Props`、稳定 key |
| 状态与受控值 | `State<T>`、`state`、`Binding<T>` |
| 应用与窗口根 | `UiHost`、`UiWindow`、`ApplicationComponent` |
| 布局与场景 | `Constraints`、`LayoutResult`、`MeasureContext`、`SceneContext` |
| 生命周期与资源 | `ComponentScope`、`ApplicationScope`、`scope.resource` |
| 文本与交互 | `TextEditorState`、文本 host、焦点、Press／Drag、滚动与手势 |
| 无障碍与拖放 | 语义 handle、文本／集合投影、来源与目标 |

## 依赖与入门

在应用的 `Cone.toml` 中声明直接使用的库：

```toml
[dependencies]
"scoop:scoop.ui" = "0.1.10"
"scoop:scoop.ui.component" = "0.1.1"
```

以下片段使用公开 API：

```scoop
import scoop.ui.*
import scoop.ui.component.button

class Counter(scope: ComponentScope) : Component(scope) {
    private val count = state(0)

    public override fun render(): View = button(f"Clicked ${count.value}", { count.value += 1 })
}
```

## HarmonyOS 桌面集成

在组件挂载时用 `scope.claimWindowFrame()` 声明窗口装饰的唯一管理者。`scope.observeFrameMetrics` 会立即报告当前状态，并在窗口几何、最大化状态或系统按钮区域变化时再次调用。鸿蒙窗口的 `systemButtonArea` 表示系统三键的整体逻辑矩形。标题内容应避开这块区域，详见 [HarmonyOS 桌面窗口](../scoop.window/README.md#harmonyos-桌面窗口)。

`ComponentScope` 和 `ApplicationScope` 可用 `observeFileDialog`、`observePopup` 和 `observePrint` 订阅系统交互结果。已经完成的请求会立即交付结果。组件卸载或关闭订阅后，迟到的回调不会再触发该组件的动作。

## 从代码更新文本框

`TextEditorState` 可供多个 `TextEditHost` 显示。同一个状态只有一个输入会话。调用 `replaceAll`、改变选区或撤销编辑时，所有已挂载的视图都会更新布局，未获焦的视图也会在下一次绘制前使用新的文本和选区。调用 `host.update` 更换状态会同时切换布局订阅，`host.close` 解除订阅。

## 自绘区域的文字选择

在 `scoop.ui.text` 中实现 `TextSelectionTarget<P>` 保存文档位置、方向和复制权限。视口只提供 `TextSelectionFrame<P>`，按局部坐标查询命中、光标和高亮轮廓。普通段落仍可使用 `SelectableTextHost`。

挂载时调用 `scope.textSelection(area, focus, target, options) { error -> … }`。每次场景先放置输入区域、绘制内容，再调用 `controller.present(context, viewport, frame)`。控制器接管本次独立帧引用，输入只访问已接受的同版本帧。加载中的命中返回 `Pending`，通过 `onGeometryNeeded` 准备下一帧。滚动与缩放保留逻辑端点。越界拖选可以传入 `scrollBy = { delta -> scrollState.scrollBy(delta) }`，实际滚动后在下一次成功提交的帧上重新命中。

全选只读取端点。复制由目标在 UI 线程同步或异步完成。选区、权限或内容从外部改变后调用 `refresh()`，替换文档还需递增 `contentRevision`。过期回调无法写入剪贴板。可选导航器接收键盘移动方向、首选列与视口。

辅助功能节点以区域自身的 UTF-8 字节为准。用 `readOnlyTextSnapshot` 创建可关闭的字素、行、四边形与光标快照。在更新阶段调用 `updateReadOnlyText`，在场景阶段调用 `presentReadOnlyText` 一次。节点绑定快照期间保持它存活，单独改变选区时可以复用它。

## 使用约定

render 描述当前界面，事件动作在执行时读取当前 State。读取建立更新依赖，稳定 key 连接后续描述与原实例；子项移动或主题更新不应通过重建整个根来保留状态。

应用持有业务状态，组件持有局部交互状态。Binding 读写同一业务值，setter 可以拒绝更新；控件不另存镜像值。文字草稿使用 TextEditorState，异步任务与 native 资源通过所属 scope 管理。

测量输出包含完整 metrics 与布局数据，场景只使用已测量的结果放置、绘制和登记输入。成功帧的几何供输入、caret、无障碍与拖放共同使用。

所有 UI 更新在 owner 线程执行。跨线程结果通过 ApplicationProxy 交付，真正的异步 UI 工作使用窗口异步桥。文本编辑以原生批次为准；缩放、RTL、手势、滚动残量和无障碍偏好沿对应公共合同处理。

## 示例与参考

- [自绘控件示例](examples/custom/README.md)
- [输入与手势](../scoop.input/README.md) 提供组合变换与速度计算，UI 负责坐标转换、触点认领、命中及冲突处理。
- [手势示例](examples/gestures/README.md)
- [拖放示例](examples/drop-target/README.md)
- [UI 规范](../../docs/specs/SCOOP-UI-SPEC.md)
- [无障碍规范](../../docs/specs/SCOOP-UI-ACCESSIBILITY-SPEC.md)
- [标准控件](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.component/README.md)
