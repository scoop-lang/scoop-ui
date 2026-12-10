# scoop.ui.markdown

Scoop 内置 Markdown UI 库，提供源码编辑、只读预览、所见即所得和双栏编辑，以及可独立组合的查找、导航、大纲、折叠与格式工具。文档、解析和结构编辑由 `scoop.markdown` 提供；UI 层负责原生输入、虚拟视口、布局、交互与异步结果发布。

编辑器随 macOS、GNU/Linux 和 Windows 的 GUI 组件发布。iOS 和 HarmonyOS 应用可使用 [scoop.markdown 文档库](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/sysroot/src/scoop.markdown/README.md)解析和编辑 Markdown。

## 开始使用

在应用 Cone 中声明系统依赖，普通应用消费已安装的预编译库：

```toml
[dependencies]
"scoop:scoop.markdown" = "0.1.0"
"scoop:scoop.ui.markdown" = "0.1.0"
"scoop:scoop.ui" = "0.1.0"
"scoop:scoop.ui.component" = "0.1.0"
"scoop:scoop.ui.style" = "0.1.0"
```

视图的必需模型放在前面，可选配置使用与内置组件相同的 receiver DSL。下面的代码放在组件的 `render()` 中；`view`、`parser`、`search`、`navigation` 和 `folding` 是在组件生命周期内保持稳定的模型：

```scoop
markdownEditor(view, parser) {
    key = ViewKey.Text("document")
    options {
        source {
            lineNumbers = true
            padding = 24.0
        }
        rich {
            padding = 32.0
            typingShortcuts = true
        }
    }
    search = Some(searchController)
    navigation = Some(navigationController)
    folding = Some(foldingController)
    onChanged = { change -> saveIndicator.value = change.afterRevision.toString() }
    onOpenLink = { request -> openDocumentLink(request.destination) }
}
```

单独组合源码或预览时使用同一套配置方式：

```scoop
markdownSourceEditor(editor) {
    key = ViewKey.Text("source")
    readOnly = false
    options { lineNumbers = true }
    style { text { fontSize = 15.0 } }
}
markdownPreview(parser) {
    key = ViewKey.Text("preview")
    onOpenLink = { request -> openDocumentLink(request.destination) }
}
markdownRichEditor(parser) {
    readOnly = false
    options { typingShortcuts = true }
}
```

`markdownSearchBar`、`markdownNavigationBar`、`markdownOutline`、`markdownFoldingToolbar`、`markdownFormattingToolbar` 和 `markdownBlockToolbar` 都接受可选配置块，配置 `key` 和借用的 `fonts`。完整的可运行入口见[源码示例](examples/source-editor/README.md)、[预览示例](examples/preview/README.md)和[写作应用](examples/editor/README.md)。

## 模型和生命周期

`MarkdownEditorState(document)` 借用文档，持有方向选区、组合输入、保存 revision 和统一撤销历史。通过 `scope.resource` 管理 editor、parser 和其他可关闭控制器；先创建借用的 executor，再创建使用它的控制器，使卸载按相反顺序释放。文档本身是普通持久化 Scoop 对象。

`MarkdownParseController(editor, executor, application.proxy())` 统一管理完整解析和可选资源展开。构造与视图配置不会启动工作；挂载的视图调用幂等 `start()`，异步结果在应用 owner 线程发布。`current` 只提供与当前输入对应的 Ready 结果，`latest` 可包含等待更新的旧结果。使用 `refresh()` 显式检查 include 或图片等资源的更新。

`MarkdownEditorViewState(editor)` 持有模式、活动窗格、滚动与分栏比例。多个 ViewState 可以借用同一 editor，共享内容和历史，同时保持各自的模式与滚动。`setMode`、`setRightReadOnly`、`setSynchronizeScroll` 和 `setSourceFraction` 不改写源码。

配置块同步运行一次并发布完整配置快照。重复的 `options {}`、`source {}`、`rich {}` 和样式配置从当前值继续修改；空配置保留先前值。之后修改留存的 builder 不会改变已经创建的 View。重绘时可以重建 View 描述，但应保持模型和显式 `key` 稳定。

View 关闭自己的原生输入、段落资源、订阅和图像 lease；它不会关闭借用的 editor、parser、fonts 或图像控制器。控制器与视图必须属于同一个 editor，查找、导航和折叠必须属于要求的 ViewState／parser；错误搭配在配置边界拒绝。

## 主题、状态和交互

未指定样式的 View 从普通 `ThemeSource` 和 UI 偏好解析样式，支持明暗主题、文本缩放和对比度偏好。单独的源码／预览／富文本视图在未绑定主题时使用默认样式；组合控件和辅助工具沿用内置组件的主题上下文。应用应在实际 run／mount 入口绑定同一个稳定 ThemeSource。

预览和富文本可在 `options { maximumContentWidth = Some(860.0) }` 中限制正文列宽。正文在较宽的视口内居中，滚动条与输入区域继续覆盖整个组件，左右留白也能滚动；None 使用全部可用宽度。padding 和折叠 gutter 仍保留，未折行的超宽块可以横向滚动。自绘 measurement 的 `contentBounds` 提供当次正文列的滚动内容坐标。

`style {}`、`sourceStyle {}`、`richStyle {}` 产生显式完整样式，优先于默认主题。使用 `markdownSourceStyle`／`markdownPreviewStyle` 构造可共享样式，通过 `.copy {}` 修改。默认样式和等值的显式文本样式复用原生布局；前景色、字体、字号和字形特性仍属于排版输入。

`enabled=false` 禁用组件输入和命令路由。组合编辑器的全局开关与各窗格的开关共同生效；`readOnly=true` 保留选择、复制与滚动并阻止用户修改。只读 View 不锁定调用方拥有的文档，应用仍可以进行程序修改。

