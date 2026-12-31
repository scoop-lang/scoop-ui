# 公共 API、主题与组合合同

设计日期：2026-11-04；完成日期：2026-11-06。状态：所属批次已交付，见 [实施记录](PROGRESS.md)。本文记录公共 API 的设计与组合原则；完整字段、默认值和错误合同以各库现行规范为准。

## 1. 沿用 Scoop 的声明与状态模型

所有入口继续返回普通 View，使用持久 Component／Element 和更新后的 Props。必需的模型、绑定、内容、动作在 configure 之前；配置块同步执行一次，只构建描述。多子项使用现有 ChildrenBuilder 的真实成员或 `add(View)`，不引入第二种 DSL、隐式收集表达式、React hooks 或挂载树 Provider。

代表签名如下；configure 的具体 builder 按控件定义，不用一个万能配置对象承载所有字段：

```scoop
button(content: View, onClick: () -> Unit, configure: ContentButtonBuilder.() -> Unit = {}): View
checkbox(checked: Binding<Boolean>, configure: CheckboxBuilder.() -> Unit = {}): View
checkbox(checked: Binding<CheckState>, configure: CheckboxBuilder.() -> Unit = {}): View
input(state: TextEditorState, configure: InputBuilder.() -> Unit = {}): View
textarea(state: TextEditorState, configure: TextareaBuilder.() -> Unit = {}): View
inputGroup(configure: InputGroupBuilder.() -> Unit): View
radioGroup(selected: Binding<T?>, configure: RadioGroupBuilder<T>.() -> Unit = {}): View
toggleGroup(selected: Binding<T?>, configure: ToggleGroupBuilder<T>.() -> Unit = {}): View
toggleGroup(selected: Binding<Array<T>>, configure: ToggleGroupBuilder<T>.() -> Unit = {}): View
inputOtp(state: TextEditorState, length: Long, configure: InputOtpBuilder.() -> Unit = {}): View
slider(values: Binding<Array<Double>>, range: RangeSpec, configure: SliderBuilder.() -> Unit = {}): View
fieldLabel(text: String, target: FieldTarget, configure: FieldLabelBuilder.() -> Unit = {}): View
item(configure: ItemBuilder.() -> Unit = {}): View
item(content: View, configure: ItemBuilder.() -> Unit = {}): View
itemGroup(size: ItemSize = ItemSize.Default, configure: ItemGroupBuilder.() -> Unit): View
collapsible(open: Binding<Boolean>, content: View, configure: CollapsibleBuilder.() -> Unit = {}): View
accordion(selected: Binding<T?>, configure: AccordionBuilder<T>.() -> Unit = {}): View
accordion(selected: Binding<Array<T>>, configure: AccordionBuilder<T>.() -> Unit = {}): View
tabs(selected: Binding<T?>, configure: TabsBuilder<T>.() -> Unit = {}): View
breadcrumb(configure: BreadcrumbBuilder.() -> Unit = {}): View
pagination(page: Binding<Long>, pageCount: Long, configure: PaginationBuilder.() -> Unit = {}): View
dialog(open: Binding<Boolean>, content: View, configure: DialogBuilder.() -> Unit = {}): View
popover(open: Binding<Boolean>, content: View, configure: PopoverBuilder.() -> Unit = {}): View
tooltip(trigger: View, content: View, configure: TooltipBuilder.() -> Unit = {}): View
menu(configure: MenuBuilder.() -> Unit): MenuContent
dropdownMenu(open: Binding<Boolean>, content: MenuContent, configure: DropdownMenuBuilder.() -> Unit = {}): View
contextMenu(content: View, menu: MenuContent, configure: ContextMenuBuilder.() -> Unit = {}): View
menubar(open: Binding<ViewKey?>, configure: MenubarBuilder.() -> Unit = {}): View
toaster(state: ToastState, configure: ToasterBuilder.() -> Unit = {}): View
calendar(selection: CalendarSelection, initialPage: LocalDate, configure: CalendarBuilder.() -> Unit = {}): View
calendar(value: Binding<LocalDate?>, initialPage: LocalDate, configure: CalendarBuilder.() -> Unit = {}): View
calendarMultiple(value: Binding<Array<LocalDate>>, initialPage: LocalDate, configure: CalendarBuilder.() -> Unit = {}): View
calendarRange(value: Binding<DateRange?>, initialPage: LocalDate, configure: CalendarBuilder.() -> Unit = {}): View
datePicker(value: Binding<LocalDate?>, initialPage: LocalDate, configure: DatePickerBuilder.() -> Unit = {}): View
dateRangePicker(value: Binding<DateRange?>, initialPage: LocalDate, configure: DatePickerBuilder.() -> Unit = {}): View
table(configure: TableBuilder.() -> Unit): View
dataTable<Row>(state: DataTableState<Row>, configure: DataTableBuilder.() -> Unit = {}): View
chart(model: ChartModel, configure: ChartBuilder.() -> Unit = {}): View
messageScroller(source: TranscriptSource, state: MessageScrollState, configure: MessageScrollerBuilder.() -> Unit = {}): View
bubble(content: View, configure: BubbleBuilder.() -> Unit = {}): View
message(content: View, configure: MessageBuilder.() -> Unit = {}): View
marker(content: View, configure: MarkerBuilder.() -> Unit = {}): View
attachment(title: String, configure: AttachmentBuilder.() -> Unit = {}): View
attachmentGroup(source: ItemSource, configure: AttachmentGroupBuilder.() -> Unit = {}): View
traceLine(title: String, configure: TraceLineBuilder.() -> Unit = {}): View
trace(title: String, content: View, configure: TraceBuilder.() -> Unit = {}): View
questionnaire(state: QuestionnaireState, onSubmit: (QuestionnaireResult) -> Unit, configure: QuestionnaireBuilder.() -> Unit = {}): View
```

这里 Button、Checkbox、Input 等沿用既有工厂；新增 builder 成员直接扩展原入口。Checkbox 的 Boolean／CheckState 重载仅做同一绑定的值映射，共用一个组件、一份 Press 和一条写入路径，不建立同步用的第二份 State。无参自有 Checkbox 继续使用既有 Boolean 默认入口，不增加另一条同样可无参调用的重载。

状态分工固定如下：

| 数据 | 归属与规则 |
| --- | --- |
| checked、selected、open、当前页、展开项、thumb 值 | 调用方的 Binding；事件读取／写入最新 Props，不缓存首次 binding |
| 正文、选区、composition、撤销历史 | 唯一的 TextEditorState；Input、Textarea、OTP、可编辑 Combobox 均显式接收 |
| hover、按下候选、活动候选项、拖动起点、弹层 Presence | 控件作用域的瞬态状态；不冒充已选择的业务值 |
| Toast 队列、表格查询、问卷进度、消息阅读策略 | 有具体职责的普通模型；简单 Boolean 控件不为统一外观另外造 State class |
| 行数据、消息内容、上传／请求／校验结果 | 应用模型；控件只消费结果和明确动作 |

