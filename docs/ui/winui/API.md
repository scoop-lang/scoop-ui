# WinUI 组件使用入口

## ListView 与 GridView

两者共用应用持有的 `CollectionState<T>`。`CollectionData<T>` 为不可变的数据快照，每个 `CollectionItem<T>(key, label, value, enabled)` 使用显式唯一 key；更新数据时构造一次，选择变化无需重建数据索引。`CollectionValue(data, selected, mode)` 将数据、选择与模式放在一次 Binding，支持 None、Single、Multiple、Extended。模型操作回读实际采纳值，拒绝范围选择不会改变已接受的锚点；replaceData 保留仍存在的选择。

```scoop
import scoop.ui.*
import scoop.ui.component.*

val rows = CollectionData([
    CollectionItem(ViewKey.Number(1L), "Notes", "notes"),
    CollectionItem(ViewKey.Number(2L), "Draft", "draft")
])
val selected = CollectionState(CollectionValue(rows, mode = CollectionSelectionMode.Extended))
fun documentsList(): View = listView(selected) { height = Some(320.0) }
fun documentsGrid(): View = gridView(selected) { height = Some(320.0) }
```

ListView 默认行高 40，GridView 默认卡片 160×128、间距 8。宽高是逻辑视口尺寸，项尺寸和间距沿主题文字密度缩放；有限视口只实现可见、overscan 与活动输入需要的项。ListView 的 scrollbars 默认 Auto，Hidden 隐藏滚动条并保留滚动操作。悬停、按压、选中采用各自的浅层填充，列表单选指示为圆头短条，网格选中边框沿主题强调色变化；高对比度与减少透明度保留不透明状态色。自定义 itemContent 收到当前数据项和 selected，itemStyle／selectedStyle／states 在主题之后应用；itemFocus 可覆盖每项的键盘焦点外框，默认沿主题颜色与线宽绘制于项边界内。改变网格列数直接调整原卡片位置，不创建按行号标识的第二层数据。

方向键、Home／End、PageUp／PageDown 移动真实焦点；Ctrl 方向键只移动焦点，Shift 扩展范围，Ctrl+Shift 保留范围前的选择，Ctrl+A 在多选模式选择所有可用项。Enter／双击调用当前项，itemClickEnabled 可启用单击调用。onSelectionChange 只报告实际采纳的选择；禁用项不能新增选择。列表用 VirtualListHandle，网格用 GridViewHandle 的 focusItem／scrollToItem，目标离屏时仍使用原 LazyFocus 准备及显露；GridViewHandle.columns／realizedCount 来自接受帧。完整可运行例子见 [Gallery 集合页面](../../../src/scoop.ui.component/examples/shadcn/src/collections.scoop)。

itemContent 内用于选择项目的标题和说明应使用 label，或 `typography("标题", TypographyRole.Large) { selectable = false }`。Typography 默认允许选择和复制文字，会处理自己的鼠标事件；按钮、编辑器和明确启用的可选择文字同样保留自己的输入。Gallery 的卡片文字可直接点击选择，Local clicks 按钮只改变该卡片的计数。

## DocumentTabs

应用持有 `DocumentTabsState(DocumentTabsValue(tabs, selected), binding)`。每个 DocumentTab 使用显式唯一 key 和持久 content；状态的 value 是整个文档序列与选中的一次 Binding。select／close／move／insert／replace 回读实际采纳值，拒绝不会只删正文或单独切换选中项。move(key, before) 的 None 表示移至末尾，close 选中项后优先选择其后可用文档，再选择其前文档。

```scoop
import scoop.ui.*
import scoop.ui.component.*

val first = DocumentTab(ViewKey.Number(1L), "Notes", column { this.label("Notes content") })
val second = DocumentTab(ViewKey.Number(2L), "Draft", column { this.label("Draft content") })
val documents = DocumentTabsState(DocumentTabsValue([first, second], Some(first.key)))
fun documentWorkspace(): View = documentTabs(documents) {
    onCloseRequest = { tab -> !tab.dirty }
}
```