`onChanged` 在挂载期间对每个已发布文档差量通知一次，包括程序编辑和 Reset；选择、模式、纯布局更新和无变化编辑不产生该通知。组合编辑器不会因为两侧同时显示同一文稿而重复通知。

原生交互选项沿用内置文本组件的类型：

```scoop
val interaction = MarkdownInteractionOptions(
    contextMenu = textContextMenu { selection = TextContextMenuSelection.SelectWord },
    scrollbarBehavior = scrollbarBehavior { placement = ScrollbarPlacement.Gutter },
    semantics = ComponentSemantics(name = Some("Markdown source"))
)
markdownSourceEditor(editor) {
    options { this.interaction = interaction }
}
```

`ComponentSemantics` 提供名称、描述、节点引用、标签关系和自动化标识。禁用／只读及文本编辑能力来自实际组件状态。`contextMenuItems` 在标准文本菜单后追加应用菜单，回调在选区定位完成后执行；`importImages` 由应用处理文件或截图，返回待插入图片描述。

| 操作 | 行为 |
| --- | --- |
| 点击与选择 | 单击定位、双击选词、三击选逻辑行；Shift 点击及拖动保留方向和边界偏向 |
| 组合输入 | 共用原生 TextInputState 协议，候选窗只使用匹配的 Accepted 几何 |
| 上下文菜单 | 标准文本菜单、平台辅助点击、Menu／Shift-F10、长按与无障碍菜单动作 |
| 剪贴板 | 富文本优先读取 Markdown、HTML、普通文本；源码默认按字面插入，空的高优先级内容不回退 |
| 拖放 | 拖出真实可见选择；库内目标保留语义片段，同文档移动只产生一个撤销项 |
| 滚动 | 系统滚动条偏好、双轴、RTL、触控惯性与回弹，遵守减少动画偏好 |
| 无障碍 | 文本、方向选区、焦点、选择／替换／显露／菜单动作，以及独立滚动轴语义 |

## 编辑和扩展

所有源码位置与范围采用原文稿的 UTF-8 字节坐标，端点必须是 Unicode scalar 边界。`MarkdownSelection` 保留 anchor、cursor 及各自偏向；`MarkdownChange.map` 和 selection 的 `map` 跟随一次文档差量，不使用屏幕坐标代替源码坐标。

`replaceSelection`、`apply` 和 `transform` 共用 editor 历史。`Typing`、`Backspace` 和 `Delete` 合并连续同类输入，结构操作单独撤销。外部 Edit 进入历史，Reset 清空历史；`markSaved(revision)` 只记录实际保存的版本，后续修改仍显示为未保存。

富文本普通段落、标题和表格单元格可直接输入；跨样式和跨块替换通过 `MarkdownTextContent` 保留未选择的结构。Enter 拆块并延续列表，边界删除合块，列表 Tab 调整层级，表格 Tab 导航；TSV 矩形粘贴显式使用 `PasteTableTsv`。格式、代码、链接／图片和块命令也可由自建工具栏调用。

`typingShortcuts=true` 启用段首标题、列表、引用和闭合行内强调／代码等写作快捷方式。一次撤销回到触发键之前。代码、HTML、公式和自定义扩展可在原位打开源码，继续使用同一文稿、选区与历史。

解析扩展由 `MarkdownProfile` 注册，展示扩展通过 `MarkdownParseOptions.presenters` 注册。Inline／Block presenter 明确选择 Native、Source 或 Image，解析和展示阶段不访问 UI。普通图片及扩展图像通过 `MarkdownImageController` 和应用提供的 renderer 异步加载，详见[图像与扩展](IMAGES.md)。相对目标使用真实文稿 URI；`onOpenLink` 收到 `MarkdownLinkRequest`，内部锚点使用导航控制器。

查找默认搜索当前窗格显示的正文，覆盖跨样式短语和折叠内容；源码范围可显式切换。查找字段有自己的输入和历史，定位与替换映射回原文稿。导航、大纲和折叠控制器独立可组合，过期节点不用于修改新快照。

## 自绘宿主与性能

`MarkdownSourceHost`、`MarkdownPreviewHost` 和 `MarkdownRichHost` 供自绘 Element 使用，与 View 共用实现。宿主由调用方挂载／关闭，显式样式由调用方管理；`update()` 返回应传回 Element 的 `UiInvalidation`。`measure()` 返回调用方拥有的 measurement；自绘 Element 将它包装为完整 LayoutResult，并在释放时关闭 measurement。测量本身不发布输入几何；`scene()` 的 Accepted 结果才提交命中和原生输入所用的版本。

换宽最多保留两个实际宽度的行布局。可见范围以外的布局按 overscan 退休，仍被测量或 Accepted 帧持有的资源独立有效。回调换绑和纯视口装饰只更新场景；正文、原位投影、字体 revision、方向及排版配置变化仍请求布局。调用方提供的 FontCollection 保持借用，字体变化通过普通通知使布局更新。

本地性能验证覆盖首个可编辑视口、真实原生输入到 Accepted 帧、解析收敛、滚动、换宽和 120 次静态重绘。nursery 字节按实际帧计，不包含直接旧代或原生图形内存，GC 暂停单独记录。具体结果与长段限制见[性能记录](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/ui/markdown/PERFORMANCE.md)，不将观测值设为任意 API 限额。

接口合同见[UI 规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-UI-MARKDOWN-SPEC.md)，实际交互步骤见[验证说明](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/ui/markdown/INTERACTIONS.md)。API 注释随 `scoop doc` 和 `scoop api` 提供；库内普通测试使用 Cone 测试，真实窗口测试见 `tests-cones/`。