简单自有状态入口只在有真实便利用途时提供，以 `initial...` 初始化一次；受控和自有模式用不同完整描述，不能同时出现 `value`／`defaultValue`／内部镜像值。构造不读写 Binding，不运行动作、不创建字体或 painter。State／模型均限 owner 线程；异步任务沿现有 executor 和窗口投递合同交付。

外部更新是正常状态变化，不回放用户通知。用户事件先计算候选、写 Binding，再按实际采纳的值通知；setter 未采纳时不伪造已改变外观。拖动的 `onValueCommit` 仅在正常完成时交付；取消有明确取消结果。关闭请求沿 Portal 的 `onCloseRequest`，最终关闭沿 Accepted 移除后的 `onClosed`，不把动画开始当作最终关闭。

预期的组合用法如下。这里的 FieldTarget、ButtonVariant、Dialog 及相关 builder 成员是本设计新增 API；应用启动与 ThemeSource 绑定仍沿现有入口：

```scoop
import scoop.ui.*
import scoop.ui.component.*
import scoop.ui.text.TextEditorState

class Profile: Component {
    private val open = state(false)
    private val name = TextEditorState()
    private val nameTarget = FieldTarget()

    public override fun render(): View {
        val body = column {
            this.fieldLabel("Name", this @Profile.nameTarget)
            this.input(this @Profile.name) {
                this.labelTarget = Some(this @Profile.nameTarget)
                this.placeholder = "Display name"
            }
            this.spacing = 8.0
        }
        return column {
            this.button("Edit profile", { this @Profile.open.value = true }) {
                this.variant = ButtonVariant.Outline
            }
            this.dialog(this @Profile.open.binding(), body) {
                this.title("Edit profile")
                this.description("Update the name shown in your profile.")
            }
        }
    }
}
```

编辑正文在 Profile 中持有，关闭／再次打开 Dialog 不丢失草稿；Dialog 按自身内容保留策略决定挂载生命周期。两个调用方共享业务 State 时也遵循相同规则，不靠 UI 构造器捕获第一次的值。

## 2. Theme 与样式

新增主题入口与三套现有主题一致：

```scoop
shadcnTheme(mode: ThemeMode = ThemeMode.Light, palette: ThemePalette? = None, configure: ShapeThemeBuilder.() -> Unit = {}): ShapeTheme
```

应用仍持有单一 `ThemeSource`，在实际 run／mount 入口绑定；切换只更新 `source.current.value`。控件保存来源并在 render 读取本轮主题，局部覆盖使用现有 StyleOverride／StyleValue；不在构造闭包中冻结解析后的颜色。不同窗口／子组合通过显式 theme 来源接入，不把短暂 Context 当作子树继承。

### 2.1 语义颜色的直接演进

现有 ThemePalette 不足以表达 shadcn 的 primary／secondary／accent、card／popover、input、sidebar 与 chart。它应演进为以下完整的类型化数据；四套主题及现有消费者同步迁移，不保留旧字段别名。

| 新语义组 | 对应 shadcn token | 现有调用迁移 |
| --- | --- | --- |
| background: ColorPair | background／foreground | canvas／text |
| card: ColorPair、popover: ColorPair | card／card-foreground、popover／popover-foreground | surface／elevated 配合各自前景色 |
| primary: ColorPair | primary／primary-foreground | 现有 accent／onAccent 表达的是强调操作，迁到 primary |
| secondary: ColorPair、muted: ColorPair | 对应两组背景／前景色 | secondaryText 迁到 muted.foreground；弱操作和弱背景分开 |
| accent: ColorPair | accent／accent-foreground | 新含义是候选／悬浮表面，不能误用旧的品牌强调色 |
| destructive: ColorPair | destructive 及控件所需配对前景色 | error 迁到 destructive 的对应颜色 |
| border、input、ring | border、input、ring | focus 迁到 ring；普通边框与输入边框不合并 |
| chart: ChartPalette | chart-1～chart-5 | 五个完整颜色槽，按系列顺序映射，显式系列颜色可覆盖 |
| sidebar: SidebarPalette | sidebar 的背景／前景、primary、accent、border、ring | 独立完整数据，不以普通 card 近似全部侧栏状态 |
| disabledText、shadow | 本地绘图需要的语义颜色 | 保留实际已有用途 |

ColorPair 是普通不可变的 background／foreground 值对；SidebarPalette、ChartPalette 也是完整值，不是字符串字典。新增字段由各主题显式给出完整结果，不以 None 加运行时猜测补齐。旧主题只做公共合同迁移和必要回归，不在本轮重做三套主题的全部美术设计。

共同的部件尺寸、文字角色和动画参数按真实使用扩充 ThemeTypography、部件 Options 与相应 metrics；不向 Theme 增加 64 个 `draw<Component>` 方法。Button／菜单项／输入等把变体映射为公共 Style、文字和尺寸覆盖，再使用同一 geometry／painter。Slider、Switch、Chart 等专用布局由自己的 Element 计算，通用表面、标记和轮廓仍复用现有公共能力。

### 2.2 视觉基线与覆盖顺序

一 CSS px 对应一 Scoop 逻辑单位；rem 以基线 16 单位换算，DPI 只在既有目标接入处作用一次。颜色按上游 OKLCH／alpha 转为明确的 graphics 颜色值，保留来源 token，不能凭近似截图手选一组灰色。

| 项目 | Base Nova 默认基线 |
| --- | --- |
| Button 高度 | Xs 24、Sm 28、Default 32、Lg 36；Icon 四尺寸对应同边长正方形 |
| 常规正文／控件文字 | 正文通常 14／20，操作文字 medium；特殊层级从实际 typography 定义取得 |
| 基准 radius | 10；sm／md／lg／xl 等按当前上游的倍率派生，不套旧版减 2／4 的公式 |
| 边框与焦点 | 常规边框 1；Base Nova 键盘焦点 ring 为 3，颜色透明度与 border 状态按来源保留 |
| 图标 | 默认 Lucide 风格及对应图标尺寸；方向性箭头按逻辑方向选取，其他图形不整体镜像 |
| Destructive | 当前 Nova Button 是带 tint 的破坏性表面，不能用旧版满底红按钮代替默认值 |

上述是预设值，不以固定像素覆盖调用方字体和实际父约束。字号／density 改变时，建议高度、padding、文字基线和命中区域共同重算。外框绘制与内容测量使用最终同一几何；阴影／滤镜不暗中扩大点击区。

样式解析顺序为：当前主题 → variant／size 与选择／展开／invalid 状态 → 明确的局部基本覆盖 → 当前适用的 InteractionStyles。disabled 时不叠加 hover／pressed；焦点指示最后绘制，disabled 不自动清除业务选择。视觉优先级在每个控件的 spec 中固定，不能在 painter 和 measure 各自解析一次不同结果。

图标使用 scoop.icons.lucide 的原始 SVG 与独立 Skia SVG 库，按 GUI 扩展设计收录实际使用和选定的常用图标并保存许可证。应用自定义图形可以使用 icon／svgView，或继续使用 View／借用 Path。SVG 支持边界见图形 SVG 规范，不扩展为完整浏览器 SVG。字体默认提供可替换的 sans／mono family fallback；视觉基准测试显式使用固定字体集合。

