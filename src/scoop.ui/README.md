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
"scoop:scoop.ui" = "0.1.1"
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

## 使用约定

render 描述当前界面，事件动作在执行时读取当前 State。读取建立更新依赖，稳定 key 连接后续描述与原实例；子项移动或主题更新不应通过重建整个根来保留状态。

应用持有业务状态，组件持有局部交互状态。Binding 读写同一业务值，setter 可以拒绝更新；控件不另存镜像值。文字草稿使用 TextEditorState，异步任务与 native 资源通过所属 scope 管理。

测量输出包含完整 metrics 与布局数据，场景只使用已测量的结果放置、绘制和登记输入。成功帧的几何供输入、caret、无障碍与拖放共同使用。

所有 UI 更新在 owner 线程执行。跨线程结果通过 ApplicationProxy 交付，真正的异步 UI 工作使用窗口异步桥。文本编辑以原生批次为准；缩放、RTL、手势、滚动残量和无障碍偏好沿对应公共合同处理。

## 示例与参考

- [自绘控件示例](examples/custom/README.md)
- [手势示例](examples/gestures/README.md)
- [拖放示例](examples/drop-target/README.md)
- [UI 规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-UI-SPEC.md)
- [无障碍规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-UI-ACCESSIBILITY-SPEC.md)
- [标准控件](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.component/README.md)