KeepMounted 默认保留非活动正文并暂停输入、绘制、语义及动画，Dispose 释放非活动子树。标题、关闭及加号为独立操作；没有 onAdd 时不提供添加入口。onCloseRequest 收到当前文档，可拒绝未保存项；onClosed 只报告实际移除，onReordered 报告实际 key 与新位置。拖放只移动同一个状态中的实际文档，重排仍保留原 key 和正文；Ctrl+Tab／Ctrl+Shift+Tab 切换，Ctrl+W／Ctrl+F4 关闭，Ctrl+T 添加。完整可运行页面及绑定拒绝、正文生命周期示例见 [Gallery DocumentTabs](../../../src/scoop.ui.component/examples/shadcn/src/document_tabs.scoop)。

选中标题和正文共享实体页体色，标签栏底色与它区分；未选中标题之间有细分隔线，悬停／按压及选中相邻边不会重复显示分隔。设置根 `style` 的 background 时，选中标题同时使用该背景，保持与正文衔接。明暗和 RTL 变化保留同一正文实例。

选中及悬停标题使用正文前景，普通未选中使用次要前景，按压使用主题 tertiaryText；标题和图标消费同一个实际 Press，关闭按钮仍独立操作。documentTabs 背景描述区分标签条、实体页体与未选中的独立悬停／按压状态；Fluent 亮色悬停层提高对比度，选中标签仍与正文保持相同页体色。

## CommandBar

栏内普通命令、切换命令和 More 入口共享主题 accent 悬停层，按压提供更深的反馈；Fluent Light 的中性层为黑 18／255，显示或隐藏标签使用相同状态色。减少透明度先合成到根底色，高对比度保留原配对前景与填充。

`commandBar(Array<CommandBarEntry>)` 提供自然宽度的命令栏；`width` 指定包含 padding 的总宽度，最终仍受父视口限制。`CommandAction` 的显式 key 在 primary 与 secondary 间唯一；标签、图标、enabled、priority 和 alwaysOverflow 属于同一个动作，checked 使用应用持有的 Boolean Binding。低优先级先溢出，同优先级从逻辑 End 起；菜单保留原动作顺序并去掉空分隔符。

```scoop
import scoop.ui.*
import scoop.ui.component.*

val marked = state(false)
val saves = state(0)
fun editingCommands(): View = commandBar([
    CommandBarEntry.Action(CommandAction(ViewKey.Text("save"), "Save", { saves.value += 1 }, priority = 10)),
    CommandBarEntry.Action(CommandAction(ViewKey.Text("mark"), "Mark", {}, checked = Some(marked.binding())))
]) {
    width = Some(480.0)
    showLabels = true
}
```

checked 写入被拒绝时不会调用 onInvoke；已经相同的值也不重复写入。菜单和栏内按钮都按 key 调用当前动作，删除和禁用立即生效。onOverflowChange 只在接受帧报告菜单中的动作 key，不包括分隔符；不要用它再维护一份命令状态。open、onCloseRequest 与 onClosed 沿用原非模态菜单合同。Toolbar 的方向键、Home／End 和 Tab 跳过不可用动作，content 内的编辑器保留自己的输入。内部命令组不裁掉焦点外框，默认 8 高留白同时容纳普通与隐藏标签按钮的外绘制；输入和可访问性范围仍是按钮本身。完整可运行例子见 [Gallery CommandBar](../../../src/scoop.ui.component/examples/shadcn/src/command_bar.scoop)。

实际交付与验证见 [PROGRESS.md](PROGRESS.md)，行为合同见 [组件规范](../../specs/SCOOP-UI-COMPONENT-SPEC.md)。

## NumberBox

应用持有数值绑定与 NumberBoxState，NumberBoxState.editor 是唯一编辑文档。界面编辑不会在每个字符时改写数值；Enter、步进和可选失焦提交读取完整草稿。错误与拒绝写入保留草稿，可通过 reset 明确恢复原绑定的显示。