动画参数沿现有 Surface AnimationSpec，提供统一的完整／减少动态模式。减少动态时省略位移、pulse、shimmer，保留必要的状态变化；它是显式主题配置，本轮不声称已接入 OS 的 reduced-motion 设置。窗口状态与真实动画参与仍由既有 owner 管理。

## 3. 内容插槽、关联与触发器

Card／Dialog／Field／Message 等的 body 是必需 View，title、description、media、header、footer、actions 是有明确类型的可选插槽。标题可提供 String 便利成员，内部构建真实文本 View；不使用按字符串命名的 slot map。可选插槽为空是正常结构，不用空 Component 占位。

Dialog、菜单和折叠面板的激活触发器接收**非交互的内容 View**，自己创建一个 Press／焦点目标及需要的 LayoutAnchor。需要复用已存在的 Button 时，由该 Button 显式接收 anchor／FocusHandle，并在动作中写同一 open Binding；Popup 使用这个外部 anchor。不能克隆 View、递归找某个 Button 或合并其隐藏 Props。

Tooltip／HoverCard 的包装只建立无激活动作的区域、anchor 和 Hover，借现有 routeChildren／scope.activity 观察子内容的 hover／focus；可以直接包住已有 Button，Button 仍保有唯一 Press 和原动作。装饰包装不额外加入 Tab。纯图标需要键盘触发时，调用方明确给出可聚焦的内容；不能为了提示文字偷偷再包一层按钮。

Dialog、Collapsible 等 builder 的 `trigger(content) { ... }` 收集 TriggerSpec，由所属持久组件创建实际触发器；有程序化入口的根允许不提供 trigger。菜单行、TraceLine、BubbleContent、Item 等采用同样的原始内容加行为组合。链接由普通激活动作调用应用导航；库不自己打开 URL。

FieldTarget 是为 Label 关联新增的窄句柄：包含稳定的焦点目标关联和所属控件当前的标签激活动作，不暴露组件实例。输入控件的 `labelTarget` Props 接入它，`fieldLabel(text, target)` 使用同一目标。文本输入／Slider／Select 的标签请求聚焦；Checkbox／Radio／Switch 的标签执行与自身相同的一次选择动作并聚焦。未挂载、禁用、隐藏、域外和旧绑定均不得被标签激活；替换 Props 更新当前动作。它不成为通用“按名字调用控件”的接口。

Field 已实现：`field(control) { label("名称", target); description("说明"); errors = messages }` 固定保留控件槽，标题也可用无动作的 title。FieldOrientation.Vertical／Horizontal／Responsive 只改变实际测量与放置；Responsive 默认在内容宽度 448 处切换，按主题字号缩放。FieldControlPlacement.Start 配合 WithHeading 说明用于 Checkbox／Switch；requiredText 可本地化，invalid 和错误由业务明确传入，不生成另一份校验或禁用状态。FieldLabel 的 View 重载可包裹 choice card，内部控件消费动作后不会再触发外层标签。

`fieldGroup`、`fieldContent` 收集普通子 View；`fieldSet(content) { legend(...); description(...) }` 保留固定正文槽。fieldTitle／fieldDescription／fieldLegend／fieldError／fieldSeparator 都提供独立入口和 String／StyledText／View 内容；fieldError 过滤空字符串并按首次出现去重，多条使用项目符号，自定义内容优先。完整 Props、布局和生命周期合同见[组件规范第 23 节](../../specs/SCOOP-UI-COMPONENT-SPEC.md)。

ButtonGroup 和 InputGroup 不能通过检查不透明 View 来修改子组件样式：

- ButtonGroup 的 button／input／separator／text 成员收集明确条目，render 按位置生成各条目的边角与接缝。`item({ position -> ... })` 用 `GroupPosition` 明确配置实际控件的 group，plain `add(View)` 保留调用方已完成的外观；group 成员创建独立嵌套组。根 fonts／theme 为未明确配置的内置条目提供默认值。它不增加激活行为，焦点项最后绘制但不改变 Tab 顺序；现行合同见控件规范第 16 节。
- InputGroup 拥有一个外框和一个实际编辑宿主；input／textarea 槽采用共享文本控件的 `TextFieldChrome.Bare` 内容模式，addon 和独立按钮正常参与布局／路由。`inputGroup { input(editor); addon(InputGroupAlign.InlineEnd) { button("提交", onSubmit) } }` 必须提供且只提供一个编辑槽；四种 addon 位置、keyed 生命周期、统一错误／禁用外观及焦点规则见[组件规范第 22 节](../../specs/SCOOP-UI-COMPONENT-SPEC.md)。自定义 `control(view, focus)` 显式提供实际控件绑定的 FocusHandle；需要标签时由控件绑定 FieldTarget，不靠遍历后代查找编辑器。
- Item／Attachment 等“整行可打开，右侧又有按钮”的结构让行 Press 在 default 阶段处理；子动作消费激活，拖选／Drag 接管取消行点击。动作区不会因覆盖整行透明按钮而不可用。

Item 的 title／description、media／actions、header／footer 都可选；String、StyledText 和自定义 View 共用 PanelContent。`media(image)` 借用图片并创建 Cover 适配，Image／Icon 媒体各自有明确尺寸。窄宽时独立动作移到下一行，可选区域变化保留正文；onClick 有无变化才切换展示／动作子树。`itemGroup(ItemSize.Sm) { item { title("Title") }; itemSeparator() }` 收集普通子项，组尺寸为内置条目提供初始值。普通 ChildrenBuilder 用 `contentItem` 避免与 Flex 的 item 成员冲突。完整字段、尺寸、裁剪和输入合同见控件规范第 17 节。

## 4. 键盘、焦点与隐藏内容

公共焦点指示判定的数据来自同一焦点入口的 `FocusOrigin.Pointer／Keyboard／Programmatic` 来源：指针聚焦默认不显示 focus-visible ring，键盘导航和显式程序聚焦默认显示；文本输入按明确的输入控件策略显示。`FocusOptions.visibility` 使用 `FocusVisibility.Automatic／Always／Never` 显式覆盖。FocusHandle、roving 导航、延迟显露和 Portal 恢复保留同一来源语义；样式只消费 `focusVisible`，不保存自己的最后输入设备。仅指示变化不重建实际焦点或 IME 会话。

候选活动项、真实焦点、已提交选择三者分开：

| 控件 | 焦点／按键合同 |
| --- | --- |
| RadioGroup | 一个 roving 停靠点；方向键移动并选择；Space 选择，disabled 项跳过 |
| ToggleGroup | 一个 roving 停靠点；方向键只移动；Space／Enter 切换，单选允许取消 |
| Tabs | 默认 Auto，方向键移动并选择；Manual 只移动，Space／Enter 提交；复杂／有延迟面板可选 Manual |
| Accordion | header 焦点导航与展开分开；方向／Home／End 导航，Space／Enter 切换 |
| 菜单／Select | roving 真实焦点；typeahead 不创建输入模型；Enter／Space 执行动作或提交选择 |
| Combobox／Command | 焦点始终留在输入；ActiveItems 处理 Up／Down／Home／End，Enter 提交当前候选；composition 活跃时先交给 IME |
| Slider／Resizable／Carousel | 主轴方向键、Home／End 和规定的 Page 操作；垂直轴方向明确；不会消费文本子控件已有默认动作 |

快捷键统一使用 window 的 ShortcutChord，显示与匹配共用同一值，Primary 不写死为 Command 或 Control。Escape 交给最内层可处理者；文本 composition 活跃时先结束组合，本次按键不继续关闭整个 Dialog。禁止从原始 key event 合成输入文字。

折叠内容使用 `ContentRetention.Dispose／KeepMounted`：默认关闭完成后卸载；KeepMounted 保留同一个子树和状态，但不布局呈现、不接收输入、不参加 Tab。两种模式在开始关闭时都立即撤销内部激活、焦点／IME 和可见动画资格。再次打开按正常 Accepted 几何恢复。保留挂载不等于让不可见 Spinner 一直占用帧。

Collapsible 的 `trigger(String／StyledText／View) { ... }` 构造一份 TriggerSpec，统一由 Button 处理激活、焦点和取消。默认 200ms 高度过渡由 ThemeMotion 解析；关闭途中重开保留当前实例和进度，Reduced 热切换立即收束。Accordion 的 `item(Choice(key, value, label), content) { ... }` 复用 Collapsible，提供 Default 分隔线／Card 外框、单选 `allowCollapse` 和多选；缺失外部值不被清洗。header 逐个参与 Tab，方向键只移动焦点。完整字段、错误和生命周期合同见 UI Component 规范 §24。

Tabs 已实现：`tabs(selected) { item(Choice(key, value, label), content) }` 使用相同的选择值与稳定 key，提供 Default／Line、横纵布局、Auto／Manual、逐项 focus／trigger／retention 和样式。header 为单一 roving Tab 入口；面板的父级与内容槽保持稳定，横纵、主题、变体及 keyed 重排不重建正文。KeepMounted 的非活动面板跳过布局、输入与帧请求，继续接收 Props 更新；Dispose 在切换时卸载。拒绝 setter、None、未知或禁用外部值不会被清洗，通知传入实际采纳值。完整合同见 UI Component 规范 §25。

Breadcrumb 已实现：`breadcrumb { item("Home", navigate); current("Page") }` 使用普通链接动作、当前项、ellipsis 与 custom 槽；可替换分隔符、限制长项宽度，并按逻辑方向换行。custom 可接菜单触发器，内部启用状态由调用方配置。Pagination 已实现：`pagination(page, pageCount)` 自动生成首尾、邻近页及省略号，也可用 item／ellipsis 显式排列。compact、本地化边缘文字、页码内容和焦点均可配置；页码 Long 从 1 开始，外部越界值不被修正，控件不读取业务数据。完整合同见 UI Component 规范 §26–27。

## 5. 弹层合同

把 Portal 的焦点会话与指针屏障分开，采用完整的 `OverlayMode.NonModal／FocusContained／Modal`。三种模式共享同一打开／退出／移除流程；初始／恢复焦点已迁入独立的 OverlayFocusOptions，旧 ModalOptions 入口移除。Surface 的 InputBoundaryMode.AllInput／FocusOnly 共用边界登记，分别控制全部输入或仅焦点；只约束焦点时背景指针路径不改变。

| 模式 | 焦点与背景输入 |
| --- | --- |
| NonModal | 无全窗屏障；可明确初始聚焦和关闭恢复；Tab 按普通作用域离开 |
| FocusContained | 同窗口焦点被约束在层内并循环 Tab；背景 pointer／wheel 仍可执行，背景默认聚焦不突破当前约束 |
| Modal | 焦点约束加既有 InputBoundary；背景不能接收本窗口输入 |

OverlayFocusOptions 可用 restoreTarget 指定关闭时优先恢复的目标，不可用时继续原保存目标的退路；Menubar 用它返回当前菜单入口。非模态层也使用现有 focusRevision 的保存／恢复条件；新的显式焦点意图优先，不能在 Escape 或外部点击后抢回刚刚取得的新焦点。FocusContained 只是焦点约束，不伪造一个会吞掉 pointer 的模态边界。嵌套关闭按从内到外收尾；窗口失活不强行激活 OS 窗口。

| 家族 | 默认关闭／焦点策略 |
| --- | --- |
| Tooltip | 不取焦点；hover／focus 丢失或 Escape 关闭，不把提示内容加入 Tab |
| HoverCard | 非模态；hover corridor 保持；点击进入内容后的焦点按普通非模态规则处理 |
| Popover | 非模态；可聚焦内容，Escape／外部按下请求关闭；外部继续处理时沿 Surface 已冻结目标，不重新命中 |
| Dialog／Sheet／Drawer | 默认 Modal；Escape／外部按下请求关闭，外部按下消费；有明确的 onCloseRequest 业务 veto |
| AlertDialog | 默认 Modal；外部按下忽略；Escape 等价取消；默认初始焦点落在取消项，确认动作不强制立即关闭 |
| Menu／Select | 采用明确的模态／非模态配置；默认键盘进入候选列表，关闭恢复 trigger；动作选中与退出逻辑分开 |

Drawer 复用同一个 Portal，增加实际布局得到的拖动位置与 snap。Sheet 的侧边位移不等于 Drawer：后者有拖动阈值、释放速度、吸附、滚动接管与取消回弹。snap 使用明确的 `Fraction`／`Length` 值，不用一个 Double 同时猜比例和像素，更不解析 CSS 长度字符串。

Select 的选中项对齐采用公共内容锚点：Popup 根布局在测量中提交选中行的局部矩形，Portal 按该矩形与外部 LayoutAnchor 的目标位置求平移，之后统一执行视口约束／碰撞。普通 popup 模式仍沿 Anchored。选中项可能虚拟化时只按需实现该项及可见范围，准备完成后再开放输入；没有选中项或该项不可用时使用普通侧边定位。两条定位方式共用最终 Popup 几何，不在 Select 里保存第二份窗口坐标或访问 UI internal 节点。实际协议为 `LayoutMetrics.overlayAnchor: Rect?` 和 `OverlayPlacement.ContentAligned`；改变局部坐标的容器显式转换它。Select 在首次 Accepted 后保留打开时的局部滚动参考，手动滚动不带动面板位置；当前有限候选使用普通 ScrollViewport。

关闭中复用 Presence：立即取消内部输入，保留绘图资源，Modal／FocusContained 的相应约束保留到成功移除；中途重开从当前进度返回。首次焦点、锚点、碰撞、拖动命中和最终恢复都不能先于成功场景。此处的 Backdrop 使用颜色和透明度。