```scoop
import scoop.ui.*
import scoop.ui.component.*

val amount = state<Double?>(Some(1.25))
val editor = NumberBoxState(amount.binding(), NumberBoxOptions(
    minimum = Some(0.0), maximum = Some(100.0), step = 0.25, largeStep = 5.0
))

fun amountField(): View = numberBox(editor) {
    label = "Amount"
    placeholder = "Empty is distinct from zero"
}
```

integers=true 使用没有小数部分的有限 Double，适合数量和 0–255 颜色通道，不改变 Long 的精度合同。parse／format 可接应用的明确格式；解析只在提交或步进中执行。spinButtons=false 隐藏按钮，键盘增减仍可用；enabled／readOnly 限制界面动作，应用仍可通过原绑定更新业务值。

完整运行消费者位于 [Gallery NumberBox 页面](../../../src/scoop.ui.component/examples/shadcn/src/number_box.scoop)。Up／Down 调整小步长，PageUp／PageDown 调整大步长，Escape 恢复草稿；composition 期间保持原输入。操作、主题与字体变化使用最新 Props，onValueChange 只报告 Binding 实际采纳的变化。

## TimePicker

`TimePickerState(Binding<LocalTime?>, TimePickerOptions(...))` 保存民用时间和唯一编辑文档。`timePicker(state)` 默认使用选择入口；`editable=true` 开启文字输入，Enter 提交，Alt+Down 打开选择。弹层以并排滚动列呈现小时、分钟、秒和 AM／PM，中心行与原输入框对齐；打开后焦点位于当前小时，方向键改变待确认值，Enter 确认。滚动、点击和键盘只改变待确认值，接受帧发布完成后更新中心项，停止后贴合整行，底部确认一次写入，取消保留原值。`clock=TimePickerClock.Hour12` 使用 12 小时制；`showSeconds` 与步进选项不会舍入已有时间，也不删去未显示的秒和纳秒。

空值与午夜分别表示 `None` 和 `Some(LocalTime(0, 0))`；required 可拒绝空值。可配置 parse／format 和 AM／PM 标签。外部绑定、关闭 veto、错误、只读和禁用见 [Gallery TimePicker 页面](../../../src/scoop.ui.component/examples/shadcn/src/time_picker.scoop)。

小时、分钟和秒列的邻行循环显示有效值，点击、方向键与滚动可以跨过首尾；停止后回到中央重复段，画面仍显示相同九行。归一化只迁移该列已经拥有的真实焦点，AM／PM 保持两个非循环候选。

## ColorPicker

`ColorPickerState(Binding<Color>, ColorPickerOptions(alphaEnabled=true))` 使用原 sRGB Color；`colorPicker(state)` 提供色谱、Hue／透明度滑块、棋盘预览和 RGB／HSV／Hex 编辑。模型的 RGB 方法使用 0–255 整数，HSV 使用度和百分比，setAlpha 使用百分比。灰色保留 Hue，黑色还保留饱和度；修改亮度可恢复用户选择的颜色。

Hex 输入只在 Enter 或 `commitHex()` 提交；`#RRGGBB` 保留原 alpha，启用透明度后可使用 `#AARRGGBB`。隐藏透明度控件不会改写业务 alpha。无效草稿与拒绝绑定保留错误；`reset()` 恢复绑定的显示。色谱方向键调整饱和度和亮度，拖动 Escape 沿原 Drag 合同撤销，外部更新不会被旧拖动恢复覆盖。回调和禁用／只读演示见 [Gallery ColorPicker 页面](../../../src/scoop.ui.component/examples/shadcn/src/color_picker.scoop)。

Hue／透明度滑块使用中性采样标记，外径 20、内径 10，悬停／按压不沿用普通 Slider 的强调色中心和内径变化。颜色仍由当前主题和有效偏好解析。