Popover 首次交付提供 `popover(open.binding(), content) { trigger("Open"); title("Details") }` 与对应 Props／Component。trigger 是普通 Button，或省略并提供公共 LayoutAnchor；mode 可选择全部三种模式，focus 独立配置。默认 Escape／外部关闭、包含 trigger 的内部判断、业务 veto、受控绑定和真实值通知沿 Portal；内容可组合编辑器、表单与嵌套 Popover。默认宽 288、padding／spacing 10、corner 8、100ms 淡入缩放和定位方向位移，随字体、主题和 Reduced Motion 调整。详细合同见组件规范 §28。

Tooltip／HoverCard 已提供 `tooltip(trigger, "Hint")`、StyledText／View 提示正文，以及 `hoverCard(trigger, content)`。包装复用已有触发器，不增加 Press；可选 open Binding 直接驱动呈现，省略时使用局部短期状态。Tooltip 的正文不参与输入，HoverCard 正文可选择文字或操作控件；两者悬浮打开都不取走焦点。Escape 关闭后保持关闭到本次 hover／focus 离开，现有 Hover 继续承担延迟与有限跨间隙通路。`arrow = Some(PopupArrow())` 同时适用于 Popover／HoverCard，Tooltip 默认启用；箭头随定位翻转、RTL、主题和动画更新。详细字段见控件规范 §29–30。

## 6. OTP 与消息列表所需的局部适配

OTP 的专用槽布局属于 component，但编辑命中、光标／选择、视觉导航与原生 caret 快照必须消费同一份排版结果。TextEditHost.measure(constraints, cells: TextEditCells? = None) 接入实际布局，借用的 TextEditLayout 默认适配现有 TextLayout，cells 模式提供固定槽。TextEditCells 只包含 count、cellSize、gaps 和明确方向；组件把分组和分隔内容测量成这些几何输入。几何以同一 TextDisplay、版本、约束和方向构造，提供完整的 caret、selection、hit-test 与导航结果；保留到 Accepted 后再替换输入使用结果。正文事务、过滤、撤销、IME／clipboard 继续由原宿主执行。

这只服务已有段落和 OTP 两个实际布局，不公开 renderer 工厂、编辑插件链或第二个文本事件入口。槽间隙映射到最近合法插入点，空槽映射到当前正文末端，不能出现不存在的 UTF-8 位置；组成分隔符不进入正文或复制文本。隐藏一个真正输入框再画一排无法对应 caret 的假输入框，不满足交付条件。

VirtualList 增加沿逻辑主轴的显式末端留白，并为按 key 对齐提供定位 margin；它们是普通长度参数，参与同一 content extent、滚动范围与最终定位。留白不是伪造的消息，不占数据 key、不计入可见条目。MessageScroller 用它实现回合顶部定位和 previous-item peek；具体跟随、保持与跳转状态仍留在 MessageScrollState，见 [MODELS.md](MODELS.md)。

Sidebar 的宽／窄宿主改变、Tabs 的 Dispose 模式等遵守既有挂载规则。同 key／同父级／同类型的更新保留状态；跨父级或不同组件类型不承诺保存私有 State。需要跨这些切换保留的正文、选择和问卷结果显式提升到外部模型，不借任务之机增加任意子树迁移协议。


### P2a 已实现入口

三态 Checkbox 及 Switch／Toggle 的实际合同见[组件规范第 5、18 节](../../specs/SCOOP-UI-COMPONENT-SPEC.md)。CheckboxProps.checked 为 Binding<CheckState>，Boolean 工厂只做同一绑定的值映射。`switchControl(checked)` 支持 Default／Sm、track／thumb 样式、命中扩展量、invalid、FieldTarget 和 FocusOptions。`toggle(content, pressed)` 有 String／StyledText／View／解析后内容四种入口，支持 Default／Outline、Sm／Default／Lg，复用 ButtonStyle 与 ActionContentStyle；业务 pressed 与临时 Press 状态独立。两者均通过当前 Binding 写入，不增加独立状态容器。

### P2b 已实现入口

`inputOtp(state, length)`、InputOtpProps 和 ChildrenBuilder.inputOtp 共享一个编辑宿主。group／slot／separator、Digits／Alphanumeric／Custom 策略、InputOtpStyle、onEdited／onComplete 的完整合同见[组件规范第 19 节](../../specs/SCOOP-UI-COMPONENT-SPEC.md)。完成通知使用 TextEditHost.onCommitted；不从 render 推断完成，也不在回调里进行字符过滤。


## P3a：Direction 与 Scroll Area

Direction 沿用 `scoop.ui.direction(content, value, key)` 和 ChildrenBuilder.direction；局部覆盖、逻辑边、文本默认方向与键盘导航使用同一个继承值，热切换保留实例、编辑状态和焦点，不镜像绘图或反转数据。

ScrollArea 沿用单一 ScrollState／ScrollViewport，增加 `style: StyleOverride`（默认空）和 `focusOutline: OutlineStyle?`（默认 None）。视口可配置圆角、边框、背景和效果，装饰不增加布局内边距，圆角裁剪同时影响绘制和命中；焦点环使用主题和 FocusVisibility。竖条在逻辑 End，双轴条在同一角落让位，方向变化不隐式更改物理滚动位置。普通滚动区始终挂载显式内容；大数据列表继续使用 VirtualList。


P4 模态家族使用 `dialog(open, content)`、`alertDialog(open, content)`、`sheet(open, content)`。标题／说明／header／footer 和 trigger／close 都有类型化槽；DialogFooter 组合普通按钮并在窄宽反向纵排。AlertDialog 默认聚焦取消，action 保留应用动作与关闭决定；Sheet 的 Start／End 随 RTL 解析。滚动正文显式选择 scrollable，可借用 ScrollState，header／footer 保持固定。尺寸、样式和焦点细则见组件规范 §31–32。

P5 菜单家族共用 `MenuContent`／`MenuEntry` 和 `MenuOptions`。`menu { item(key, label, action); checkboxItem(key, label, checked); radioItem(key, label, value, selected); submenu(key, label, content); label(key, text); separator(key) }` 产生有序快照；显式 key 同级唯一，显示文字允许重复。菜单条目接收非交互的 content／icon，自己创建唯一的 Button，`shortcut` 只显示平台标签。单选构建器保留 `T: Equals<T>` 的领域值及 Binding，不以显示文字或 Any 代替。

DropdownMenu 支持内置 trigger 或外部 anchor，group 可接入 ButtonGroup；ContextMenu 包装现有内容，通过右键、Menu 或 Shift+F10 打开，保留原内容的主动作；Menubar 以 `menu(key, trigger, content)` 组合多根菜单和横向 roving 导航。共同默认 NonModal、192 宽、700ms Unicode casefold typeahead，支持 OverlayHandle、关闭 veto、拒绝绑定、悬浮子菜单及 RTL。悬浮展开使用 `OverlayFocusOptions(autoFocus=false)` 保留关闭恢复，键盘展开正常进入首项。Tab 在整条菜单链实际关闭并恢复入口后，调用 `ComponentScope.moveFocus(reverse)` 继续原有焦点导航；退出重开撤销旧的续行意图。完整合同见组件规范 §33。


## P5b：Select

`select(value.binding(), choices)` 与 `select(value.binding()) { group(key, "Group") { item(choice) }; separator(key) }` 共用 SelectProps／Select，值类型要求 Equals，选择为 T?。可配置 open Binding、Default／Sm、ItemAligned／Popup、宽度与最大高度、scrollButtons、借用 ScrollState、trigger／popup 样式、字体与主题、Label 关联、真实焦点／模态策略、typeahead 和回调。未知选择保持原值并显示 unavailableText；选择提交只报告 setter 实际采纳的变化。valueContent 接收 SelectValue<T>，候选的 content／icon 为非交互展示插槽。ButtonGroup.item 可将 GroupPosition 直接交给 Select.group，连接表面和焦点环沿 Button 路径。完整合同见[组件规范第 34 节](../../specs/SCOOP-UI-COMPONENT-SPEC.md)。

## P5c：Command

`command(commandItems { group(ViewKey.Text("actions"), "Actions") { item(ViewKey.Text("save"), "Save", onSave) } }, query)` 使用调用方的 TextEditorState 和显式条目 key。CommandBuilder 继承完整 InputBuilder，另有 active／filter／autoHighlight／loop、width／maxHeight、empty、图标、scroll／listHandle、panelStyle 和 onSelect。item 的 content／icon 非交互，快捷键标签使用 ShortcutChord；动作只在选择时调用，不注册全局命令。

Ranked 按 cmdk 评分排序，Custom 可替换评分，Provided 原样消费 CommandSource 的候选和顺序。CommandSource 只供元数据，VirtualList 按需建立行；query 使用只读 TextEditorState.committedText，活动 key 通过 ActiveItems 导航和 scrollToItem 显露。没有候选的 Enter 不提交，composition 活跃时保留已提交查询的候选并先交 IME。Dialog 直接组合 `dialog(open, command(source, query) { focus = FocusOptions(Some(editorFocus)) }) { focus { initialFocus = Some(editorFocus) } }`，调用方在 onSelect 中决定是否关闭。详细合同见控件规范第 35 节。

## P5d：Combobox

`combobox(value, choices, query) { ... }` 为 `Binding<T?>` 和 `Binding<Array<T>>` 提供单／多选重载，`T: Equals<T>`；choices 接受 `ChoiceSource<T>` 或 `Array<Choice<T>>`，`choiceItems<T> { item(choice) { ... }; group(key, title) { ... }; separator(key) }` 构造分组快照。ChoiceSource 的 count 包括装饰行，choiceCount 只计选项，另提供 entryAt／indexOfKey／indexOfValue；Provided 模式不枚举全部来源来过滤，虚拟列表只创建需要的行。

ComboboxBuilder 继承 InputBuilder；open、active、已选值与 TextEditorState 彼此独立。Contains 默认按 Unicode case-fold 后的 label／keywords 包含匹配，Custom 可替换，Provided 保留来源。customChoice 可返回一个新领域选项，valueText 负责不在当前来源中的选值显示；拒绝写入不会清 query 或关闭。autoHighlight 默认 false，clearQueryOnSelect 默认 true，closeOnSelect 默认单选 true／多选 false。Inline 使用含搜索、展开／清空与 chips 的 InputGroup；Popup 由按钮打开弹窗内输入。输入法、候选键、chip 删除与方向导航、Tab／Escape 及关闭恢复使用共享编辑／Portal 合同，详见 component spec 第 36 节。

## P5e：NavigationMenu

`navigationMenu(Some(open.binding())) { item(key, "Guides", content); link(key, "Home", navigate) }` 使用唯一面板 key；省略 open 时由本挂载持有开关。Panel 的内容是普通 View，配置 width／initialFocus／panelStyle 和 PopupTriggerBuilder 的入口外观；Link 保留独立的 active 页面状态。`navigationMenuLink(textOrView, navigate)` 可在内容中组合标题、说明或图标，应用负责实际导航及正文链接的关闭选择。稳定 key、拒绝 Binding、禁用和未知 key 均沿用通常的受控合同。

根提供 orientation、viewport、alignment、enabled／loop、hover、gap／viewportPadding、fonts／theme、style／popupStyle、transition 和开关／关闭通知。viewport=true 以整个入口列表为锚点，false 以当前触发器为锚点；横向下方、纵向逻辑末端。一级入口保留普通 Tab 和主轴方向导航，朝面板的方向键进入初始内容；悬浮不取焦点，内容中的编辑和 Tab 顺序保持原行为。Hover 共用延迟与有限走廊，Portal 负责定位、关闭拒绝和恢复；不同面板切换时立即移除旧面板，关闭时保留退出动画。详细合同见 component spec 第 37 节。

## P6a：Resizable

`resizable(sizes.binding()) { panel(ViewKey.Text("sidebar"), content) { minimum = 120.0; collapsible = true }; panel(ViewKey.Text("main"), main); handle(ViewKey.Text("sidebar")) { withHandle = Some(true) } }` 使用受控 `Array<ResizableSize>`，每项包含稳定 key、fraction 与 collapsed。面板自动配备相邻把手，可定制 FocusOptions、enabled 与局部 style；根提供横／纵、主轴长度、键盘步长、阈值、主题、裁剪及实际变化／提交／取消通知。

min／max／collapsedSize 是逻辑长度；展开比例按剩余空间分配，折叠项保留恢复比例。窗口变化只排版，相邻拖动保留总长；取消不覆盖外部新状态。正文保持挂载并按面板裁剪，根默认允许尺寸不足产生的明确 overflow。Tab、方向键、Home／End、Page 与 Enter／Escape 只作用于把手。详细合同见组件规范第 38 节。


## P6b：Carousel

`carousel(source) { selected = Some(index.binding()); itemSize = { _ -> CarouselItemSize.Fraction(0.5) }; loop = true }` 消费已有 ItemSource；`carousel { item(key, content) { size = CarouselItemSize.Content } }` 构造有限快照。根提供 viewport、previous／next、受控索引／选择通知、横纵、间距、拖动／吸附、显式自动播放、局部样式与主题。CarouselHandle 提供当前选择、方向可用性和定位命令。循环保留唯一内容实例，尺寸不足自动采用普通吸附；拖动取消不提交选择，文本子控件保持自己的按键行为。详见组件规范第 39 节。

## P6c：Drawer

`drawer(open.binding(), content) { side = SheetSide.Bottom; swipeHandle { visible = true }; snapPoints = [DrawerSnapPoint.Length(240.0), DrawerSnapPoint.Fraction(1.0)] }` 共用 ModalOptions 的标题、描述、头尾、滚动、焦点与关闭回调。垂直吸附以实际面板高度计算，`snap` 可受控，默认在本挂载保存索引；`DrawerHandle.snapTo`、键盘和拖动均只通知实际采纳的变化。Start／End 随 RTL 解析，水平 Drawer 不接受垂直 snapPoints。

根提供 mode、width／height、viewportGap、viewportStyle、swipeToClose、dragThreshold、projectionSeconds、swipeHandle、controller、parent 与拖动取消通知。把手独立聚焦，支持主轴方向键及 Home／End；正文保留自身编辑按键，滚动未到相应边缘时不接管拖动。`parent = Some(parentController)` 协调同窗口嵌套外观，实际焦点层级仍由嵌套 Portal 负责。关闭 veto、拒绝绑定和手势取消回到当前吸附位置；默认进入／退出动画及嵌套缩放遵守 Reduced Motion，详见组件规范第 40 节。


## P6d：Sidebar

`sidebar(open.binding(), { shown -> navigation(shown.collapsed) }) { header(headerView); footer(accountView); inset(workspaceView) }` 组合导航与相邻主内容，提供 Sidebar／Floating／Inset、Start／End 和 Offcanvas／Icon／None。默认 Auto 按父级可用宽度在内联导航与普通 Drawer 之间切换，可显式指定 Desktop／Mobile；主内容保持同一槽位，导航跨宿主按普通挂载规则重建，业务编辑状态由外部模型保存。

`sidebarGroup(content)`、`sidebarMenu { item(key, label, onClick) { icon(view); badge(view); action(view); submenu(open, view) } }` 提供分组、稳定 key、active／disabled、尺寸、独立动作和可折叠子菜单。icon／badge 的 ActionContentStyle 回调提供当前前景色与交互状态，`sidebarMenuBadge` 可用 color 接收该颜色；部件显式接收 collapsed；`sidebarMenuSkeleton` 使用明确 textFraction，`sidebarInput` 提供侧栏输入外观，`sidebarTrigger` 是受控普通按钮。rail 点击和作用域内默认 Primary+B 切换同一开关，窄布局关闭请求复用 Drawer 的焦点恢复／veto。公共 ModalOptions 新增 contentPadding=16，Sidebar 使用零弹层 padding 并由各内容部件保留焦点环留白。详细合同见组件规范第 41 节。

## P6e：Toast

`ToastState.show(title) { kind = ToastKind.Success; description("Saved"); action("Undo", undo) }` 返回 ToastId；`update(id, title) { ... }` 替换同一条内容并重置时长，`dismiss(id)` 关闭。String／StyledText／View 标题与说明、ToastProps、ToastAction 和 ToastDismiss 均为显式类型；关闭中的 id 拒绝迟到结果，onClosed 只通知一次。

`toaster(state) { position = ToastPosition.BottomEnd; visibleCount = 3L }` 是每窗口显式宿主，支持六位置、每位置队列、OldestFirst／NewestFirst、展开／叠放、宽度与间距、字体／主题／样式。每宿主共用一个最早 deadline，悬浮、焦点、失活、隐藏及禁用保存剩余时长，排队不计时；Loading 默认持续。动作、局部 Escape、滑动取消与关闭复用现有输入、Presence 和非模态焦点会话。卸载保留未关闭记录与剩余时间，解绑并释放挂载资源。


## P7a：Calendar／DatePicker

`calendar(selected.binding(), initialPage)`、`calendarMultiple` 和 `calendarRange` 共享 CalendarSelection／CalendarValue、CalendarRules 和 CalendarOptions；ChildrenBuilder 提供同名真实成员。规则控制 required、数量、夜数、日期边界及范围内部禁用日。CalendarLocale 显式提供周起点、月份全名／简称、星期文字、周编号规则和格式；默认 GregorianCalendarPages，也可用 CalendarPageSource 给出真实日期、页导航和月／年选项。多月窄宽纵排，cellSize 之外保留实际 focusOutset；header、monthGrid、day、weekNumber、footer 支持组合，day 内容保留原按钮行为。CalendarHandle 提供 showDate／focusDate／focusFirst／cancelRange，聚焦在有效 Accepted 场景后执行。

`datePicker(selected.binding(), initialPage)` 和 `dateRangePicker` 组合按钮／输入、Popover 与同一 Calendar。提供 DatePickerDraft 后使用其唯一 TextEditorState，Enter 提交严格 ISO 日期或 `start .. end` 范围；commitOnBlur 可选，错误保留草稿。自定义 parser 接收原文、referenceDate 与 locale，只在提交时运行；外部日期变化不覆盖聚焦或组合输入中的草稿。presets 使用明确 CalendarValue，时间由独立 LocalTime 输入组合；DatePickerHandle 提供 commit／reset／openCalendar／closeCalendar。受控 open、关闭 veto、readonly、FieldTarget、主题和字体沿既有组件合同。详细规则见组件规范第 43–44 节。

## P7b：Table／DataTable

`table { header { row { head("Invoice") } }; body { row(key) { cell(value) } }; footer { row { cell("Total") } }; caption("Recent invoices") }` 是有限呈现入口。head／cell／caption 接收 String、StyledText 或 View，cell 提供 span、逻辑 alignment 和 key；各行覆盖同一列数。columns 使用 TableColumnSize 的 Fixed／Auto／Fraction、minimum／maximum 和显式 samples；省略时推导等比例列。Auto 只测表头和这些样本文字。表格与 DataTable 共用列宽、横向滚动和行外观，字体与主题来自根或显式覆盖。

`DataTableState<Row>(TableData.Local(source), columns)` 持有查询、选择和列配置；`TableRows` 从带显式 ViewKey 的 TableRecord 数组构造，其他来源实现 TableSource 的 count／keyAt／indexOfKey／rowAt。TableColumn 接收 id、header、类型化 cell、size、alignment、compare／filter，以及 remoteSort／hideable／resizable。Local 用标准库稳定多列排序并复用分页结果；Provided(source, totalRows) 直接呈现调用方的当前页。setQuery／toggleSort／setFilter／setPage／setPageSize 和 replaceData 是应用动作，成功改变查询后交付 onQueryChange；render 不回写模型。

`dataTable(model)` 默认有当前页选择列、排序表头、列显隐菜单、页码和页大小控制，bodyHeight=320、itemExtent=Variable(48)。selection／pagination／columnMenu 可关闭，additiveSort 控制排序按钮是否保留其他排序列；toolbar、footer、empty 接收实际内容。筛选输入使用自己的 TextEditorState，在编辑提交后调用 setFilter。horizontal／vertical 是独立 ScrollState，handle 使用原 VirtualListHandle。列宽拖动与逻辑箭头键调用 resizeColumn，Home 恢复声明宽度；输入、菜单和行操作保留普通行为。选择只作用于本页可选行并保留其他页的 key，至少保留一个可见数据列。完整规则见组件规范第 45 节。

## P7c：Chart

`ChartModel(ChartData(datums, series))` 是应用持有的数据与显隐模型，`chart(model) { ... }` 及 ChildrenBuilder.chart 创建相同控件。ChartDatum 使用 ChartDatumKey、label、可选数值 x 和极坐标扇区颜色；ChartSeries 使用 ChartSeriesKey、label、与 datum 等长的 `Array<Double?>`、可选颜色／图标／Cartesian mark。缺值使用 None。replaceData 保留持续存在的系列 key 的配色及显隐，showSeries 显式切换可见性；显示文字不充当身份。

kind 提供 Area／Bar／Line／Pie／Radar／Radial。Cartesian 的 curve 为 Linear／Step／Monotone，stack 为 None／Stacked／Normalized，orientation 控制横纵，connectMissing 明确连接缺口；各系列的 mark 可将 Bar 与 Line 等组合。xAxis／yAxis 使用 ChartAxis，包含 Category／Linear、Auto／Fixed domain、includeZero、nice、tickCount、shown／grid 和 formatter。pointRadius、barRadius、barGap 及 labels 控制有限的绘图外观。Pie 的 innerRadius 形成 Donut，startAngle／endAngle 控制弧度起止；Radial 共用角度及内半径，Radar 使用 datum 分类极轴。center 接收内孔中的普通 View。

active 可接 `Binding<ChartSelection?>`，省略时由组件持有。鼠标和方向键选择同一份 Accepted 几何中的项；Home／End 定位边界，Escape 关闭提示。tooltip／legend 可关闭，ChartTooltipOptions 配置 formatter／labelFormatter、hideLabel／hideIndicator 及 Dot／Line／Dashed；tooltipContent 返回普通 View。ChartLegendOptions 配置标签 formatter 和 hideIcon，图例按钮直接切换对应系列。width／height 可显式给出，默认图面比例 16∶9；focus／enabled／fonts／theme 沿已有组件协议。完整数据、尺度与停帧规则见组件规范第 46 节。


## P8a：MessageScroller

`TranscriptSource : ItemSource` 增加 `anchorAtOrBefore(index)`；`TranscriptList(Array<TranscriptItem>)` 建立稳定 key 与回合索引，content 为按需构造 View 的函数。`transcript { item(key, scrollAnchor) { ... } }` 收集同一类型的数据。`messageScroller(source, MessageScrollState) { ... }` 使用已有 VirtualList，spacing、itemExtent、宽高、overscan、scrollbar、focus、enabled、theme、placeholder 与 controls 均可配置。

MessageScrollState 的 options 使用 MessageScrollOptions，默认值与 [模型设计](MODELS.md)一致。应用通过 beginTurn、hold、scrollToMessage、scrollToStart、scrollToEnd、restore 和 reset 表达意图；reading、visibleKeys、currentAnchor、atStart／atEnd 为已呈现事实。messageScrollButton 提供 Start／End 的常用跳转，或由应用传入自定义 controls。用 `messageScrollButton(state, "回到最新")` 或 `messageScrollButton(state, "回到开头", MessageScrollDirection.Start)` 指定本地化文字。VirtualList.endPadding 使用 Fixed(length) 或 FillViewport，后者在测量中补足当前阅读／Start 定位到视口末端的空间；scrollToItem 的 margin／previousItemPeek 服务实际定位，完整行为见组件规范第 6.3、47 节。

## P8b：会话展示组件

`bubble` 接收 String、StyledText、View 或 ActionContentStyle 工厂。variant 提供 Default／Secondary／Muted／Tinted／Outline／Ghost／Destructive，align 使用逻辑 Start／End；maxWidthFraction 可覆盖普通 80%／Ghost 100% 的限宽。`reactions(content, side, align)` 配置 Top／Bottom 反应区，actions 放在其下方。onClick 可动态增删，正文仍保留同一挂载；enabled 同时控制表面及内部输入，focus／focusOutline／fonts／theme／style 沿既有协议。外伸反应区和实际焦点环均计入测量范围。

`message(content)` 组合 avatar、header、正文、footer 和 reserveAvatar；正文另有 `(MessageAlignment) -> View` 重载，用于明确向 Bubble 传递对齐。header／footer 支持文字、富文本或普通 View，captionInset 默认 12，头像对齐正文底边。`bubbleGroup`／`messageGroup`／`traceGroup` 复用 Column，默认间距 8。`marker` 接收与 Bubble 相同的内容形状，variant 为 Default／Border／Separator，可选 icon、loading、shimmer 与 onClick；纯展示行不占 Tab。

`attachment(title)` 的标题支持 String／StyledText／View，description 接收文字或 View，content 和 actions 接收普通 View。state 为 Idle／Uploading／Processing／Error／Done；size 为 Default／Sm／Xs，orientation 为 Horizontal／Vertical。`image(image, naturalSize)` 借用应用持有的 GraphicsImage，`icon(content)` 显式替换媒体。整卡 onClick 与子动作分别激活，卡片不持有上传任务。`attachmentGroup { item(key, content); attachment(key, title) { ... } }` 与外部 ItemSource 重载提供同一横向 Carousel；length／spacing／enabled／handle／focus／fade／theme 可配置，使用真实测量吸附、键盘、拖动和横向滚轮，竖向滚轮留给外层。

`traceLine` 是可选动作的状态行，status 为 Complete／Running／Error／Pending；icon、description、shimmer、focus、enabled 和样式均可覆盖。`trace(title, content)` 组合状态行和 Collapsible，open 缺省时 Running 自动展开一次用户选择之前的状态，手动选择后保持；外部 Binding 拒绝请求时 onOpenChange 不报告成功变化。onClick 在触发器请求切换后执行。retention 默认 KeepMounted，嵌套步骤独立保存展开选择与编辑状态。运行指示和 shimmer 使用作用域动画，隐藏、减少动态、停止及卸载结束其自发帧需求。完整规则见组件规范第 48～50 节。


## P8c：Questionnaire

`QuestionnaireState(questions, initial)` 按 QuestionKey 持有单选／多选／freeform 定义、回答及活动题。QuestionChoiceKey 与题目 key 分开，QuestionFreeform 为一题保留唯一 TextEditorState。select／selectText／textEdited、previous／next／skip／activate、submit／setErrors 是应用动作；progress 只统计 enabled 题目。QuestionAnswer 的 Choice／Text 和 QuestionnaireAnswer 的 Unanswered／Skipped／Single／Multiple 保留结果类型，submit 校验后才返回 QuestionnaireResult。

`snapshot()` 保存每题选择、未选文字草稿、题型、Skip 与活动 key；`restore(snapshot)` 先校验再应用并替换 reset 基线，`reset()` 按当前定义恢复匹配草稿。`replaceQuestions` 保留稳定 key 下的编辑器和同题型选择，条件题停用保留草稿，删除或停用固定选项会移除其选择。编辑器程序更新后可调用 textEdited 清除当前题错误；业务条件与异步结果由调用方在事件回调中更新。

`questionnaire(state, onSubmit) { ... }` 与 ChildrenBuilder 的同名成员共享 QuestionnaireProps。enabled／busy／continueEnabled 控制交互，autoFocus 默认 false；inputFocus、choiceFocus、focusOutline 提供既有焦点配置。shortcuts 提供固定选项的数字／字母选择，Primary+Enter 校验并继续，输入法组合不触发二次动作。strings 为 QuestionnaireStrings，题目文字来自定义；part 接收 QuestionnairePart 和默认 View，可包装或替换 Item／Title／Description／Choice／Choices／Input／Error／Progress／Actions。fonts／theme／style 沿原有接口，完整规则见组件规范第 51 节。
