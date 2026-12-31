# Scoop 基础控件库规范

## Web 画布目标

Web 组件沿用既有布局、绘制、状态和交互实现。窗口和输入合同见[窗口规范](SCOOP-WINDOW-SPEC.md)、[输入用途](SCOOP-WINDOW-TEXT-INPUT-PURPOSE-SPEC.md)和[辅助功能](SCOOP-UI-ACCESSIBILITY-SPEC.md)。应用显式部署字体。图标与样式均经普通 Cone 依赖选择。列表重排继续按稳定标识保存状态。

2026-11-06 整改 P1：所有自绘及惰性元素沿 UI 规范的 Element<L>／LazyElement<L> 返回完整 LayoutResult<L>，scene 仅使用最终选中的布局数据。ActionInk、Frame、文字、滚动与虚拟列表等测量几何随结果保存；颜色等仅像素输入在 scene 采样。P4 将公开协议统一为持有构造作用域的抽象基类，并统一使用根默认字体，不增加兼容控件或第二套协议。当前实施状态见 [整改实施记录](../ui/REMEDIATION-PROGRESS.md)。

日期：2026-11-04。状态：原有 Label／Button／Checkbox、Row／Column／Stack／Frame、完整主题展示及后台下载／宿主组合已完成 macOS aarch64 与 x86_64 Rosetta 验证，实际范围见 [UI 实施记录](../ui/PROGRESS.md)。新增场景协议迁移及基础交互按[本期实施记录](../ui/foundations/PROGRESS.md)分批验收。框架合同见 [UI 规范](SCOOP-UI-SPEC.md)，公共文本的排版方式见 [文本排版设计](../graphics/text/DESIGN.md)，主题绘图／几何见[主题规范](SCOOP-UI-THEME-SPEC.md)，分层与实施顺序见 [UI 设计](../ui/DESIGN.md)。

控件基础的布局、方向与公共交互演进按[控件基础实施记录](../ui/component-foundations/PROGRESS.md)逐批交付；下文描述已实施批次的现行合同。

shadcn 控件扩展的批次与平台验收见 [shadcn 实施记录](../ui/shadcn/PROGRESS.md)，操作控件、内容面板、头像与加载状态的合同分别见第 11～13 节。

P2 中，内置元素的 update 按实际输入区分布局与场景变化；动画颜色、透明度、选择标记和焦点装饰在 scene 采样，尺寸及子放置保留在完整布局结果。普通 ScrollArea 在 scene 计算滚动快照与变换，虚拟列表的选项范围仍属于布局输入；需要再次收敛的可变 extent 显式请求布局。

P3 中，Label／Button 的便利描述入口显式比较实际显示输入：普通文字按值比较，不可变样式／StyledText 及可观察主题来源采用明确身份，段落设置按字段比较；带不透明行内 View、Custom 或 Resolved 内容时保守求值。Button builder 的默认样式是共享的不可变值，显式样式仍按原优先级处理。Button 的点击通过稳定转发入口读取当前 Props，允许只换动作时跳过 render；hover、pressed、focus 和主题 State 的独立失效仍执行，包括 Link 下划线及交互前景色。


P4 中，Component／Element／LazyElement 均继承接收 scope 的公开抽象基类，工厂将本次 scope 交给构造器，onMount 不再接收参数。Button、选择控件、Command／Combobox 行、Sidebar 等在构造中建立必需的区域与控制器，移除仅用于 onMount 后发布资源的 State；业务状态和业务挂载通知继续保留。所有文字消费者以显式 FontCollection 优先，否则读取根默认字体，并随默认来源替换或实际 revision 更新布局。只关闭自己取得的资源，不关闭借用字体。

现有控件使用 `ComponentScope.createDeadline` 接入 Hover、Typeahead、文本编辑、Select 滚动和 Carousel 自动播放的原生定时回调；错误按所属 UiHost 根隔离，时间源与调度仍由 window／surface 提供。示例普通 View 函数接收显示值、模型与动作，默认文字使用根字体；函数提取不增加挂载节点，不改变 key／子顺序或局部状态归属。

控件定时行为直接监听已有窗口活动通知。Select 的悬停重复、滚动条的按住重复、Carousel 自动播放与附件滚轮的延迟吸附，在失活、隐藏或遮挡时立即取消旧预约；恢复后依据当前资格建立新的等待，不补做中断期间的操作。自动隐藏滚动条在窗口不可呈现时撤销 idle deadline 并收束隐藏过渡，常显条保持自己的显示策略；活动窗口中的可见淡出仍正常完成。Toast 继续保留未用完的展示时间，DatePicker 的一次逻辑失焦提交沿既有版本检查，不把这些业务截止点当作装饰动画取消。

UIKit 使用相同的基础控件、布局、五套主题和树内菜单。原生桌面系统菜单、标题栏、对话框控制器按桌面目标选择。

## 1. 定位与依赖

控件行为、布局与绘制使用共享 Scoop 源码，不包含 OS native 代码或运行时平台判断；键盘、文本服务、字体和呈现均依赖基础库的公共合同。accessibility 使用同一套 UI 语义资源，分别由下层 AppKit、Windows UIA 和 Linux AT-SPI provider 投影；未连接辅助技术服务不改变控件行为，也不伪造原生查询或动作成功。Darwin、Windows、Linux GNU 的具体构建与运行范围见对应实施记录；原生桌面组件见第 52 节。

`scoop.ui.component` 是独立的普通 Scoop Cone，提供基于 `scoop.ui` 的自绘基础控件。它依赖框架、公共 `scoop.ui.style` 及实际使用的 `scoop.graphics`、`scoop.graphics.text`、`scoop.surface`、`scoop.window` 和 core／std／math／platform；使用下层类型的源码须声明相应直接依赖，不能借由框架的间接依赖访问它们。

`scoop.ui` 的生产代码、测试和自绘示例不依赖本库。本库只调用框架及下层库的 public 接口，不使用 UI 的 internal 节点、特殊控件注册表或按控件类型分支的入口。任何应用自己的控件库都可以使用相同的 Component／Element、测量／绘制 context、输入区域和动画能力。

框架决定挂载身份、树的更新和生命周期；[公共样式库](SCOOP-UI-STYLE-SPEC.md)提供装饰与效果应用，本库决定控件外观、文字输入与裁剪策略、点击语义、布局算法及默认样式。公共文本模型、样式继承、shaping 和行内对象排版由 graphics.text 完成，段落与子组件的测量／缓存适配使用 scoop.ui.text；路径绘制、帧呈现和动画求值继续由 graphics／surface 完成。第一期控件全部自绘，不嵌入原生 Label／Button。

公共控件实现覆盖 macOS 与 Linux GNU。Linux 的 Wayland／X11 共用相同的布局、交互、主题和文本编辑组件，由 window／surface 提供平台输入与 GLES 呈现；编辑快捷键遵守 UI 规范中的 Linux Ctrl 约定。Windows 接入后续单独推进。普通控件测试使用本 Cone 的 scoop.test，原有 macOS 范围见 [UI 实施记录](../ui/PROGRESS.md)，Linux 范围见 [Linux GUI 记录](../linux-gui/PROGRESS.md)。

Absolute／ScrollArea／VirtualList、弹层、组内导航及 Input／Textarea 所需能力的扩充设计见[基础交互能力设计](../ui/foundations/DESIGN.md)。各项按[本期实施记录](../ui/foundations/PROGRESS.md)分批验收，当前公开合同以本文件及 UI 规范为准；Code Block 不在本次扩充设计范围内。

### 1.1 默认无障碍语义

Label、Button、Checkbox、Switch／Toggle／RadioGroup／ToggleGroup、Input／Textarea、SelectableStyledText 与 Typography 的 Props 和 builder 提供 `semantics: ComponentSemantics = ComponentSemantics()`。该不可变覆盖值包含 name、description、error、automationId（均为 String?，默认 None）、relations（默认空 SemanticRelations）以及 hidden／ignored（默认 false）。显式空文字保留其覆盖含义；它不允许改写角色、值、选区、checked、只读、protectedText 或动作。禁用及焦点取现有控件与实际输入范围；hidden 排除语义子树，ignored 只忽略当前节点，不改变真实输入。

`ComponentSemantics.copy { ... }` 通过 ComponentSemanticsBuilder 修改一份完整覆盖值，保留未指定字段和原 SemanticsReference；复制不创建节点、不改变绑定。内置组合控件用同一方式补充自己的名称、状态和实际关系，不丢弃应用覆盖。

- Label 使用 Text，正文取 StyledText.toPlainText，包括行内 alternateText；行内交互子控件保留独立语义。名称覆盖不修改正文。正文投影按不可变内容身份复用，纯语义覆盖变化不重新测量段落。
- Button 使用 Button，并合并自己声明的纯静态 Label 后代；名称优先显式覆盖、labelledBy，最后内容标签。Custom／Resolved 中的独立交互内容不被合并。Invoke 调用现有最新 onClick，不模拟指针或隐式获得焦点；仅换 handler 仍可复用渲染。
- Checkbox 使用 Checkbox，checked 映射 Off／On／Mixed，Toggle 使用原有 nextCheckState 与 Binding；写入被拒绝时返回 Rejected，并继续报告实际值，不预先翻转语义状态。Boolean、自有状态及组合入口传递同一覆盖值。
- Switch／Toggle 的 Props 与 builder 同样提供 ComponentSemantics，分别使用 Switch／ToggleButton。布尔值取实际 checked／pressed Binding，语义 Toggle 与指针／键盘走同一写入入口；只有实际采纳期望值才返回 Completed，禁用或拒绝不提前翻转投影。Switch 沿原 FieldTarget 发布标签／说明／错误与 required；Toggle 沿 Button 的静态内容合并与独立交互后代规则。
- RadioGroup／ToggleGroup 的 Props、条目与对应 builder 均提供 ComponentSemantics。RadioGroup 创建 RadioGroup 容器和 RadioButton 子项；Invoke 按当前 key 选择真实 Binding，重复选择已选项不取消且不重复调用 setter。ToggleGroup 使用 Group 容器和 ToggleButton 子项，单选／多选继续使用原选择规则。条目按稳定 ViewKey 保持身份，重排更新阅读顺序，删除退休旧对象。组和条目的 enabled、隐藏与命名分别生效，现有 roving 焦点和 FieldTarget 不另建目标。普通 Radio 标签参与内容合并；自定义内容可用语义覆盖命名，独立交互后代保留。
- Input／Textarea 在拥有 TextEditHost 的绘制 Element 内持有 TextField 节点，正常 update 调用 updateTextEditor；正文、选区、焦点、只读、受保护用途、策略、undo 与菜单沿宿主合同。placeholder 不作为名称。既有 description 在没有显式 description 时作为说明，invalid 时同时作为缺省错误文字；显式空说明／错误可覆盖。装饰性的重复说明不再额外进入阅读树，行内／子控件仍独立。

语义资源在构造时创建并由 scope 自动释放，属性由正常 update 发布；场景只登记真实表面／文本区域，使用 UI 的 Accepted 几何合同。Button／Checkbox 的后代绘制 Element 可登记由祖先 Component 拥有的 handle，真实 FocusTarget 仍由原挂载拥有。不为语义另建 Press、输入区域、焦点目标或文本模型。复用 LabelProps／ButtonProps／InputProps／TextareaProps 的包装和显示比较必须传递并比较覆盖值，不能把纯名称或关系更新吞掉。

ScrollAreaProps／ScrollAreaBuilder 与 VirtualListProps／VirtualListBuilder 同样提供 ComponentSemantics。共享 ScrollControl 创建 ScrollArea 节点，绑定原焦点目标并路由内容后代；虚拟列表的集合语义继续按 S7 接入，不把滚动容器当作完整集合。每个真实轴由原 ScrollBarControl 持有 ScrollBar 子节点；Input／Textarea 的条归入原 TextField 节点。范围与增减／位置动作使用 UI 的 updateScrollBar 和原 ScrollViewport／TextEditHost，不创建第二份滚动状态或 Tab 目标。

条在正常 update 和视口 Accepted 回调之后更新范围、enabled 与动作；被禁用的轴和零范围退出阅读树，恢复使用原身份。Auto／Always／Hidden、闲置淡出及 hover 只决定实际条的外观和几何，不移除非零范围的滚动能力。条的 Scene 登记只使用实际绘制区域；未绘制时仍可操作逻辑轴，但没有条的点击位置。绑定变化撤下旧范围，位置发布不等待名称或文本改变；读写与普通滚动共用请求和意图规则。

其余控件、完整表单状态、Reveal 与平台验收继续按[交互与无障碍计划](../ui/interaction-polish/PLAN.md)推进；本节不把基础控件接入等同于全控件或外部辅助技术验收。

ComponentSemantics 另提供 busy=false 与 live=Off，供应用描述真实忙碌与动态区域；它们不改变控件输入资格。Input 的 invalid 独立于是否存在错误文字发布。Slider 的每个真实 thumb 提供 Slider、实际 FocusTarget、考虑邻项间距的数值上下限及步长；Props／builder 的 semantics 为默认值，thumb 的可选 semantics 可覆盖。SetNumber、Increment／Decrement 复用键盘的原 RangeSpec 移动及提交入口，受控 setter 拒绝不假报完成，不额外获得焦点。

Progress 提供 ProgressBar 及实际 minimum／maximum／value，未知进度不提供 range。Props／builder 可用 ComponentSemantics 命名或显式启用 live；默认不随动画采样公告。名称优先显式语义，其次明确文字 label；自定义 label 不为取名而构造。Typography 的 H1～H4 提供对应 Heading 级别，普通可选正文保留原文本选择和行内操作，纯静态正文可合并，读出名称包含 alternateText。

ComponentSemantics.reference 可借用当前真实控件的 SemanticsReference，不改变其身份或焦点。VirtualListHandle.semanticId 单独引用集合节点；Command／Combobox 的输入使用 controls 与按稳定 key 的 activeDescendant 关联当前结果。结果切为空态或关闭弹出列表时撤下对旧集合的引用，重新出现时绑定新挂载的集合。活动高亮不冒充 selected。Tabs 提供 TabGroup／Tab、实际 selected、当前面板的 controls／labelledBy；未选中的保留面板退出阅读树。Tab 的 Invoke／SetSelected(true) 调用原选择模型，重复选择保持状态，拒绝取消单个已选 Tab；受控拒绝返回 Rejected，不抢键盘焦点。

自绘 Menu 的实际行使用 MenuItem，发布同一 checked／expanded 与名称，普通激活、复选／单选和子菜单展开沿原入口确认实际结果；菜单容器提供关闭动作。Disclosure 的真实按钮发布 expanded，SetExpanded 复用原受控开关并确认采纳，折叠但保留的正文隐藏。Dialog／Sheet／Drawer 提供 Dialog、标题／说明、真实 modal 与可执行的关闭动作；关闭仍遵守原 veto 和受控 Binding，不以隐藏绘图冒充关闭。上述语义继续绑定原 PressControl／FocusTarget，不建立第二个输入目标。

## 2. 控件与使用入口

第一批控件包括：

| 控件 | 职责 |
| --- | --- |
| Label | 纯文本或 StyledText、字体／样式输入及行内 View 绑定，复用公共段落测量与绘制 |
| Button | 标签、hover／pressed／focus／disabled 外观、指针与键盘激活 |
| Checkbox | CheckState 三态或 Boolean 绑定、自有布尔状态、指针与 Space 切换及 disabled／invalid 外观 |
| Input／Textarea | 共享 TextEditorState 的单行／多行输入、主题表面、占位文本、验证说明与滚动条 |
| Row／Column | 子项的单轴排列、spacing 与交叉轴对齐 |
| Stack | 子项叠放和对齐 |
| Absolute | 有限容器内的显式轴定位、拉伸及同层 zIndex |
| ScrollArea | 单轴／双轴滚动、残量交接和主题滚动条 |
| VirtualList | 按需子项、固定／可变 extent、阅读锚点和按 key 定位 |
| Frame | 单个子项的 padding、固定尺寸、对齐、背景和显式 clip |

这些控件是普通的持久 Component 子类，构造器接收各自的 Props 和当前 ComponentScope；render 通过公开的 element 和 component 入口组织绘制元素及子控件。输入区域和布局策略可放在本库私有的 Element class 中，文本缓存复用公共 ParagraphHost；这些 class 仍只实现公开协议，不获得框架内部访问权。

常用入口提供返回 View 的普通函数，保留具体组件类型并使用延迟工厂。最小调用形式为：

```kotlin
import scoop.ui.*
import scoop.ui.component.button
import scoop.ui.component.column
import scoop.ui.component.label

class Counter(scope: ComponentScope): Component(scope) {
    private var count: Int by state(0)

    public override fun render(): View =
        column {
            this.label(f"Count: ${this @Counter.count}")
            this.button("Increment", { this @Counter.count += 1 })
            this.spacing = 12.0
        }
}
```

label／button／checkbox／row／column／stack／frame 都属于 `scoop.ui.component`。它们不是编译器语法或框架内建节点，也不在 `scoop.ui` 中提供别名。工厂函数必须将变化的文字、回调、样式、Binding 和子描述放入 Props；不得把变化参数只捕获在首次构造闭包中。

显式 `component(props = ..., create = ::Label)` 与便利函数沿用相同的类型／key 匹配。改变 key 或组件类型重建实例；普通输入更新保留状态、区域和可复用缓存。子数组使用普通 Array<View>，函数体中的未使用表达式不会自动成为子项。

### 2.1 接收者构造入口

Label／Button／Checkbox 的文字或显式内容、动作和外部 Binding 是必需参数；其余输入使用同步执行一次的接收者配置。入口返回普通 View，不挂载组件、运行事件回调或创建字体、painter、区域等资源。配置结果通过现有 LabelProps／ButtonProps／CheckboxProps 及自有勾选组件的 Props 发布，组件与 key 匹配方式保持不变，不保留原来的长参数函数重载。

```scoop
label(text: String, configure: PlainLabelBuilder.() -> Unit = {}): View
label(content: StyledText, configure: StyledLabelBuilder.() -> Unit = {}): View
button(text: String, onClick: () -> Unit, configure: ButtonBuilder.() -> Unit = {}): View
button(text: StyledText, onClick: () -> Unit, configure: StyledButtonBuilder.() -> Unit = {}): View
button(content: View, onClick: () -> Unit, configure: ContentButtonBuilder.() -> Unit = {}): View
checkbox(checked: Binding<Boolean>, configure: CheckboxBuilder.() -> Unit = {}): View
checkbox(checked: Binding<CheckState>, configure: CheckboxBuilder.() -> Unit = {}): View
checkbox(initialChecked: Boolean = false, configure: CheckboxBuilder.() -> Unit = {}): View
```

| Builder | 全部可写属性与默认值 |
| --- | --- |
| LabelBuilder（两种 Label 的共享基类） | fonts: FontCollection? = None；settings: ParagraphStyle? = None；theme: ThemeSource? = None；key: ViewKey = Position |
| PlainLabelBuilder : LabelBuilder | 继承上述字段；style: SpanStyle? = None |
| StyledLabelBuilder : LabelBuilder | 继承上述字段；inlines: Array<InlineView> = [] |
| ContentButtonBuilder（显式 View 及文字入口的共有配置） | enabled: Boolean = true；invalid: Boolean = false；variant: ButtonVariant = Default；size: ButtonSize = Default；group: GroupPosition? = None（第 16 节）；style: ButtonStyle = buttonStyle()；theme: ThemeSource? = None；key: ViewKey = Position；focus: FocusOptions = FocusOptions() |
| ButtonBuilder : ContentButtonBuilder | 继承上述字段；fonts: FontCollection? = None |
| StyledButtonBuilder : ButtonBuilder | 继承上述字段；settings: ParagraphStyle? = None；inlines: Array<InlineView> = [] |
| CheckboxBuilder | enabled: Boolean = true；invalid: Boolean = false；style: CheckboxStyle = checkboxStyle()；theme: ThemeSource? = None；key: ViewKey = Position；focus: FocusOptions = FocusOptions()；labelTarget: FieldTarget? = None（第 15 节） |

LabelBuilder／StyledButtonBuilder 的 settings 成员接受 ParagraphStyleBuilder；PlainLabelBuilder 的 style 接受 SpanStyleBuilder；ButtonBuilder／CheckboxBuilder 的 style 接受各自样式 Builder。真实嵌套成员返回 Unit，基于当前值继续修改，空块保留配置；完整赋值替换。PlainLabelBuilder.style 的 None 表示没有局部覆盖，第一次 style 块从全部继承的 spanStyle() 开始。String Button 的标签段落继续默认居中，StyledText Button 使用其 settings；不为某种文字模式暴露没有意义的输入。

Builder 构造器内部化，公共基类只服务上述真实复用。工厂和容器子项成员共用构造实现；未使用的 View 不自动成为子项。发布后修改捕获的 builder 不改变 Props，数组和不可变子描述可共享；Binding、FontCollection 和普通事件函数按原有引用／借用规则保存。回调抛错不发布部分 View，构造不读取或修改绑定值。onClick 始终进入当前 ButtonProps，不捕获到首次组件工厂里；自有勾选状态仍只在原有持久组件首次挂载时初始化。

Input／Textarea 同样以共享编辑模型为必需参数：`input(state: TextEditorState, configure: InputBuilder.() -> Unit = {}): View` 与 `textarea(state: TextEditorState, configure: TextareaBuilder.() -> Unit = {}): View`。InputBuilder 的可写属性是 InputProps 除 state 外的全部输入，另有 key: ViewKey = Position；属性名、类型、默认值与第 9 节编辑合同及 InputProps 一致。TextareaBuilder 继承这些共同输入，增加 rows: Long = 4、wrap: Boolean = true、tab: TextTabBehavior = Navigate、submit: TextSubmitKeys = PrimaryEnter、scrollbars: ScrollbarVisibility = Auto。两者 style 成员接受 TextFieldStyleBuilder，重复配置保留当前局部样式。onEdited／onSubmit 是普通 `(TextEditorState) -> Unit` 通知函数，默认不执行动作；构造不编辑模型或调用它们，回调经 Props 更新。

多子项容器使用 `row(configure: LinearBuilder.() -> Unit = {})`、`column(configure: LinearBuilder.() -> Unit = {})`、`stack(configure: StackBuilder.() -> Unit = {})`，均返回 View。LinearBuilder 提供 spacing: Double = 0、alignment: CrossAlignment = Start、justify: MainAlignment = Start、padding: Insets = Insets()、logicalPadding: LogicalInsets? = None、clip=false；StackBuilder 提供 alignment: Alignment = Alignment()。它们继承 ChildrenBuilder 的 key: ViewKey = Position、有序 add(View)／addAll(Array<View>) 和控件真实成员；同名成员追加一次并返回 Unit，使用顶层工厂相同的构造实现。构造结束时子项转为独立 Array，空容器有效；循环、条件与追加按源码执行顺序组合，捕获的 builder 后续追加不影响已发布 Props。

`frame(content: View, configure: FrameBuilder.() -> Unit = {}): View` 固定接收一个完整内容，FrameBuilder 提供 width／height: Double? = None、padding: Insets? = None、logicalPadding: LogicalInsets? = None、alignment: Alignment = Alignment()、style: StyleOverride = styleOverride()、surface: SurfaceKind? = None、theme: ThemeSource? = None、key: ViewKey = Position。style 成员接受 StyleOverrideBuilder 并基于当前值配置。Frame 不继承 ChildrenBuilder；尺寸校验与包装行为仍由原有 FrameProps 和 Frame 完成。

Absolute、ScrollArea、VirtualList 使用以下入口，仍构造原有 Props 和具体组件：

```scoop
absolute(configure: AbsoluteBuilder.() -> Unit = {}): View
absoluteChild(content: View, configure: AbsoluteChildBuilder.() -> Unit = {}): AbsoluteChild
scrollArea(content: View, configure: ScrollAreaBuilder.() -> Unit = {}): View
virtualList(source: ItemSource, itemExtent: ItemExtent, configure: VirtualListBuilder.() -> Unit = {}): View
```

AbsoluteBuilder 的 width／height 为 None、padding 为 Insets()、logicalPadding 为 None、key 为 Position；add(AbsoluteChild)／addAll(Array<AbsoluteChild>) 按顺序收集，item(content) 配置 horizontal／vertical（均 Start()）和 zIndex=0 后追加一次。它不继承 ChildrenBuilder。AbsoluteChild 保留单条完整几何值构造；absoluteChild 与 item 共享配置实现。逻辑子项顺序不因 zIndex 绘制排序而改变。

ScrollAreaBuilder 的属性与 ScrollAreaProps 除 content 外的全部字段一致，VirtualListBuilder 与 VirtualListProps 除 source／itemExtent 外的全部字段一致，另有 key=Position。默认值沿用本规范的滚动与虚拟列表合同。两者 scrollbar／focus 嵌套块基于当前选项配置；required source、itemExtent 不放入可缺失槽。发布时仅保存状态、资源和 source 引用，构造不读取 source.count、枚举 source、创建条目、滚动或获取焦点。ChildrenBuilder 的 absolute／scrollArea／virtualList／portal／styled 成员均调用对应顶层入口并追加一次，返回 Unit。

### 2.2 公共属性与状态归属

只读输入如 Button.enabled 作为普通值经 Props 更新；用户交互会修改的公开值如 Checkbox.checked 可以接收 Binding<T>；hover／pressed 等内部表现由持久组件的私有 State 保存。绑定读写同一份外部状态，不在控件内部复制一份值并靠回调保持同步。调用者可以提供自己的 State、Context 中 Store 持有的 State，或普通模型 getter／业务方法组成的 Binding。

控件每轮 render 读取当前 Props 中的 Binding，交互写入当前路径。更换 Binding 时按框架规则替换依赖，保留同一控件的挂载和内部交互状态；不能把变化绑定只存进首次构造的 delegate。公开计算属性的依赖来自其实际 State 读取；没有 State 的普通属性不会自动可观察。

便利函数返回 View 描述，调用者不通过它访问挂载实例或私有成员。跨控件联动通常由共同组合组件或业务模型持有状态，消费方在 render 中读取并计算输入。复杂控件可以公开普通状态模型，但不要求为每个布尔属性建立额外模型、全局 Store 或实例引用协议。

## 3. Label

Label 接受 String 加可选 SpanStyle 的便利输入，也接受公共 StyledText、字体来源、ParagraphStyle 和 `Array<InlineView>`。便利输入转换为相同的纯文本描述，不建立另一套排版路径。默认字体、字号和颜色来自当前 Theme 的公共 typography／语义参数；框架与控件库都不建立全局可变默认主题。调用方可以传入自己的字体及样式，其资源默认借用。

显式组件接收 `Props<LabelProps>`。LabelProps 保存纯文本及可选 SpanStyle 覆盖，或完整 StyledText，另有可选 FontCollection、ParagraphStyle、主题来源和行内绑定；label 的 String／StyledText 重载构造相同的输入。Plain 以当前主题 TextStyle 为基础，仅覆盖明确的 SpanStyle 属性；完整 StyledText 保留调用者指定的内容模型。文字与实际已解析样式不变时保留规范化内容。字体为 None 时读取 scope.defaultFonts；根统一拥有默认集合，Label 不另建 fallback 集合。外部字体只借用，切换来源不关闭调用方资源。

LabelProps.baseStyle 可显式提供本轮完整 TextStyle，供 Button 等组合控件传入从当前主题解析的操作标签样式；Plain 的局部 SpanStyle 再覆盖它。显式 baseStyle 或完整 StyledText 已包含所需文字默认值时，不要求仅为排版建立环境主题来源。Button 对未明确指定子标签主题／基础样式的 Label 传入本轮 action 字体与表面文字颜色，保留标签自身 SpanStyle。

Label.render 使用 scoop.ui.text.inlineChildren 把行内对象绑定成普通 keyed children；自己的 Element 在构造时通过 ComponentScope 登记 ParagraphHost，在 measure／scene 中委托公共适配。字体混排、SpanStyle 继承和内容索引由 graphics.text 负责，Label 不复制这些算法。

父约束给出有限最大宽度时按该宽度布局，无界时使用 layoutUnwrapped。最终 LayoutMetrics 的 size 遵守 Constraints，基线来自同一 TextLayout；绘制、对象放置及查询也使用这个结果，不另行估计文字宽度。换行、对齐、maxLines、ellipsis 和 Unicode 行为采用 graphics.text 合同。默认不裁剪超出外框的绘制，需要 clip 时显式包住整个文字与子项绘制作用域。

ParagraphHost 按内容、字体来源／revision、样式、段落设置、宽度和行内 metrics 管理缓存。框架每帧可以再次调用 measure，输入未变化时复用已有结果；行内图片尺寸、按钮文字或布局动画改变实际 metrics 时重新排版，纯位置、整体透明度或不改变尺寸的子项颜色变化复用布局。

行内子组件在插字、换行及省略号隐藏后保留 key、实例和状态；截断项不放置、不绘制，在该帧成功提交后退出输入和焦点。改变 key、移除对象或卸载 Label 才执行正常卸载。ImageView／PathView 可以使用与 Button 相同的行内协议；Label 和内容适配均不接管外部 Image／Path 的所有权。

Label 本身不创建 InputArea，其行内控件可以拥有并放置自己的区域。文字选择、编辑文档、marked range、剪贴板和撤销不属于首期 Label；公共 graphics.text 的 hitTest／caret／selection 及替代文字导出仍可由其他控件使用。

Label 的 settings 为 None 时通过 ParagraphHost 继承有效布局方向；明确提供完整 ParagraphStyle 时使用其文本方向。settings 配置块从默认 ParagraphStyle 或已有显式值复制，提供完整段落设置；Plain 与 Styled 两种文字模式使用同一规则。

### 3.1 SelectableStyledText

SelectableStyledTextProps／SelectableStyledText／selectableStyledText(content) 是公共 SelectableTextHost 的普通组件适配。receiver builder 提供 fonts、settings、inlines、options、focus、actions、decorations、onSelectionChanged、semantics 和 key；semantics 默认为 ComponentSemantics()。StyledText 保留全部样式及行内对象，通过 inlineChildren 构造相同的 keyed 子描述。它自己不复制文本选择、命中或剪贴板算法，也不持有额外编辑模型。

绘制 Element 在自己的 scope 创建 Text 语义资源，正常 update 调用 updateSelectableText，选择通知先刷新语义，再恰好调用一次最新业务 onSelectionChanged。正文、行内替代文字映射、选区、真实焦点、禁用和菜单沿原宿主；不提供写入动作。行内控件归入该语义节点，保留独立能力；Scene 登记当前段落区域，卸载沿原 scope 退休。TypographyProps／TypographyBuilder 也提供同一 semantics 覆盖值，选择与静态正文两个分支均传递它；切换分支使用对应实际宿主并退休旧引用。标题级别及范围动作的专门语义仍按 S5／S11 推进，不把正文接入等同于完整富文本 provider。

options.contextMenu 直接配置只读文本的原生 Copy／SelectAll 菜单，默认 PreferSystem；使用 SelectableTextOptions(contextMenu = textContextMenu { ... }) 选择模式、选区策略和标签。Typography 的 selection 选项沿用同一入口，不另建菜单状态或编辑宿主。

options.drag 与 Typography.selection.drag 原样传给 SelectableTextHost，默认允许按普通复制表示拖出选区。它们只提供 Copy，正文和行内对象替代文字仍来自同一个 StyledText，不创建可写编辑器。

未指定 fonts 时使用 scope.defaultFonts，并在 update 中读取当前集合；显式字体只借用。Element 的 update／measure／scene 委托同一宿主，焦点与范围动作遵守 UI 规范第 7.5.4 节。Label 继续保留原来的纯显示行为。

## 4. Button

Button 的输入包括内容 View、onClick、enabled 及样式。组件在构造时创建稳定 InputArea 并登记公共 Press，render 读取其 InteractionState 传给绘制 Element；文字入口组合 Label。scene 使用实际布局矩形或明确的 Path 放置同一个区域。

ButtonProps、CheckboxProps 及便捷构造函数提供 focus: FocusOptions。所属 ComponentScope 将稳定 InputArea 登记为 FocusTarget，默认加入 Tab 顺序；外部可传 FocusHandle、tabStop、order 和 visibility。update 同步最新 focus 配置与原有 enabled，外部 handle 变更不重建区域，不复制 Surface 焦点状态。InteractionVisual.focusVisible 消费公共焦点指示；普通指针聚焦不画键盘焦点环，实际焦点与按键接收仍有效。Input／Textarea 沿 TextEditHost 的文本指示策略，InteractionVisual.focused 传入实际活动焦点；局部 InteractionStyles.focused 用于实际聚焦外观，focusVisible 只按可见焦点应用。

工厂将当前 ComponentScope 交给构造器，area／focus／Press 在首次 Component.render 前完成登记。首次和后续 render 都直接读取同一个 Press.interaction；Element.update／scene 借用已就绪资源，不再以可空 State 发布资源或额外触发一次 render。

显式组件接收 `Props<ButtonProps>`，其中 content 是 ButtonContent.Label(LabelProps) 或 ButtonContent.Custom(View) 或 ButtonContent.Resolved((ActionContentStyle) -> View)，另有 onClick、enabled、ButtonStyle 和可选显式主题来源；button 提供 String、StyledText 和显式 View 入口。StyledText 允许行内绑定，Custom 内容由普通布局、图标和文字组合，所有入口共享同一个 Button／Press，不克隆 View 或合并隐藏属性。ButtonStyle 以 StyleOverride／SpanStyle 及可选尺寸／动画输入覆盖明确属性，未指定部分继续使用本轮主题；不再用一组固定默认背景颜色截断主题切换。默认点击区域为整个布局矩形，可根据主题几何与标签组合决定轮廓。

ButtonProps／ContentButtonBuilder 增加可选 labelTarget，使用同一 Press 输入区域和 FocusTarget 绑定 FieldTarget，标签只聚焦而不触发按钮动作。

ButtonProps／ContentButtonBuilder 与 CheckboxProps／CheckboxBuilder 增加 invalid=false，受控及自有 Checkbox 入口使用相同字段。它只表示校验结果，仍可点击／聚焦；不会暗改 enabled 或 checked。Button、Checkbox、Input／Textarea 将 invalid 传入公共 InteractionVisual，统一使用主题 validation。选中的 Checkbox 保留 primary 边框，验证环仍显示；显式 marker.validation 或局部 Style 可覆盖。

ButtonStyle 包含 SurfaceKind、SurfaceOptions、可选文字 SpanStyle、InteractionStyles 和动画覆盖。scoop.ui.style 提供共享的 InteractionStyles，其局部覆盖在 enabled 时按 hovered、pressed、focused、focusVisible、invalid 的顺序组合；disabled 时只在基本样式上组合 disabled。组合使用 StyleOverride.then，仍继承本轮主题。SurfaceOptions 内的建议／最小尺寸、padding 和边框统一参与布局，实际尺寸取内容需求及主题建议／最小尺寸后再受父约束限制。

Button 查询公共 SurfaceMetrics，根据标签和内缩确定布局，使用 SurfaceGeometry 的内容区域放置标签，并在 ThemePainter 的 Background／Foreground 两阶段间绘制内容。几何与绘制来自同一主题，不在控件中复制表面、焦点、阴影或滤镜实现。公共 Style 可继续装饰完整控件子树，动画采样由控件交给主题绘图。需要将子项输入纳入按钮冒泡路径时，在构造初始化中调用 scope.routeChildren(area) 建立逻辑关系；scene 放置自己的区域并调用 children() 呈现子项。控件外观变化不改变区域身份；单纯换色不重新创建组件或区域。

Button 的 LayoutMetrics 将标签基线加上实际垂直放置偏移，使整个按钮可以和周围文字按基线对齐。没有对应标签基线时返回 None，不根据字号估算另一条基线。

Button 的 measure 使用本帧 Surface 动画采样查询 metrics，并保存由最终 bounds 得到的 SurfaceGeometry 和同次视觉输入，scene 直接消费这份结果；不在 scene 另算一份可能不同的内容内缩。Checkbox 同样在 measure 保存本帧标记几何，scene 放置输入并在 draw 中绘制。采样不读取另一套时钟，普通几何快照无需关闭，输入仍在成功提交后发布。

Button／Checkbox 复用 UI 的公共 Press；行为通过独立登记参与 Surface 的普通传播、默认动作和事件完成通知。父级 preventDefault 可取消本次默认行为而不截断冒泡；Enter／Leave、FocusChanged 和 Cancelled 通过不可取消的 Notification 维护表现与清理。Surface 在默认阶段执行指针聚焦，控件不提前在传播阶段聚焦。onEventFinished 在释放的默认行为被取消时仍清除按下／按键状态，不产生点击。

指针激活采用以下规则：

- 主按钮在有效区域内按下后进入按下序列；拖出暂时取消按下外观，移回可以恢复。
- 在同一有效区域内释放主按钮时触发一次 onClick；区域外释放不触发。
- Cancel、禁用、卸载或窗口失焦结束按下状态，不能合成会触发点击的普通 Up。
- 普通重绘或 Props 更新不产生点击，也不重启已有按下序列。

获得活动键盘焦点时，无额外修饰键的 Enter 在真实按下时激活、Space 在真实释放时激活；自动重复和 synthetic 不产生额外激活。失焦、禁用或卸载取消键盘激活。指针和键盘激活状态须避免同一次交互重复调用回调。

指针进入／离开按 Surface 最近提交的命中路径维护，包含祖先 clip 和遮挡；不能只用本次测量矩形判断释放是否仍有效。键盘释放须匹配先前的物理键，synthetic 释放仅取消。一次激活序列只由指针或键盘其中一方持有；另一输入源不能在原序列中额外激活。控件不消费滚轮或无关按键。

enabled 和最新回调在 Element.update 的逻辑阶段生效。禁用不等待下一帧，隐藏时也立即退出交互；区域几何继续对应最近成功提交的画面。触发时调用当前 Props 中的 onClick，不延长旧闭包的生命周期。

动画是样式实现的可选行为。实现需要颜色、位置或大小过渡时，通过 scope.animation 取得 Surface Animatable；只有实际目标变化才调用 animateTo，普通 Props 刷新不能不断重启动画。measure／scene 读取本帧已采样值，动画完成不自行触发 onClick。

首批控制 hover／press 的 0～1 采样值，交给主题的 InteractionVisual；Checkbox 另有选择进度。主题默认动画参数来自 tokens.motion，StyleValue.Set(None) 可显式关闭过渡。局部状态覆盖是本轮明确的外观值；需要动画化这些自定义值时由应用传入动画后的 Props。禁用立即结束正在进行的交互过渡，完成、暂停、取消、隐藏和卸载继续遵守 Surface 停帧合同。

## 5. Checkbox

Checkbox 标记使用 Theme.checkboxGeometry 和 ThemePainter.drawCheckbox，向主题传入 Off／On／Mixed 及交互视觉数据，布局与点击可组合标签／留白，不维护另一套标记绘图。选中与混合态的选择进度均为 1，未选中为 0；invalid 时选中与混合态保留 primary 边框。

`CheckState` 为 Unchecked／Checked／Indeterminate，分别映射主题 CheckMark.Off／On／Mixed。CheckboxProps.checked 统一为 Binding<CheckState>；Boolean 便利入口通过 getter／setter 映射同一绑定，true 为 Checked、false 为 Unchecked，写回只有 Checked 对应 true，不持有镜像 State。两种受控入口共用 Checkbox、InputArea 和 Press，互换绑定类型保留组件。最小入口为：

```text
fun checkbox(
    checked: Binding<CheckState>,
    configure: CheckboxBuilder.() -> Unit = {}
): View
fun checkbox(
    checked: Binding<Boolean>,
    configure: CheckboxBuilder.() -> Unit = {}
): View
fun checkbox(
    initialChecked: Boolean = false,
    configure: CheckboxBuilder.() -> Unit = {}
): View
```

显式 Checkbox 接收 `Props<CheckboxProps>`，保存 Binding、enabled、CheckboxStyle 和可选显式主题来源。便利函数另可接收该样式；其尺寸、padding、标记颜色、Style 和动画输入都作为明确覆盖，未指定时使用主题 CheckboxMetrics／视觉外观。自有状态重载由独立的内部组件持有初始 State，并复用同一个 Checkbox。

CheckboxStyle 使用 CheckboxOptions 和同一 InteractionStyles，并可明确覆盖外部 padding；默认 padding 取主题 small spacing 与当前 CheckboxMetrics.focusOutset 的较大值，为外侧状态层和焦点留出空间；显式 padding 仍原样生效。建议／最小标记尺寸与 padding 决定测量，实际可用空间中的标记 bounds 交给主题计算。同一个 InputArea 包含显式留白，不因选择、glow、阴影或主题 painter 替换而重新创建。

外部绑定入口以当前 Binding 的 value 为显示和交互的状态来源。有效激活时读取当前值，按 Unchecked→Checked、Checked→Unchecked、Indeterminate→Checked 写入一次，随后由底层 State 通知读取者；绑定的业务 setter 可以按自身规则接受或拒绝修改，控件不先保存另一个乐观值。外部修改 checked 只更新显示，不合成用户激活。

自有状态入口由持久的内部组件在首次构造时创建 State，initialChecked 只决定首次值；普通父级重建或再次传入初始值不重置它。该组件把自己的 State 作为 Binding 交给相同的 Checkbox 实现，不复制绘制和输入逻辑。两种入口采用不同组件形状，切换外部绑定／自有状态模式时按框架第 5 节重新挂载；同一外部绑定入口更换 Binding 对象则沿通常 Props 更新保留实例。

Checkbox 通过公开 Element 和 InputArea 自绘框、勾选标记及焦点外观。指针切换遵守 Button 的主按钮按下／区域内释放与取消规则；使用 acceptsEnter=false 的公共 Press，获得焦点后 Space 的一次完整按下／释放切换一次，自动重复不重复切换。禁用、失焦、卸载及区域取消结束活动序列，不改变 checked；Enter 不作为本控件的切换入口。enabled 和当前处理器在 Element.update 阶段生效，隐藏或没有 drawable 时同样处理。

例如，同一个状态驱动勾选与另一个控件的 enabled：

```kotlin
import scoop.ui.*
import scoop.ui.component.button
import scoop.ui.component.checkbox
import scoop.ui.component.column

class Form(scope: ComponentScope): Component(scope) {
    private val checked: State<Boolean> = state(false)

    public override fun render(): View =
        column {
            this.checkbox(this @Form.checked.binding())
            this.button("Clear selection", { this @Form.checked.value = false }) {
                this.enabled = this @Form.checked.value
            }
        }
}
```

Checkbox 在自身 render 中读取绑定，Form 在 render 中读取 checked.value，两者分别订阅同一 State。用户切换后，Form 重建描述并通过 Props 更新 Button.enabled；点击 Button 又更新同一状态。enabled 是派生输入，不另存一份 State，也不把普通赋值当作持续绑定。Checkbox 卸载时仅解除自己的订阅，Form 或 Store 持有的状态继续有效。

## 6. 容器与 Frame

Row／Column／Stack／Frame 全部通过普通 Element 的 MeasureContext 测量和放置子项，通过 SceneContext 装配场景和纯绘图块。框架只执行协议，不识别这些 class，也不内置它们的算法。

Row／Column 使用共同的 LinearProps（items、spacing、alignment、justify、padding、clip），items 为 Array<FlexItem>，children 为由这些内容生成的只读子序列。Flex 使用 FlexProps(axis: FlexAxis, layout: LinearProps)，FlexAxis 为 Horizontal／Vertical，复用同一测量算法。Stack 使用 StackProps（children、Alignment）；其 AxisAlignment 仍为 Start／Center／End，Alignment 为横／纵两轴的组合。所有输入随 Props 更新，不在首次构造时捕获变化子项。

FlexItem(content, options = FlexItemOptions()) 关联一份内容与不可变分配选项；flexItem(content) { ... } 和 LinearBuilder.item(content) { ... } 使用同一个 FlexItemBuilder。普通 add(View) 及控件成员使用默认选项，追加顺序保持。选项为 basis=FlexBasis.Content（或 Fixed(length)）、grow=0、shrink=1、min=0、max=None、align=None；权重及长度有限非负，max 不小于 min。basis 先按 min／max 收敛；None 对齐继承容器，不通过识别某个子控件类型取得分配参数。flex(configure: FlexBuilder.() -> Unit = {}) 的 builder 继承 LinearBuilder 的内容／配置成员，另有 axis=Horizontal。ChildrenBuilder 同时提供 flex 成员。

测量先扣除 padding 和 spacing。Content basis 在父交叉轴限制下取得基础主轴尺寸；Fixed basis 直接参与分配，避免自然尺寸探测。主轴有界时，正剩余按 grow 分配、负剩余按 shrink × 原 basis 分配，达到 min／max 的项冻结，再分配未冻结项；每轮至少冻结一项或完成分配。无界主轴使用内容／固定 basis，不假设无限剩余；Content 未被 min／max 改变时直接保留自然测量，避免嵌套布局反复施加没有分配需求的 tight 约束。有分配需求时按最终紧主轴约束重新测量，每项尺寸和文字换行真实响应可用空间，最后只放置一次。最小尺寸总和大于可用空间时保留 min 并产生明确 overflow，clip=true 才裁剪。空间不足不自动卸载子项；尺寸与坐标溢出按普通参数错误报告。

CrossAlignment 支持 Start／Center／End／Stretch／Baseline；Stretch 按最终交叉轴尺寸作必要的紧约束测量。Baseline 用水平布局的 alphabeticBaseline，缺少时用该项底边，垂直布局不接受 Baseline。MainAlignment 支持 Start／Center／End／SpaceBetween／SpaceAround／SpaceEvenly。spacing 和 padding 均为有限非负值。容器按父约束确定尺寸；有界 grow 项可以填满可用主轴，其余按实际内容收敛。主轴留白由 justify 分配，分配型间距不减小显式 spacing。

Stack／Frame 的 Alignment.horizontal 的 Start／End 为逻辑起终点；Center 不变。两者按有效方向计算实际原点，不改变子内容自身。Frame 另有 logicalPadding，非 None 时解析为物理 Insets 后替代 padding；无覆盖时仍消费主题默认边距。

Stack 对每个子项使用零最小值和同样的可用最大约束，取子项包围尺寸并按父约束收敛，再依对齐放置。绘制顺序与描述顺序一致，输入重叠选择继续由 Surface 的放置顺序决定。

Frame 先扣除 padding 得到子约束，再测量唯一子项，加回 padding 并按父约束确定自身尺寸。固定尺寸在父约束允许范围内生效；对子项的放置由 padding 和对齐决定。超出部分只有显式 clip 才裁剪，不因父子关系自动裁剪。装饰使用公共 Style／StylePainter，背景在子项之前绘制，显式 clip 使用同一个 Canvas 的几何状态；padding 是布局输入，效果不隐式增加它。

FrameProps 保存 content、可选 width／height、可选 padding、Alignment、StyleOverride、可选 SurfaceKind 和显式主题来源。未选表面时它是普通布局与装饰容器：未指定 padding 为零，覆盖基于空 Style 解析，不要求环境主题。选择 SurfaceKind 后，Frame 消费当前主题的 SurfaceMetrics／SurfaceGeometry／ThemePainter：未覆盖的内缩、最小／建议尺寸、背景、圆角、边框、阴影随主题变化；明确 padding 替换主题 padding，边框内缩仍来自最终几何。Frame 不创建输入区域，状态外观由需要交互的组合控件传入或自行绘制。

这两种外观配置更新同一个 Frame 及 Element 的 Props，不增删包装层。主题表面在 Background 与 Foreground 之间通过 StylePainter 绘制内容；普通装饰使用相同 StylePainter 的完整顺序。解除主题表面时清空当前 ThemePainterCache 并释放其资源，后续可再取得 painter；不会在每次切换时向作用域追加所有历史资源。

各容器消费 measureChild 返回的 LayoutMetrics；Frame 把子项基线加上实际 y 偏移后返回。Row／Column／Flex 透传首个有相应基线的直接子项及其实际 y 偏移；水平 Baseline 组使用同一对齐位置。Stack 仍返回 None，不扫描后代。容器无截断策略时仍测量并放置所有子项，不能把父约束溢出当成隐式卸载。

Flex／Row／Column 的位置按本次 MeasureContext.layoutDirection 解析；水平逻辑起点在 RTL 时位于右侧，垂直排列仅翻转交叉轴逻辑起点。声明顺序、子 key 和 Tab 顺序不变，内容自身不镜像。logicalPadding 非 None 时先按方向解析为 Insets，再替代 physical padding；两个字段是不同值类型，赋入 None 恢复 physical padding。

#### 按父约束选择 Flex 布局

`flex` 的 `layoutFor { constraints -> FlexLayout(...) }` 在每次实际测量时选择本轮排列。FlexLayout 保存 axis、spacing、alignment、justify、padding 和 logicalPadding，缺省值与 Flex 相同。没有选择函数时使用 builder 的静态设置。有选择函数时使用其完整返回值，clip 始终沿用容器设置。回调接收父级给此容器的原始 Constraints，单位为逻辑长度，先判断再扣本轮 padding。最大值 None 表示无界，由调用方明确选择排列。显式阈值按原值比较，例中的“窄于”使用严格小于，等于阈值进入宽布局。

`FlexBuilder.itemFor(content) { constraints -> FlexItemOptions? }` 声明一个稳定子项。Some 参与本轮分配，None 使用 skipChild(index, hidden = true) 保留挂载，且不占 basis、间距、基线、对齐或放置。普通 add／item 仍按静态选项参与。选择函数和普通 measure 一样只读。同轮试测可以传入不同约束，业务状态在 render 中读取并捕获。调整排列保持逻辑父级、子项顺序及实例。隐藏期间的输入、辅助功能与绘制资格遵守 UI 规范第 7.1 节。公开 FlexProps 提供相同的布局选择函数和按直接子项索引声明的规则，索引须在范围内且严格递增。

#### Frame 尺寸上限

FrameProps 和 FrameBuilder 提供可选的 maxWidth、maxHeight，均为含 padding 与主题内缩的外框逻辑长度，须有限非负。每轴先用上限收敛原有子测量范围，再扣内缩，子项可以返回较小的自然尺寸。指定尺寸、子自然尺寸加内缩、主题最小／建议尺寸所决定的期望外框同样受上限约束，再服从父约束。父最小尺寸大于上限时外框满足父最小尺寸，内容继续按上限测量并使用原有 alignment 在实际外框中定位。两轴独立，上限改变会使布局失效。

### 6.1 Absolute

AbsoluteProps 包含 children: Array<AbsoluteChild>、可选 width／height、padding: Insets（默认零）及 logicalPadding: LogicalInsets?（默认 None）。AbsoluteChild 保存 View、horizontal／vertical: AbsoluteAxis（默认 Start(0)）和 zIndex: Int = 0；absolute 工厂与 Absolute 组件消费同一 Props。子 View 的 key 及逻辑顺序直接保留，不为 zIndex 重排逻辑子树。

AbsoluteAxis 的 Start(offset, size?)、End(offset, size?)、Center(offset, size?) 从起边、终边或中心放置；Stretch(start, end) 由两端确定 tight 尺寸。offset／start／end 必须有限，允许负值；size 若提供必须有限非负。Start／End 没有 size 时用 max(0, extent - offset) 作最大测量范围，Center 使用内容轴 extent；指定 size 使用 tight 约束，可溢出容器。Stretch 的 extent - start - end 为 tight 尺寸，负值或非有限结果报参数错误。

容器先用显式 width／height 或该轴的有限最大父约束确定自身尺寸，再受完整父约束收敛；无界轴必须提供显式尺寸。子项不反向撑大 Absolute。扣除 padding 得到非负内容范围，每个直接子项测量一次；测量后用实际子项尺寸计算 End／Center 位置，再加 padding 原点。水平 AbsoluteAxis 的 Start／End 及 Stretch 的起终边按当前布局方向解析；纵向不变。logicalPadding 提供时先解析并替代 padding。Absolute 不创建输入区域，不隐式 clip，也不依赖环境主题；需要裁剪和装饰时组合 Frame。尺寸及坐标计算溢出按普通参数错误报告。

同层子项按 zIndex 升序、同值按描述顺序呈现，使用 SceneContext.children(order)；排序在 Props 逻辑更新时完成，绘制与输入使用同一呈现顺序。Tab 与路由继续使用原逻辑挂载顺序。Absolute 不突破祖先裁剪，不代替 portal 或模态屏障。

### 6.2 ScrollArea

自绘 Element 可以用 `ViewportScrollbars(scope, viewport, parent, parentSemantics) { options }` 在现有 ScrollViewport 和 InputArea 上显示滚动条。挂载期间保留此对象，属性更新时调用 `update()`。自绘视口用 `contentViewport` 得到扣除预留滚动条后的区域，用 `layout` 交付真实内容尺寸和可选滚动校正，照常呈现正文后调用 `scene(context, layout)`。滚动条的拖动、轨道翻页、自动隐藏和辅助动作都操作传入视口当前的 ScrollState。正文继续拥有焦点与排版。ViewportScrollbarOptions 接受主题、轴、可见性、外观、行为、行步长与启用状态，覆盖式和预留式布局共用内置组件的滚动条几何。

ScrollAreaProps／scrollArea 接受一个 content View、可选外部 ScrollState、ScrollAxes（默认 Vertical）、可选 width／height、lineStep（默认 40 个逻辑单位）、ScrollChain（Chain／Contain，默认 Chain）、ScrollbarVisibility（Auto／Always／Hidden，默认 Auto）、ScrollbarOptions、enabled、FocusOptions、StyleOverride（默认空覆盖）、可选 focusOutline: OutlineStyle 和 ThemeSource。没有外部 State 时组件保留自己的实例；替换外部 State 更新同一视口登记，不更换内容实例。

每个滚动轴须有有限的父最大约束或显式尺寸，最终尺寸服从父最小／最大限制。非滚动轴有界时填满，无界时从一次子项测量取得尺寸。内容沿滚动轴采用无界约束，沿已确定的交叉轴采用 tight 约束；每次 measure 回调测量一次内容，按最终测量结果以负 offset 平移呈现。视口对像素与命中使用同一个 clip，整个显式内容树保持挂载。普通滚动只请求位置帧，不把 offset 作为内容 Props 重建；绘制缓存和虚拟化另行接入。

ScrollArea 的 style 配置视口背景、边框、圆角、阴影和内容效果；默认透明、无边框、无圆角。装饰不改变内容约束或增加内边距，边框覆盖视口边缘。圆角裁剪同时作用于正文、滚动条和命中；clipContent 不能取消视口裁剪。focusOutline 覆盖主题焦点环，环在视口裁剪之外绘制。enabled=false 停用输入，不额外降低整棵正文的透明度。

ScrollArea 与 VirtualList 通过 ScrollViewport.present 的内容回调登记实际滚动路径，复用 UI 的焦点显露。行内目标的 FocusHandle、Tab 和组内键盘导航可显露已放置的离屏内容，嵌套视口按从内到外的成功帧顺序处理；滚动条和 Portal 不因逻辑祖先关系而被错误当作内容滚动。

两者另提供 paintCache，使用 UI 的 PaintCachePolicy.None／Tiles，默认 None，经同一 ScrollViewport 传给内容场景。它只缓存采用 drawLayer 的有限图层像素；公共 ParagraphHost 在普通场景直接 draw，在显式 cachedScene 或像素缓存内使用稳定 PaintKey、真实绘制边界和布局修订。None 下显式声明的 drawLayer 可以复用 Drawing，仍不保留像素；缩放和像素质量变化只重建所需图块。切换此策略不更换 ScrollState、内容实例、输入作用域或虚拟化策略。VirtualList.retention 与 paintCache 独立，Dispose／KeepAlive 均可搭配 None／Tiles。

Wheel 在视口 InputArea 的默认阶段使用 Surface.consumeScroll(lineStep, apply)，将内容位移取反为 offset，返回实际消费位移；子项到边界后只交接剩余原始单位。Contain 在本层消费后 preventDefault。新 wheel（包括零位移手势开始）先取消旧平滑滚动；系统 phase／momentum 沿用 Surface 路由。控件不另建惯性时钟。

ScrollAreaProps／VirtualListProps 及对应 builder 提供 touchScroll: TouchScrollOptions = TouchScrollOptions()，配置直接接触的 enabled、threshold 与 lockAxis。共享 ScrollControl 将同一视口、axes、UI 层的 ScrollChain 和配置交给公共 ScrollPan；其他使用该控制器的视口采用相同缺省行为。开始、锁轴、嵌套余量和终止规则见 UI spec 第 7.7.1 节。触摸滚动不反转 RTL 的物理 offset，也不改变键盘／语义定位；达到阈值后取消原子控件的点击候选。滚动唤醒滚动条后，活动触点阻止空闲自动隐藏，结束／取消后重新计算已有空闲 deadline，不额外创建定时器。

ScrollAreaProps／VirtualListProps／MessageScrollerProps 及对应 builder 同时提供 `scrollPhysics: ScrollPhysicsOptions = ScrollPhysicsOptions()`，共享 ScrollControl 将其交给原视口。InputProps／TextareaProps／InputOtpProps 与已有输入包装也透传 scrollPhysics；TextEditOptions 使用同名字段。主题 MotionPreference.Reduced 与根减少动画共同关闭边界效果和装饰平滑滚动，热切换不更换编辑器、列表或 ScrollState。文本输入区域覆盖固定视口，正文、caret 和语义文本几何使用同一 ScrollLayout.presentationOffset；滚动条按合法 snapshot 表示范围。

scrollPhysics.inertia 统一配置直接 Touch／Pen 释放后的减速，默认启用；关闭该项保留已有边界配置。共享滚动控制器和文本宿主使用 UI 规范 §7.7.3 的同一实际路径、时间与取消合同，主题 Reduced 同时停止惯性和回弹，不为各类控件复制运动循环。

ScrollbarPlacement.Overlay 覆盖视口边缘，不改变正文测量；Gutter 在允许的滚动轴上固定预留最大条带。双轴条在角落各让出另一轴的条带，Gutter 即使该轴暂时没有溢出也保留角部。竖条位于继承 LayoutDirection 的 End（LTR 右、RTL 左），横条位于底部，并在对应侧让出竖条。方向热切换保留内容实例与焦点，不反转正文或登记新的滚动意图；Overlay 左侧留白变化时沿 UI 的 LayoutCorrection 尽可能保持正文的窗口位置，其他情形只按新范围收敛；新方向的几何 Accepted 后取消尚未结束的旧条拖动。外观、最小 thumb 长度、轨道和可选箭头位置全部使用 Theme 的 ScrollbarGeometry／ThemePainter。拖动将实际 thumb travel 映射到完整范围，travel 为零时保持位置；点击轨道移动一页，可选箭头移动一个 lineStep。Auto 在原始正文未溢出时隐藏，Always 在实际零范围时画禁用外观，Hidden 不呈现。条的输入几何只在 Accepted 更新；提交后用 InputArea.pointerPosition 刷新子部件 hover，避免容器移动后沿用旧局部坐标。

滚动条 thumb 使用公共 Drag 的零阈值接管，坐标与 grab 比例来自已 Accepted 的 ScrollbarGeometry；track 和箭头在默认阶段接管按下，按下及重复行为由下述 ScrollbarBehavior 配置。条的按下消费默认聚焦，保留已聚焦子编辑器；终结通知和独立事件完成登记清理拖动，preventDefault 拦截释放也不会遗留按下状态。视口默认参与 Tab，焦点环遵守 FocusOptions.visibility；Automatic 的指针焦点不显示，真实键盘和程序聚焦显示，Always／Never 分别固定显示策略，指示变化单独请求重绘。ScrollArea 和 VirtualList 共用此合同。PageUp／PageDown／Home／End 只在事件 target 就是该视口且无修饰键时执行，包含真实 repeat，拒绝 synthetic；子项的文本或列表导航不会被祖先抢走。只有水平轴时，RTL 的 Home／End 对应物理最大／零偏移，PageDown／PageUp 对应向左／向右一页；有垂直轴时继续按自上而下解析。wheel、滚动条、reveal 和 ScrollState.offset 始终使用物理坐标。enabled=false 通过视口作用域停用其子树交互，程序定位仍可更新 State。

Home／End 只定位启用的滚动轴，其他轴保留当前 offset。Overlay 为显露正文而增加的边缘留白不能使这些按键移动未启用的轴；例如水平 RTL 列表的 Home 到达物理最右端时，纵向阅读位置保持不变。

ScrollAreaProps／VirtualListProps／TextareaProps 及对应 builder 提供 scrollbarBehavior；ScrollArea、VirtualList 与 MessageScroller 默认 `scrollbarBehavior()`（Overlay），Textarea 默认 `scrollbarBehavior { placement = ScrollbarPlacement.Gutter }`，同名 receiver 方法在当前配置上调用 copy，重复配置保留先前覆盖。`scrollbarBehavior(configure: ScrollbarBehaviorBuilder.() -> Unit = {}): ScrollbarBehavior` 构造不可变值；`copy` 使用相同 builder。行为不属于主题：主题继续负责静态颜色、形状、按钮与基础厚度，Behavior 负责出现条件、运动和操作。ScrollbarVisibility.Auto 仅在原始正文溢出时呈现，Always 允许呈现实际零范围的禁用外观，Hidden 不呈现；这组条件与闲置自动隐藏分别判断。

| ScrollbarBehaviorBuilder 字段 | 默认值与含义 |
| --- | --- |
| preset: ScrollbarPreset | FollowSystem；另有 Static、Custom |
| placement: ScrollbarPlacement | Overlay；可选 Gutter，Textarea 默认 Gutter |
| autoHide: Boolean? | None，按预设；显式值覆盖预设 |
| idleDelay: Duration | 1000 ms，最后一次活动结束后等待时间 |
| fadeIn／fadeOut: Duration | 100／250 ms，零表示立即切换 |
| revealOnScroll／revealOnEdgeHover／revealOnKeyboard: Boolean | true |
| revealOnViewportHover: Boolean | false |
| widenOnHover／shadeOnHover: Boolean? | None，自动隐藏预设启用、固定预设关闭；可独立覆盖 |
| idleWidth／hoverWidth／dragWidth: Double? | None；固定预设均取主题厚度，自动隐藏预设 idle 取其一半，其余取主题厚度；显式长度为逻辑单位 |
| expandDuration／contractDuration: Duration | 120／180 ms；零表示立即切换 |
| idleOpacity／hoverOpacity／dragOpacity: Double? | None；固定预设均为 1，自动隐藏预设为 0.55／0.85／1 |
| shadeDuration: Duration | 120 ms；零表示立即切换 |
| minimumHitThickness: Double? | None，取主题厚度和 12 逻辑单位的较大值；绘制宽度与命中厚度分别计算 |
| edgeThickness: Double? | None，取固定最大条宽与命中厚度的较大值；用于非消费式边缘唤醒 |
| showTrack: Boolean? | None，固定预设显示、自动隐藏预设不显示；不移除轨道点击能力或显式配置的端部按钮 |
| trackPress: ScrollbarTrackPress | Page；可选 Jump，按下即把 thumb 中点移到指针并继续拖动 |
| repeatDelay: Duration?／repeatInterval: Duration | 400／60 ms；repeatDelay=None 禁用按住重复；轨道 Page 和端部按钮复用同一机制 |

FollowSystem 读取根的有效 InteractionPreferences.autoHideScrollbars，未知值按 false 处理；Static 按 false、Custom 按 true 解析自动隐藏基值。宽度／深浅及轨道默认值随该预设基值解析，显式覆盖互相独立。系统常显因此关闭 FollowSystem 的默认闲置隐藏；显式 autoHide 优先于系统值。根 reduceMotion=true 或主题 MotionPreference.Reduced 使所有上述过渡立即完成，但不取消明确的自动隐藏。reduceTransparency=true 使已显示滚动条不使用半透明或淡入淡出，仍保留显示／隐藏和宽度行为。

所有时长非负，repeatInterval 必须为正；宽度／边缘长度必须有限且非负，透明度必须有限且位于 0～1。无效配置抛 IllegalArgumentException。固定条带宽取有效 idle／hover／drag 绘制宽度和最小命中厚度的最大值，动画不改变正文测量或双轴角部。thumb／按钮的命中范围沿交叉轴扩展到条带，主轴仍采用实际主题几何。展宽绘制沿交叉轴缩放完整主题形状，内缩和描边同时缩放；不通过修改主轴内缩改变 thumb 行程，细条也不会被原主题的大内缩挤空。完全透明时不登记可操作区域；隐藏的边缘观察不消费正文按下，重新出现需新帧 Accepted 后才可操作。

同一滚动控件共用出现状态和一个实际 deadline，动画沿 Surface 的 Animatable 推进。滚动定位、配置允许的视口／边缘进入和真实键盘活动唤醒；LayoutCorrection 不刷新闲置时间。可见条上的 hover、按住、thumb 拖动、当前子树的滚动路由／momentum、相关按住键及程序滚动动画暂缓隐藏，活动结束后重新等待 idleDelay。禁用、输入域退出、状态替换、卸载及失去有效几何取消重复操作；隐藏后不保留周期轮询。Page 按住仅向初始方向翻页，thumb 到达指针、离开原部件或抵达边界后停止；重新进入可继续。Jump 不做分页重复。端部按钮每步使用 lineStep。

视口／边缘悬停触发由关闭改为开启时，使用当前 Accepted 几何、有效输入域和指针位置重新判定；已经处于对应区域的指针可以立即唤醒，不要求先离开再进入。配置更新不沿用已失效的悬停事实，新出现的条仍须经新帧 Accepted 才可操作。

Gutter 的最大条带在内容测量前从实际视口扣除；ScrollArea 的无界交叉轴在一次正文测量后加回占位，最终外尺寸仍服从父约束。竖条及占位在 End，横条在底部。Auto／Always 预留相同空间，Hidden 不预留；范围、hover、fade 或闲置隐藏均不改变正文尺寸。显式 placement、条带宽度、可见条件或主题度量变化才请求需要的重新布局。Textarea 使用同一规则，wrap=true 只允许竖条。

Overlay 使用本帧原始正文溢出和可见条件确定 ScrollPadding：竖条预留 End 侧、横条预留底部，长度取该轴固定最大条带并按视口收敛。Auto 不用留白造成的额外范围触发另一条；Always 按允许轴预留，Hidden 为零。留白在隐藏与展宽之间保持稳定，不跟随透明度改变。范围与 thumb 使用含留白的实际快照；翻页、文本拖选的边缘自动滚动和 caret／FocusTarget 显露使用 visibleSize。仅允许单轴的控件仍可用交叉轴的有限留白显露边缘焦点，wheel／列表主轴导航继续沿已配置轴处理。虚拟列表的阅读锚点只校正主轴，保留该次快照交叉轴的显露位置。

### 6.3 VirtualList

VirtualListProps／virtualList 另提供 `itemSemantics: ItemSemantics? = None`。有描述时必须引用相同 ItemSource 快照；无描述时只提供真实身份、集合位置和未知名称。列表在 ScrollArea 内发布 List 与按需逻辑条目，已挂载行提供真实子控件与 Accepted 几何，查询不调用 build、滚动或聚焦；数据描述合同见 [UI 无障碍规范 §6.1](SCOOP-UI-ACCESSIBILITY-SPEC.md#61-lazy-集合的数据描述)。

VirtualListProps／virtualList 接受 ItemSource、ItemExtent、可选 ScrollState、Orientation（默认 Vertical）、以逻辑长度计的非负 overscan（默认 0），以及 ScrollArea 相同的 width／height、lineStep、chain、scrollbars、scrollbar、enabled、focus 和 theme。另可提供 VirtualListHandle 与 VirtualListAnchor（None／KeepVisible／FollowEnd，默认 KeepVisible），以及逻辑主轴末端的 endPadding（VirtualListEndPadding，默认 Fixed(0)）。Fixed(length) 为有限非负长度；FillViewport 按当前 Start 定位、恢复或 KeepVisible 的未截断逻辑起点，填充该点到视口末端缺少的空间。填充在本次测量中随实际条目尺寸更新，先于滚动范围收敛，避免视口增高或正文缩短时先把阅读位置截断。两者参与 content extent 和滚动范围，不对应数据 key 或可见项；水平 RTL 时留在物理左端。None 保持数值位置，仅按实际范围收敛。单主轴列表的两轴视口均须有界或有显式尺寸，不为测量交叉轴的 intrinsic 大小创建全部条目。

retention 使用 UI 的 ItemRetention，缺省 Dispose，KeepAlive(maxOffscreenItems) 保留有限的离屏原实例；可见／overscan 选择与活动交互项不计入上限。它直接传给 lazyElement，不在控件中维护另一份挂载或回收池。绘制缓存独立，保留实例并不自动缓存像素。

`ItemExtentIndex(count, mode)` 是可公开复用的稀疏尺寸索引，提供 count、mode、variable、total、`extent(index)`、`prefix(end)`、`indexAt(position)`、`endBefore(position)` 和 `record(index, value)`。prefix 使用排除末端的索引；indexAt 返回结束位置严格大于 position 的首项，endBefore 返回起点小于 position 的排除末端索引，零高项按此规则跳过。Variable 只为测过的项保存尺寸差量，Fixed 忽略合法 record；非法索引、非有限／负尺寸及累计溢出在修改前报告。它是容器拥有的测量缓存，不是帧几何快照；调用方须将选择的尺寸和位置保存到 LayoutResult，不能在 scene 读取后来试测改过的索引。

ItemExtent.Fixed(value) 要求有限正值，按 count × value 计算总长，沿主轴和交叉轴使用 tight 约束。ItemExtent.Variable(estimate) 同样要求有限正估计值，沿主轴使用无界约束，交叉轴 tight；实际主轴尺寸可为零，每步仍推进索引。以稀疏的已测量尺寸和前缀和索引定位范围，不为首屏遍历全部 source 或分配 count 个槽。总长与坐标必须有限；尚未测量的尺寸是估计，因此 ScrollState.content／maximum 会随新测量变化。

列表根据 offset／viewport／overscan 准备覆盖范围，每项每帧至多测量一次；视口主轴长度为零时不因 overscan 新建项。extent 配置、方向或交叉轴约束改变会清除旧尺寸索引；source 替换按已知稳定 key 重定位既有尺寸，作为新输入的初始估计，实际进入范围时重新测量。条目自身 State 或主题改变时，本帧所需项沿正常布局重新测量；未实现项没有 View 构建、Component、InputArea 或挂载资源。

布局以本帧 snapshot.offset 为内容原点，在 Double 中计算条目前缀减去原点后的放置位置，并通过 ScrollViewport.present 的 contentOrigin 呈现。完整前缀、范围和阅读锚点仍使用逻辑内容坐标；可见条目的绘制、输入与锚点几何保持在视口附近，一亿项等超长列表不会因图形后端的巨大平移相消丢失局部位置。

水平列表按继承的 LayoutDirection 排列，RTL 的第一项位于逻辑起点即物理右侧，条目绘图不镜像；不足一屏的内容也在逻辑起点对齐。ScrollState.offset 仍是从物理左侧计量的偏移，阅读锚点则使用逻辑排列方向。默认零位置首次呈现从逻辑首项开始；非零构造位置或显式 scrollTo 等请求按物理位置处理。方向热切换按稳定 key 保持阅读位置，重新测量依赖方向的条目，不重新创建同一 key。scrollToItem 的 Start／End 和横向 PageUp／PageDown／Home／End 按逻辑起终点解析，wheel 与滚动条继续使用物理位移。

KeepVisible 记录最近 Accepted 帧中首个可见 key 及项内偏移。前方插入／删除或尺寸变化时，使用当前尺寸索引保持该 key 的阅读位置；key 被删除则使用原索引附近的存活项。项缩小时收敛项内偏移。FollowEnd 仅在最近成功位置已处于末端时保持新末端，否则沿 KeepVisible；初始定位及较新的 scrollTo／wheel／动画意图优先，不能被旧阅读锚点覆盖。Discarded 不替换阅读锚点。VirtualReadingSnapshot.endPadding 记录同一 Accepted 布局的实际末端留白。

惯性和回弹不关闭上述锚点规则；只用 ScrollState.hasPositionAnimation 区分显式平滑定位的优先级。惯性采样保留原定位意图序号，列表给出 Accepted 锚点对应的新逻辑位置，未发布的正常位移由 ScrollViewport.layout 按 UI 规范 §7.7 合并。prepend、行高、视口或末端留白尺寸变化时，锚点／FollowEnd 先保持阅读位置，再停止旧物理运动；None 保留数值位置并按新范围收敛。按 key 显露或恢复先结束旧运动，正常显式 animateTo 仍到达自己的数值目标。

VirtualListHandle 是对一个挂载列表的稳定线程内引用，提供 isAttached、isPending 和 scrollToItem(key, alignment = Nearest, margin = 0, previousItemPeek = 0)。margin 与 previousItemPeek 是有限非负逻辑长度；Start 定位减去 margin 及不超过上一项实际长度的 peek，首项的 peek 为零；End／Nearest 使用 margin 扩张目标范围，Center 保持中心。带 peek 的请求按需测量紧前一项，与目标共用本帧结果。key 必须显式，未挂载返回 false；true 表示请求已接收，key 在下一布局中解析，不存在时结束请求。请求先使 ScrollState 停止旧动画并登记新的定位意图，再按估计前缀定位并测量目标，以实际尺寸修正；一次布局不重复测量同一项，需要补足范围时请求后续帧，Accepted 后结束。更新的列表请求或普通 ScrollState 定位、handle／state 替换及卸载使旧请求失效。一个 handle 不能同时绑定两个活动列表。

handle 另提供 `focusItem(key, edge = ItemFocusEdge.First)`，通过 UI 的 LazyFocus 按需实现并定位 key，再聚焦行内首／末个可用 Tab 目标。isPending 包括当前滚动定位或聚焦请求。它先停止旧动画与定位，后续具体目标的显露继续复用同一 ScrollState；新 focusItem、普通 FocusHandle 请求、显式滚动、handle／state 替换、禁用及卸载使旧请求失效。未知 key 或没有可用目标结束请求，真实删除在隐藏状态下也取消；已有有效区域焦点不因取消而主动清除。此接口不要求提前取得未挂载项的 FocusHandle。

`focusItem(key, target: () -> FocusHandle?)` 可以选择行内具体目标。回调只在该行的 Accepted 布局后执行一次，并处于只读阶段；返回当前行子树中实际挂载的句柄。None、未挂载、禁用或其他行的目标结束等待，不回退首／末项。它复用 LazyFocus 的唯一 pending 和实际目标显露，不提前创建离屏句柄。

`VirtualListHandle.reading: VirtualReadingSnapshot?` 返回最近 Accepted 的可观察值，首帧之前及解绑后为 None。`VirtualReadingSnapshot(visible: VirtualRange, anchor: VirtualReadingAnchor?, atEnd: Boolean)` 的 visible 为排除 overscan 的逻辑索引半开区间 `VirtualRange(start, end)`；anchor 为首个实际阅读项的 `VirtualReadingAnchor(key, offset)`，offset 从该项的逻辑起点计量。空数据、零视口或没有实际可见长度时 anchor 为 None，visible 为空。快照不持有 MountedNode、排版或 Canvas；较新请求尚未呈现时仍保留最后画面位置，Discarded 不更新。

`handle.restore(anchor): Boolean` 按稳定 key 和项内偏移恢复阅读位置。key 须显式，offset 须有限且非负；未挂载或当前数据源不存在该 key 时返回 false，不用旧索引替代，也不发起定位。有效请求登记 Programmatic 意图，以 extent 估计定位、按需测量目标及视口、按实际尺寸收敛项内偏移；Accepted 后结束。更新的请求、handle／state 替换、源对象替换或卸载取消旧恢复。已有 KeepVisible 在删除锚点后的相邻项回退只服务自动保持位置，不用于显式 restore。

ScrollArea／VirtualList 的 wheel、滚动条按下／拖动和键盘翻页使用 User 来源，即使到达边界也可观察；普通公开定位和焦点自动显露使用 Programmatic。布局保持锚点、prepend、图片等内容重新测量产生的位移只在 Accepted 后通知 LayoutCorrection，沿用原请求序号。观察由调用方通过 ScrollState 登记并随 scope 关闭，不把聊天、未读或会话跟随策略加入控件。

navigation 使用 UI 的 ItemNavigation，默认 None。Sequential 按数据顺序访问行内各个有效 Tab 目标，跨过行尾才按需准备下一行；`Roving(direction = None, loop = false)` 让列表只占一个条目 Tab 停靠点，方向键和 Home／End 切换实际行目标。导航轴来自 orientation，条目入口顺序来自 focus.order。两种模式均关闭视口自身独立的 Tab 停靠点，保留其显式 FocusHandle 和鼠标／程序聚焦用途；空列表没有虚拟条目停靠点。focus.tabStop 在 None 模式下仍只控制视口自身。键盘导航不选择或激活数据，具体菜单／表格语义由组合控件实现。

列表复用 ScrollArea 的视口登记、滚轮残量、键盘默认动作、主题滚动条和统一 clip，只通过 UI 的公开 LazyElement 协议取得子项。已经实现且具有活动交互的条目额外固定，仍测量、放置并由视口 clip 裁剪；交互结束后在必要的下一布局恢复淘汰。其他离开实现范围的项按 retention 保留或正常卸载，同 key 的存活项在重排／Props 更新中保留原实例。source 替换的删除立即退休，不等待绘制机会。已放置目标复用第 6.2 节的焦点显露；绘制缓存只影响图层像素，不改变这些规则。

### 6.4 Wrap

Wrap 使用 `WrapProps(axis: FlexAxis, layout: LinearProps, lineSpacing=0)`，复用 FlexItem 和 LinearProps；`wrap { ... }` 的 WrapBuilder 继承 LinearBuilder，另有 axis=Horizontal、lineSpacing=0。ChildrenBuilder 提供 wrap 成员。lineSpacing 有限非负。

按内容／固定 basis 和 min／max 得到各项基础尺寸，按声明顺序生成行；加入下一项及 spacing 后超过有限主轴空间时开始新行，单个超大项仍形成一行。每行复用 Flex 的 grow／shrink 分配；无界主轴只有一行。按最终主轴约束重测，按各行实际 cross size／baseline 作 stretch 和对齐，再一次放置。主轴无 grow 时按最长行收敛，grow 可填满有限空间；多行的 cross size 加 lineSpacing 后受父约束约束，保留明确 overflow，clip=true 才裁剪。水平行支持 Baseline，垂直排列拒绝 Baseline。两种轴均按有效布局方向解析物理 x，不镜像内容。

### 6.5 Grid

GridProps 保存 columns／rows: Array<GridTrack>、items: Array<GridItem>、columnGap／rowGap=0、padding=Insets()、logicalPadding=None、clip=false。GridTrack 为 Fixed(length)、Auto、Fraction(weight)；每轴至少一条轨道，固定长度有限非负，fraction 权重有限且大于零。GridItem 包含 content、column／row、columnSpan／rowSpan=1、horizontal／vertical=CrossAlignment.Stretch；位置和 span 必须在轨道范围内，单元格对齐接受 Start／Center／End／Stretch。重叠单元格按声明顺序绘制，不改变挂载和 Tab 顺序。

`grid { ... }` 的 GridBuilder 默认 columns／rows 各为 [Auto]，另提供上述几何字段及 key；add(GridItem) 追加完整配置，item(content) { ... } 与 gridItem(content) { ... } 共享 GridItemBuilder，配置默认坐标为 (0,0)。ChildrenBuilder 提供 grid 成员。描述构造验证轨道、坐标、跨度和间距，不挂载或遍历外部数据。

有限轴先确定 Fixed，按实际供给的子项取得 Auto 需求，再由 Fraction 按权重分配扣除 gap 和 Fixed／Auto 后的非负余量。有限 Fraction 不因文本自然宽度而扩张；跨越 Fraction 的内容按分配后的 span 排版，不反过来撑大该跨度内的 Auto。没有 Fraction 的跨轨需求扣除已知尺寸后在 Auto 中等分；无界轴的 Fraction 作为按权重增长的内容轨道参与。单轨需求先处理，再按跨度递增、同跨度按声明顺序处理；固定轨道不增长。不可满足的 Auto／Fixed 总尺寸保留为显式 overflow。

先确定最终列宽，再用每项实际跨度宽度重新测量高度；获得 Auto 行需求、分配行 Fraction 后施加最终单元格约束并放置。已知有限的行跨度用于初次测量需要有界视口的内容；Auto 轴没有可供虚拟列表查询的全数据自然尺寸，须由应用提供有限轨道。逻辑列起点与单元格横向对齐按 LayoutDirection 解析；行从上到下。

表头和虚拟行共享的列宽是普通不可变 Array<Double>，各自转为 Fixed 轨道消费，不建立全局列登记或扫描／挂载虚拟数据。Grid 不承担排序、筛选、分页、拖列或二维虚拟化。所有布局仅调用 UI 的公开协议，独立 intrinsic 查询不在本轮范围。

### 6.6 范围、相邻尺寸与吸附计算

`RangeSpec(minimum, maximum, step=None, minimumGap=0, reversed=false)` 提供有限区间内的纯值计算。minimum／maximum 有限且有可表示的非负跨度，step 若指定必须有限为正；离散模式用整数步号计算，不持续累加浮点值。步数须能由 Double 精确表示整数；非整步 maximum 不增加一个特殊末端 step。连续模式不量化，退化区间返回唯一值。

`clamp(value)` 返回可用值；`valueAt(position)`／`positionOf(value)` 在归一化 0～1 位置与数值之间转换，reversed 显式反转。`validate(values)` 检查当前有序 thumb、步对齐和 minimumGap 是否可满足；连续间距同时接受恰等于相邻值加减 minimumGap 的 Double 边界，避免边界运算与反向减法的舍入差异拒绝 move 的结果，正间距仍要求值严格递增。`move(values,index,value)` 只替换活动下标，限制在邻居及配置边界内，不排序、不换身份，不改变其他 thumb。配置更新前由调用方验证现有值，非法配置／当前值报告参数错误。

`resizePair(first,second,delta,firstMin=0,firstMax=None,secondMin=0,secondMax=None)` 在两侧 min／max 内限制同一个位移，返回保留总长度的 SplitSizes；现有尺寸和位移必须可表示且满足配置。不会由两侧各自计算导致总量漂移。

`snapTarget(position,velocity,anchors,projectionSeconds=0.15)` 从真实布局提供的有限锚点中，按释放速度投影后选择最近项，返回可选的 SnapTarget(index,position)；空锚点返回 None，同距离按速度方向选择、零速取较小位置。anchors 可保留调用方声明顺序，结果下标对应原数组。结果目标始终是实际有限锚点；函数不持有 Window、不启动动画、不管理条目模型。调用方在布局变化后重新解析锚点，用已有 Animatable／spring 推进，新拖动从当前值接管并取消旧目标。

### 6.7 FlexGrid

`flexGrid(minColumnWidth) { ... }` 接受按顺序追加的子项，ChildrenBuilder 提供同名成员。FlexGridBuilder 支持 columnGap、rowGap、padding、logicalPadding、clip 和 key。minColumnWidth 有限且严格为正，间距和内缩有限非负。空集合的自然尺寸为内缩之和。非空且父宽有界时扣除内缩，用能容纳的最多列数均分内容宽度，列数在一与子项数之间。恰好容纳所需列宽与间距时增加一列，不足一列时让单列收缩。无界宽度使用一列，列宽取 minColumnWidth 与父最小宽度扣除内缩的较大值。

每列以同一紧宽测量子项，每行高度取该行最大的实际高度，子项顶边对齐，相邻两行之间留出 rowGap。末行沿用完整列宽并从逻辑起点排列。RTL 只翻转列位置，声明、Tab 及绘制顺序保持。最终尺寸服从父约束，clip 显式控制溢出裁剪。改变宽度只重新分配原有直接子项，不生成行节点。


### 6.8 GlassEffectContainer

`glassEffectContainer(material: GlassMaterial, configure: GlassEffectContainerBuilder.() -> Unit = {}): View` 创建显式的融合组。Builder 的 `item(key: ViewKey, bounds: Rect, content: View, configure: GlassEffectBuilder.() -> Unit = {})` 追加一个表面；也可 add 由同签名的 glassEffect 工厂产生的 GlassEffectItem。item 的 corners 默认为 CornerRadii.all(20.0)。bounds 使用容器物理局部坐标，位置可负、尺寸有限非负，轮廓沿已有圆角归一化；key 必须为唯一的 Text 或 Number。改变声明顺序保留同一 key 的子组件状态，声明顺序也是绘制及平滑并集顺序。

容器提供 width／height（默认 None）、blendRadius=24.0、opacity=1.0、animation=Some(Tween(300ms))、theme=None 和 key。宽高默认采用目标轮廓的右／下范围，再服从父约束；显式尺寸不重写子项的物理目标。opacity 有限且在 0～1 内，作用于材质和全部前景组成的下层合成组。GlassEffectContainerProps 保存对应完整描述，GlassEffectContainer 是可直接挂载的 Component。

`layout: GlassEffectLayout = Absolute` 选择目标几何来源。`GlassEffectLayout.Flex(FlexLayout)` 使用普通 Flex 的主轴分配、padding、间距、对齐及 RTL；`Wrap(FlexLayout, lineSpacing)` 还使用普通 Wrap 的分行规则。自动布局时使用省略 bounds 的 `item(key, content) { ... }`／`glassEffect(key, content) { ... }`，item.layout 为普通 FlexItemOptions，corners 仍为轮廓输入。GlassEffectItem.bounds 为 None 表示按布局测量；Absolute 必须提供 bounds，Flex／Wrap 必须省略，不混合两类坐标。宽高覆盖先进入本次父约束，有限窗口与文字缩放触发真实重新测量；应用不计算标签宽度或物理 Rect。

首帧已有的 key 立即采用目标；后续新增 key 从其中心的零尺寸展开。已有 key 的位置、尺寸和四角半径在同一 Surface Animatable 上从当前呈现值向新目标插值。重定向从当前形状接续，animation=None 或有效主题减少动画时立即收束。移除 key 立即退休内容、输入和语义，只保留向中心收拢的材质轮廓至过渡结束；同一 key 在退场中重现从当前轮廓接续。静止、隐藏和卸载沿正常 UI／Surface 生命周期停止帧需求，不设置独立 timer。容器布局读取相同的动画采样，子项测量、位置、裁剪、输入及语义几何与显示同步，不能仅在 shader 中移动像素。

每帧先用一个 GlassEffectPainter 合成全部轮廓，再按声明顺序呈现各自圆角裁剪内的清晰内容。融合的连接区域不创建 InputArea、焦点或语义节点。容器自身不把子内容合并成一个控件；按钮、编辑器和读屏操作保持各自语义。高对比度与减少透明度以主题 card 底色绘制同一形状，减少动画立即收束形变；材质参数仍是可共享描述，不持有 UI 状态。

内置 ButtonGroup 在 Toolbar 与 Control 用途采用玻璃时，按钮操作组使用实际测量轮廓合成一次材质，保留各按钮的状态染色、边界、焦点与语义；显式局部材质、清除或自定义背景不被共享策略覆盖。输入、文本及自定义内容继续消费自身表面，不强制并入按钮的透镜。默认 Tabs 在 Navigation 用途采用玻璃时，选中底板沿已测量的标签位置、尺寸和圆角移动；前景标签与键盘导航保持原有布局和身份，Line 变体继续使用线形指示器。主题恢复实体表面时保留同一组件挂载。

Gallery 的 Liquid Glass 页面使用上述公开接口，提供毛玻璃／清透折射／液态材质、八类表面用途、共享容器的连接／分离与轮廓形变、整组透明度，以及滚动中的真实下层。示例的高对比度、减少透明度和文字缩放通过已附着 UiWindow.preferences 应用，重置为 None 恢复系统偏好；减少动画沿 Gallery 的基础主题策略。切换风格、明暗、用途或偏好保留同一输入、按钮状态和稳定 key，不增加库内示例专用入口。

## 7. 样式与资源归属

ButtonStyle／CheckboxStyle 是本库的局部输入对象，使用公共 StyleOverride、SpanStyle 和明确的尺寸／动画覆盖。公共默认外观、视觉状态数据、表面／Checkbox／Radio／Scrollbar 的绘图和几何合同均属于 scoop.ui.style，五套风格实现不依赖具体控件。本库把当前状态转换为主题视觉输入，消费同一几何和绘图，不按 macOS／Material／Fluent／shadcn／Liquid Glass 分支。段落内 SpanStyle 的局部继承属于 graphics.text 的内容模型，复用其公共合同。

局部样式通过以下接收者入口构造，configure 同步执行一次；每个结果提供 `copy(configure: 对应Builder.() -> Unit = {})`，以当前值初始化配置并发布独立描述。值和 builder 的构造器内部化，不保留公开长参数构造。

```scoop
buttonStyle(configure: ButtonStyleBuilder.() -> Unit = {}): ButtonStyle
checkboxStyle(configure: CheckboxStyleBuilder.() -> Unit = {}): CheckboxStyle
textFieldStyle(configure: TextFieldStyleBuilder.() -> Unit = {}): TextFieldStyle
interactionStyles(configure: InteractionStylesBuilder.() -> Unit = {}): InteractionStyles
```

| Builder | 全部可写属性与默认值 |
| --- | --- |
| InteractionStylesBuilder（scoop.ui.style） | hovered／pressed／focused／focusVisible／disabled／invalid: StyleOverride，分别默认 styleOverride() |
| ButtonStyleBuilder | kind: SurfaceKind = Action；surface: SurfaceOptions = surfaceOptions()；text: SpanStyle? = None；states: InteractionStyles = interactionStyles()；transition: StyleValue<AnimationSpec?> = Inherit |
| CheckboxStyleBuilder | marker: CheckboxOptions = checkboxOptions()；padding: Insets? = None；states: InteractionStyles = interactionStyles()；transition／selectionTransition: StyleValue<AnimationSpec?> = Inherit |
| TextFieldStyleBuilder | surface: SurfaceOptions = surfaceOptions()；text／placeholder／description: SpanStyle? = None；states: InteractionStyles = interactionStyles()；selectionColor／inactiveSelectionColor／selectionTextColor／inactiveSelectionTextColor／caretColor／markedColor: Color? = None；caretWidth: Double? = None；scrollbar: ScrollbarOptions = scrollbarOptions() |

嵌套配置使用真实同名成员：InteractionStylesBuilder 的四种状态接收 StyleOverrideBuilder；surface／marker／scrollbar 接收对应部件 OptionsBuilder；states 接收 InteractionStylesBuilder；text／placeholder／description 接收 SpanStyleBuilder。这些成员均返回 Unit、基于当前值修改，重复块累积，空块保留已有字段。可选文字覆盖尚为 None 时，文字配置块从全部继承的 spanStyle() 开始；直接给属性赋入完整值表示替换，赋入 None 移除该文字覆盖。

transition／selectionTransition 还提供同名 Unit 设置方法，将同一类型化槽写为 Set(value)。Set(None) 禁用过渡，Inherit 使用当前主题；恢复继承时显式把属性赋为 StyleValue.Inherit。InteractionStyles 的状态组合顺序保持第 4 节合同，构造期间不组合某一帧的状态，也不读取或冻结当前主题。

发布后修改被捕获的 builder 不改变结果；不可变子描述可以共享。回调异常不发布部分结果，不创建字体、painter、输入区域、动画或订阅；持久资源与状态仍在挂载作用域管理。控件现有布局、颜色与文本有效性检查继续在实际消费边界执行。

公共 style 的 `Insets(left, top, right, bottom)` 表达有限非负内边距，`Insets.all(value)` 构造四边相等的值，控件不再复制同名类型。布局操作检查边距、尺寸及求和结果，颜色和绘图参数继续由 graphics 检查。首批交互过渡复用 Surface Animatable<Double> 生成 0～1 采样，主题根据它解析颜色或标记外观；目标相同的普通更新不重新启动动画，显式清除 transition 时直接吸附到当前目标。

此前 ComponentDefaults 的固定视觉默认值方案由 ThemeSource／Theme 取代。应用在实际运行入口绑定稳定 ThemeSource；控件挂载保存来源，在 render 通过 ThemeSource.read(scope) 取得当前根偏好解析后的 Theme，其余局部属性继续继承主题。减少动画、高对比度、减少透明度和文字缩放的解析规则见主题规范第 6.1 节；来源的基础 State 不被根覆盖改写。显式来源可经 Props 提供，组合控件向子标签转交；不存在自动挂载树 Provider。切换风格、明暗或效果保持组件实例、State、区域和焦点，只更新 Props、必要布局及绘图资源。

自绘菜单、弹出层、Card／Alert／Modal／Toast 的默认文字和边框以实际表面为背景解析：高对比度的文字配对至少 7:1，默认边界至少 3:1，危险操作尽量保留原有色调；标题、说明及快捷键不能只借用另一个底色上的对比度结果。必要的配对调整复用 Style.contrastThemeColors。减少透明度把默认半透明底色与装饰合成到对应表面。Select 触发器使用普通正文颜色，不继承描边操作按钮的强调色；文字与悬停／按下底色沿同一语义配对，默认占位和图标同步处理，自定义 valueContent 也取得相同的解析结果。无填充状态保留，用户的 surface、text、states、popupStyle 等明确覆盖最后应用；不改变菜单行为、输入、逻辑焦点、语义身份或生命周期。

菜单及 Select 候选项禁用时，默认正文、快捷键和选择标记采用同一禁用文字色，不保留悬停底色；高对比度下对实际弹出表面的对比度至少 4.5:1。主题已经用整体 disabledOpacity 表达禁用时，不再重复衰减文字；显式文字和自定义内容仍由应用决定。

控件或其 Element 通过 ComponentScope.resource 登记自己创建的资源，或登记拥有可替换资源的缓存对象；输入区域和动画通过作用域的对应入口取得。卸载沿框架的子先父顺序清理，应用不为 Label／Button／Checkbox 逐个 use。借用的 Image／Path／字体、Binding 与外部模型不得由控件擅自关闭。

Element 构造、update、measure、paint 或回调失败沿框架与 Surface 的统一关闭路径传播。缓存创建及替换失败不得遗留新取得的资源；清理错误不能阻断其余对象收尾。控件库不另建窗口状态机、异常恢复树或动画时钟。

### 7.1 玻璃表面选择

公共用途与策略见主题规范 §4.1.1。FrameProps／FrameBuilder 提供 `surfaceRole: SurfaceRole = Content`，在启用 surface 时传给主题；纯布局 Frame 不隐式创建主题表面。工具栏可用 `frame(content) { surface = Some(SurfaceKind.Elevated); surfaceRole = SurfaceRole.Toolbar }`。

Button／Toggle／Badge 等操作面传 Control，文本输入与输入组传 Input，Tab 和 Sidebar 的导航表面传 Navigation，Menubar 传 Toolbar，Card 传 Content。Popover／HoverCard／Tooltip／Menu／Select／NavigationMenu 的弹层传 Popover，Dialog／Sheet／Drawer 传 Dialog，Toast 传 Notification。明确用途只影响默认材质选择，不改变组件语义、焦点、层级或布局。

局部 StyleOverride.glass 可继承、替换或用 `glass(None)` 清除；清除时恢复该组件默认填充。显式背景颜色、边框与效果覆盖继续生效。组件通过 ThemeSource.read(scope) 读取有效策略，不按控件类名建立全局注册。

Popover 与 Modal 面板、Toast 的整体呈现透明度使用下层合成组，使材质在进入、退出与静止时都能读取下层；模态遮罩仍先单独绘制。视觉淡入淡出不改变原有焦点和输入生命周期。

主题选择玻璃的默认背景使用主题规范 §4.1.1 的可读性染色，按实际正文、说明、占位或操作文字计算；局部 background／text 覆盖仍最后应用。禁用及其他完整内容组的透明度通过 saveBackdropLayer 施加一次，不把材质错误地施加在透明的隔离层上。高对比度／减少透明度保持实体表面，减少动画中途立即完成既有形变；融合组中的子内容保留独立语义身份和操作，连接区域不扩大命中、焦点或读屏范围。

## 8. 验收要求

普通行为测试放在本 Cone 的 scoop.test，至少覆盖：

1. Label 使用实际 graphics.text／graphics 及公共 ParagraphHost 完成字体混排、继承、换行、尺寸与绘制；输入变化替换缓存，位置／透明度变化及重复测量复用缓存。
2. Button 指针按下、拖出／返回、区域外释放、取消、禁用、失焦，以及 Enter／Space 自动重复和激活取消。
3. Props 改变后使用最新文字、enabled 和回调；普通更新保留状态，key 改变后创建新实例。
4. Row／Column／Stack／Frame 的有限／无界约束、子项顺序、对齐、padding、显式 clip 及嵌套组合。
5. Counter 连续交互、两个独立实例、条件移除、keyed 列表重排，以及隐藏期间禁用和资源卸载。
6. 实际 Surface 动画驱动外观或布局，目标更新不重建实例，卸载后停止业务完成回调。
7. 自建／借用资源、缓存替换失败、回调内关闭、清理异常和真实窗口关闭。
8. 同一 Label 中的不同字号文字、行内图片和 Button：基线经 Button／Frame 正确传递，RTL 位置、自然／固定尺寸、窗口换行、截断及恢复后保持组件状态。
9. 行内按钮被截断后取消输入／清除焦点，失败帧保留已提交几何；按钮内容、图片尺寸与实际布局动画变化触发重排，缓存替换不关闭子组件。
10. Checkbox 的指针／Space 切换、自动重复抑制、禁用／失焦／取消；自有状态的初始值、重建保留和重新挂载重置。
11. 外部 Binding 与 Checkbox 自绘同步、Form 的 enabled 派生输入、反向更新同一状态、卸载不重置共享值；更换 Binding 后读写新目标并移除旧依赖，切换状态归属模式按组件形状重新挂载。

12. 控件消费公共 Theme／ThemePainter 的几何与绘图，三风格与明暗切换时未覆盖属性继续跟随主题；组合公共 Style 的外框装饰、内容效果与状态外观；样式切换保持内部 State、基线和点击区域，参数动画完成／暂停／取消后下层帧需求停止。

控件库必须能作为独立 Cone 使用已编译的公开框架接口构建和测试；独立自绘示例继续只依赖框架。类型、可见性及链接规则使用现有编译器与 Cone 合同，不为本库引入专用编译规则或重复每个控件的通用负例。

## 9. Input／Textarea

InputProps／TextareaProps／InputOtpProps 及对应 builder 提供 touch: TextTouchOptions = TextTouchOptions() 和 touchScroll: TouchScrollOptions = TouchScrollOptions()，分别透传共享编辑宿主的 tap／连续多击／长按与直接滚动配置。multiTap 开关和显式或跟随系统的 multiTapInterval 也沿同一配置传递；第二／第三次成功短按复用词／逻辑行选择。输入组、Combobox、Command、Sidebar 等借用 InputProps 的包装保留这些值；SelectableStyledText／Typography 通过原 SelectableTextOptions.touch 配置只读选择。长按与键盘／语义菜单共用同一选区、编辑模型和原生会话，行为及取消规则见 UI 规范的文本宿主部分，不在控件中重复识别触点。

TextTouchOptions.selectionHandles 使用 TextSelectionHandleOptions，控制触摸 caret／选区端点的 enabled、radius、hitRadius 与 color，继续沿上述 Props／builder 透传。把手调整和边缘滚动由共享文本宿主执行，复用同一模型、Accepted 裁剪及滚动路径；控件不增加独立手势识别器、焦点或语义节点。单独关闭把手保留短按、多击、长按与键盘／语义选择。

文本输入的 InputProps／TextareaProps／InputOtpProps 及各自 builder 的 `caretBlink: Duration? = None` 默认跟随根系统偏好；`Some(Duration.ZERO)` 保持光标可见。TextFieldStyle 与 InputOtpStyle 的 `caretWidth: Double? = None` 同样交给共享 TextEditHost 解析，显式值是有限正数，单位为逻辑像素。其优先级及 Accepted 几何合同见[UI 规范 §8.3](SCOOP-UI-SPEC.md#83-系统交互偏好)。

InputProps／Input／input 和 TextareaProps／Textarea／textarea 是普通 Component 入口，必须显式接收 TextEditorState。它是唯一可写正文与选区；控件不保存 String binding 副本，onEdited 交付已生效的模型，外部 replaceAll 不回放用户编辑通知。placeholder、enabled、readOnly、invalid、description、fonts、style、theme、focus、direction、alignment、paintCache、caretBlink、policy、projection、copy、labelTarget、group 和当前回调均经 Props 更新；标签关联遵守第 15 节，连接位置遵守第 16 节。direction 为 TextDirection?，None 继承挂载方向，显式值独立于布局方向。默认 caretBlink 为 None，跟随根系统偏好；显式 Some(Duration.ZERO) 保持可见，paintCache 缺省 None。卸载保留外部模型和借用字体。

InputProps／TextareaProps 和对应 builder 的 policy 默认为 textEditPolicy()，直接交给同一 TextEditHost；输入、粘贴、删除及组合最终提交在发布前按 UI 规范第 7.5.1 节处理。onEdited 只观察最终结果，不用作过滤或光标修复；控件不复制策略或历史实现。

InputProps／TextareaProps／InputOtpProps 及其 builder 提供 `contextMenu: TextContextMenuOptions = TextContextMenuOptions()`，默认优先使用平台可接入的系统文本菜单模板。builder 的 `contextMenu { ... }` 更新当前配置，可分别设置 Disabled／StandardNative／PreferSystem、选区外辅助点击的选择策略和标准命令标签。右键与平台辅助点击、菜单键／Shift+F10、只读和禁用状态、菜单目标与生命周期遵守[原生菜单规范 §6](SCOOP-UI-NATIVE-MENUS-SPEC.md#6-文本框内建上下文菜单)。InputGroup、ButtonGroup、Command、Combobox、SidebarInput 直接透传同一输入配置，不创建第二个菜单或编辑模型；OTP 的整组输入共用一个菜单目标，编辑仍经过长度和模式策略。

三类输入 Props／builder 提供 acceptDrops=true，并由上述包装原样传给 TextEditOptions。三平台 TextEditHost 共用 Copy 或完整 Move 的文本／URL 接收，在共享排版中显示临时落点并沿普通编辑策略提交；readOnly、enabled 与该开关共同决定资格，OTP 继续通过同一字符／长度策略。来源 DragDrop 与 Paste 共用导入清洗，原生系统会话和编辑事务见[UI 数据拖放规范 §4、5](SCOOP-UI-DRAG-DROP-SPEC.md#4-文本-copy-接收)。

InputProps／TextareaProps 及 builder 提供 inputPurpose=TextInputPurpose.Normal、softwareKeyboard=true，所有输入包装透传；OTP 的 inputPurpose: TextInputPurpose?=None 按 Digits pattern 选 Digits，其余 pattern 选 Normal，显式值覆盖缺省。保护、原生请求结果及真实遮挡显露见[输入用途规范](SCOOP-WINDOW-TEXT-INPUT-PURPOSE-SPEC.md#3-ui-文本宿主)。用途不替代 OTP 或普通编辑策略。

Input／Textarea／OTP 的 Props 与 builder 另提供 primarySelection=TextPrimarySelectionOptions() 和 automaticTextReplacement=false，InputGroup、ButtonGroup、Command、Combobox、SidebarInput 原样透传。contextMenu.systemServices 与 touch.hapticFeedback 沿共享文本宿主合同；Typography／SelectableStyledText 使用自己的 SelectableTextOptions 配置 PRIMARY。系统服务不绕过 OTP 的字符、长度或导入策略，不对受保护／遮蔽正文进行检查或导出。

三类输入 Props／builder 提供 drag=TextDragOptions()，上述包装透传同一不可变配置。共享宿主实现选区拖出、只读 Copy、受保护用途的默认导出限制、完整 Move 与 SourceRetained 通知；OTP 的清洗／裁剪仍属于同一策略，有损接收不能被报告为完整 Move。drag 与 acceptDrops 独立。

两者增加 `chrome: TextFieldChrome = Framed`，可选 Bare。Framed 保持完整表面；Bare 是实际组合使用的内容模式：沿相同 TextFieldInk／TextEditHost 保留正文、占位、滚动条、输入与描述，去掉外框绘制、边框内缩、圆角、状态环及控件禁用合成层，padding 和文字样式仍有效。主题建议／最小尺寸扣除原边框占用，避免组合后重复增加边框。改变 chrome 不重建宿主或文本连接；调用方负责外层状态外观。Textarea 未显式指定 padding 时逐边取主题 Plain 内缩与按 body 字号／14 缩放的横向 10、纵向 8 的较大值，Input 保持主题内缩。

InputProps／TextareaProps 及 builder 提供 `label: String = ""`，它是持续可见的字段标签，独立于 placeholder；TextFieldStyle／builder 提供 label: SpanStyle?。空 label 不创建标签，也不从 placeholder 猜测字段名称。Standard 主题及 Bare 输入将 label 放在容器前方；Outlined 主题的 Framed 输入在空值且未聚焦时将 label 放在首行位置，聚焦或已有文字（含组合文字）时缩小并移到上边框。首行正文采用 typography.input，浮动标签采用 caption；两侧缺口各留 4 个逻辑单位并随文字缩放。多行标签停在容器顶部，不随内部滚动。浮动标签所需上方留白在两种状态保持不变，切换焦点不改变编辑视口和相邻控件位置。缺口只裁剪边框及状态轮廓，不用不透明色块遮盖背景；RTL 根据最终内容区域的逻辑起点放置。说明文字在 Outlined 下与正文起点对齐，顶部间距保持 4。只读、禁用、错误和焦点状态同步作用于标签；显式 label 样式最后应用。没有显式语义名称或外部 labelledBy 时，label 作为同一编辑器的可访问名称，标签绘制不产生重复语义节点。InputGroup／ButtonGroup／SidebarInput 透传 label；切换主题保留同一 TextEditHost、选择、组合和撤销历史。

projection 默认为 textProjection()，copy 默认为 TextCopyPolicy.Default；Props／builder 直接传给宿主。InputProps／TextareaProps／InputOtpProps 及各自 builder 另提供 `protectedText: Boolean = false`，独立于视觉显隐。受保护用途或内置遮罩默认禁用 Copy／Cut，Input／Textarea 明确 Copy Allow 时复制原文；允许复制不解除用途标记。InputGroup、ButtonGroup、Command、Combobox、SidebarInput 原样透传。切换显隐或保护标记保留模型、选择、历史与 IME 连接，控件不创建另一份显示文档；密码显隐示例必须始终设置 protectedText=true。

Input 固定单行，Tab 导航，无修饰 Enter 调用 onSubmit。Textarea 默认四行、wrap=true、tab=Navigate、submit=PrimaryEnter；rows 为正整数，可明确选择 Insert Tab 或其他 TextSubmitKeys。编辑、Unicode 导航、组合、剪贴板、只读和候选框均委托同一 TextEditHost；不在组件内再映射原生按键或排版文字。

绘制 Element 在构造时通过自己的 ComponentScope 创建 TextEditHost，保证编辑输入、滚动视口、布局失效和 scene 属于同一次挂载。组合组件在 render 中读取 model.inputState 与用于外观的交互 State；后者由宿主的真实 onInteractionChanged 通知更新，默认值不触发补渲染，也不发布宿主或作用域引用。默认字体在 render 中以显式 fonts 优先，否则读取 scope.defaultFonts；默认集合更换保留组件、宿主和编辑模型，再由 Element.update 更新外观。宿主、段落度量缓存及主题 painter 沿各自作用域释放，控件不关闭借用字体。OTP 采用相同的构造与借用合同。

TextFieldStyle 包含 SurfaceOptions、正文／placeholder／description 的 SpanStyle、InteractionStyles、可选选择／非活动选择／caret／marked 颜色、caretWidth 和 ScrollbarOptions。表面使用 Theme 的 Plain 几何和 Background／Foreground 绘制阶段，padding、边框内缩及显式内容效果沿公共 Style 处理。默认选择取强调色的半透明值，caret／marked 取强调色。invalid 仅改变外观，正文合法性由业务决定：默认错误边框和状态环来自 tokens.validation，即使未聚焦也显示；description 使用 palette.destructive.background。明确的局部表面与 validation 覆盖仍优先，focus 只覆盖正常焦点外观，禁用说明使用 disabledText。没有内置验证器或提交阻断。正文区域（背景、文字、边框和状态环）整体应用 SurfaceGeometry.opacity，description 在此层之外。placeholder 始终使用 muted.foreground，再随正文区域合成；局部 placeholder 覆盖仍优先。

TextFieldStyle／InputOtpStyle 及 builder 的 selectionTextColor／inactiveSelectionTextColor 是可选的选区文字覆盖，默认沿主题解析：普通偏好保留原文字，减少透明度把默认选区背景合成到主题背景，高对比度分别采用 primary 与 secondary 的完整背景／文字配对。显式选区背景保留原文字，除非同时明确指定文字覆盖；不替应用的局部配色推导对比度。Input／Textarea／OTP 共用此规则；高对比度或减少透明度时，OTP 的默认槽底色使用不透明主题背景，明确的 surface 覆盖仍优先。偏好和文字缩放热切换保留同一编辑模型、选择和撤销历史。

TypographyProps 与 builder 的 `selection: SelectableTextOptions? = None` 表示从当前有效主题取得上述默认选区配色；Some 使用应用完整的选项。根偏好、显式主题和基础主题更新沿普通 render 依赖解析，公开选项仍转交同一 SelectableTextHost；不另建选择状态。

有界宽度占满父约束，无界宽度使用显式 SurfaceOptions.suggestedSize.width，缺省 240，再满足主题 minimumSize。Input 一行、Textarea rows 行的建议高度使用同一字体与正文样式下真实空段落的行高，合并 padding、边框和主题建议／最小高度，再按父约束收敛；不以字符数估算布局。Host 每帧只按最终内视口测量一次，基线来自该布局并加实际内容偏移。description 作为普通 Label 在边框外下方按同宽约束测量，不作为输入正文或滚动内容。

Textarea 的 scrollbars 默认为 Auto，可选 Always／Hidden，scrollbarBehavior.placement 默认 Gutter，可显式切换 Overlay。占位、End 方向、双轴角部与显露留白采用 §6.2 的统一规则；wrap=false 时允许横条，wrap=true 只允许竖条。Auto 只在原始正文溢出时显示，Always 允许零范围外观，Hidden 不预留。复用已有 ScrollBarControl 与宿主本帧 scrollSnapshot，只有宿主持有 ScrollViewport。条的滚动和输入沿既有残量、捕获及成功几何规则；Input 只水平显露，不绘制滚动条。

外框留白使用不参与 Tab 的区域，在正文之前放置；点击留白把焦点交给同一宿主，不建立第二个文本连接。正文区域仍执行普通定位和选择。主题／明暗、描述、只读或模型替换更新保留控件挂载；编辑模型替换按 TextEditHost 的旧组合／连接收尾规则生效。模态、虚拟项固定、外层显露和绘制缓存只沿框架既有能力组合。

验收覆盖实际 Input／Textarea 的外部更新、模型／字体更换、说明与主题状态、正常和无效表面、只读／禁用、留白聚焦、Tab／提交、长文滚动条，以及模态 IME 取消和虚拟编辑项保留。原生窗口行为使用 scoop.test，与纯编辑事务和主题像素用例分层验证。

## 10. Image、Path、SVG 与图标展示

`imageView(image, naturalSize, configure)` 和 `pathView(path, viewBox, configure)` 返回普通 Element 描述，对应 ImageViewProps／ImageView 与 PathViewProps／PathView；ChildrenBuilder 提供同名的追加成员。构造只保存输入，不访问文件、网络、挂载或取得资源所有权。

Image 的 naturalSize 是明确的正有限逻辑尺寸，像素密度由像素尺寸与该值的关系给出。Path 的 viewBox 是有正有限尺寸的图形坐标矩形，可额外指定 naturalSize，缺省使用 viewBox.size。测量以自然宽高比在父最大约束内收缩，再服从父最小／紧约束；不会按根 DPI 再乘一次尺寸。

两种 builder 均提供 fit: ContentFit=Contain、alignment: Alignment=Center／Center、clip=true 和 key；Image 另有 sampling=Linear、opacity=1，Path 另有 naturalSize=None 和 paint=Paint()。fitContent(naturalSize, bounds, fit, alignment, direction) 公开同一纯几何算法：Contain 等比包含，Cover 等比覆盖，Fill 使用完整目标矩形，None 保留自然尺寸。零宽／高目标返回空目标；对齐的水平 Start／End 依 LayoutDirection 解析，图片和路径本身不镜像。clip=true 时只裁到布局框，false 允许明确的内容溢出。

Path 按 viewBox 原点和平移／缩放映射到目标矩形，stroke 与路径一起变换。Image 使用现有 graphics 绘图与采样合同。两者借用输入资源，更新或卸载不关闭调用方的 Image／Path；持有者必须在使用期间保持它们打开，关闭资源的错误沿普通绘图失败路径处理。替换内容通过 Props，绘制读取本轮输入，不跨更新保留旧资源缓存。展示本身不创建 InputArea、焦点、计时器或加载状态；加载／失败／重试属于应用或后续控件组合。


imageView 接受借用的 ImageRegion。animatedImageView 接受借用的 FrameSequence 和显式 naturalSize，复用图片的 fit、alignment、sampling、opacity、clip、key 和语义，playing 默认 true。每次挂载拥有独立播放器，换帧只失效绘制，换序列从头播放。ComponentScope.framePlayer 支持自绘消费者。[帧视图](../graphics/atlas/DESIGN.md#4-播放器与-ui-展示)

### 10.1 SVG 与 Icon

`svgView(document, configure)` 提供 SvgViewProps／SvgView，借用 `scoop.graphics.svg.SvgDocument`。SvgViewBuilder 包含 naturalSize=None、fit=Contain、alignment=Center／Center、clip=true、options=SvgDrawOptions() 和 key。自然尺寸依次取显式 naturalSize、文档 intrinsicSize、有效 viewBox.size；均不存在时报告参数错误。布局和外部 fit 使用本节的公共几何；绘制直接调用 Canvas.drawSvg，不再次平移／缩放 viewBox。卸载或替换 View 不关闭借用文档。

`icon(asset, configure)` 提供 IconProps／Icon，在实际挂载时解析 SvgAsset.source。同一来源的重新配置复用文档，来源变化时先解析成功再关闭旧文档；卸载释放当前文档。构造 View 不解析，没有全局 DOM 缓存。IconBuilder 包含 size=24、color=None、strokeWidth=2、absoluteStrokeWidth=false、theme=None 和 key。缺省颜色跟随当前主题的操作文字颜色，显式 color 优先；`ActionContentStyle.icon(asset, configure)` 先应用该样式的 iconSize 与 text.color，再执行调用方覆盖。

图标按自己的自然宽高比等比居中放入受父约束限制的方框；没有自然大小时可使用有效 viewBox。size 和 strokeWidth 必须有限非负，零目标不绘制。普通 strokeWidth 使用根图形坐标。absoluteStrokeWidth 保持逻辑单位线宽，适用于具有可解析自然尺寸、且根 viewport 与 viewBox 宽高比一致的图标；无 viewBox 时使用自然尺寸坐标。无法确定单一等比比例时报告参数错误，不将该选项解释为任意 SVG 的 vector-effect。Lucide 的固定 24×24 资源满足此条件。

ChildrenBuilder 提供 svgView 与 icon 追加成员。两种展示均不创建输入、焦点或时钟；方向性图标由调用方按 LayoutDirection 选择或变换，普通图标不自动镜像。内部默认图标使用 `scoop.icons.lucide` 的同一资源；旋转和交互仍沿所属控件的现有实现。

## 11. 操作变体、Badge 与 Spinner

ButtonProps／ContentButtonBuilder 增加 variant: ButtonVariant = Default、size: ButtonSize = Default。ButtonVariant 为 Default／Outline／Secondary／Ghost／Destructive／Link；ButtonSize 为 Xs／Sm／Default／Lg／IconXs／IconSm／Icon／IconLg。Default 与派生变体由 ButtonStyle.kind 选择基础表面；Button 的 Outline 使用主题 OutlinedAction 表面的尺寸、颜色、边框、焦点及投影，size 在所选表面上解析，随后依次应用显式 surface／text 及适用的 states；明确的局部覆盖优先。状态解析只消费公共 token、mode 和几何，不判断主题实现类型。

Default 保留所选主题部件；Button Outline 保留主题 OutlinedAction 部件及其交互采样，不另套固定的深色填充或覆盖其标签颜色；Badge Outline 仍使用透明背景与 border 边框，hover 使用 muted；Secondary 使用 secondary，Button hover 以 OKLCH 混入 5% foreground；Ghost 无底色、hover 使用 muted（Dark alpha 0.5）；Destructive 使用 destructive 的 0.1／0.2 alpha 底色及同色文字，Dark 为 0.2／0.3；Link 无底色与可见边框，使用 primary 文字，hover 时给文字入口加下划线。Destructive 的普通焦点边框 alpha 0.4，环 Light／Dark alpha 0.2／0.4，宽度与外扩沿主题 validation。invalid 优先于普通焦点，显式局部外框／状态环覆盖仍有效。无整体禁用衰减（disabledOpacity 截取后为 1）的主题，派生变体使用 disabledText，并将底色与 muted 等量混合；Default 与 Button Outline 保留主题部件自身的禁用颜色；采用整体衰减的主题保留未衰减颜色，避免重复衰减。颜色过渡沿现有 hover／press 采样并使用主题的预乘 alpha 插值；Badge Outline／Secondary／Ghost 的 pressed 在 hover 背景上混入 8% background.foreground，Destructive 的 pressed alpha 为 Light 0.3／Dark 0.4，Link 保持透明。按下与悬停使用不同终点，松开后返回当前悬停或普通状态。Secondary 的 OKLCH 色彩混合只服务此处 hover 预设，不引入 CSS 解析器。

上述派生颜色描述普通偏好。高对比度下，Button／Badge 的非 Default 变体、Toggle 和 Tabs 使用当前主题的完整语义前景／背景配对，不再对已解析的颜色套固定 alpha 或混入其他配对的文字颜色；稳定状态的启用文字保持至少 7:1、禁用文字至少 4.5:1。Switch 的关闭轨道与 thumb 保持至少 3:1，开启时采用 primary 配对。Slider 的 thumb、Sidebar 的标题和两者默认焦点外观同样采用已解析颜色，默认焦点环至少 2 个逻辑单位，包括文字缩小的情况。减少透明度把这些控件派生的半透明底色和装饰合成到其已知主题表面；完全透明的无填充保持无填充。应用显式的 surface／text／thumb／states 覆盖仍在默认解析之后生效，不修改输入、逻辑焦点、语义或模型。

以 Nova 32 高表面为基准，Xs／Sm／Default／Lg 建议高 24／28／32／36，对应文字字号 12／12.8／14／14，图标尺寸 12／14／16／16，内容间距 4／4／6／6；其他主题按基础建议高和操作字号等比例派生。Icon 四尺寸取对应边长，图标为 12／16／16／16，无文字专用水平留白；正常父约束、内容最小需求及显式局部尺寸仍优先，不能裁掉放大后的字体。各尺寸保留所属主题表面的圆角，并按实际边界归一化；局部 corners 可覆盖。禁用清除交互过渡，但不清除 invalid。

新增 `button(content: (ActionContentStyle) -> View, onClick, configure: ContentButtonBuilder.() -> Unit = {})` 及同名 ChildrenBuilder 成员。ActionContentStyle 是完整不可变值，包含 text: TextStyle、iconSize: Double、spacing: Double、interaction: InteractionVisual、underline: Boolean；回调只在组件 render 中构造内容，接收当前主题、变体、尺寸及局部文字覆盖的结果。它不注入子树 Context，不克隆 View。既有任意 View 与 StyledText 保留自身样式；需要自动适配的图标／Spinner 使用此入口显式消费尺寸和颜色。

LabelProps／LabelBuilder 增加 underline: Color? = None。它是纯绘制装饰，使用 ParagraphHost 的实际文字选择区域在每行底部绘制 1 单位线条，既不改正文／测量也不添加输入。Button 的 Link 文字入口在 hover 时提供该装饰；显式 Label 下划线优先。

### 11.1 Badge

`badge(text: String, configure: BadgeBuilder.() -> Unit = {})`、StyledText 对应 StyledBadgeBuilder、View 与 `(ActionContentStyle) -> View` 对应 ContentBadgeBuilder；ChildrenBuilder 有同名真实成员。BadgeProps／Badge 是普通组件，content 复用 ButtonContent，onClick: (() -> Unit)? = None、variant=Default、enabled=true、invalid=false、style: ButtonStyle=buttonStyle()、theme=None、focus=FocusOptions()。builder 另有 key；文字 builder 有 fonts，Styled 另有 settings／inlines。

六种变体与 Button 同名；Badge 为 20 建议高、12／16 文字、12 图标、4 间距、8 水平与 1 垂直内缩、胶囊圆角，按主题操作字号缩放并受真实内容和父约束限制。Secondary 的动作 hover 使用 secondary 背景 alpha 0.8；Outline 明暗均使用 border 边框，Outline／Ghost 的动作 hover 文字使用 muted.foreground；Destructive 动作 hover 使用 destructive alpha 0.2／0.3（Light／Dark）。pressed 反馈和局部覆盖顺序与 Button 相同。

无 onClick 时为被动展示，不建立 Press 或 Tab 目标，不拦截内容中的独立动作；自身不产生 hover／pressed 状态。有动作时复用同一 Press 和焦点规则，读取最新回调，一次激活只执行一次。onClick 有无变化按普通子树替换规则建立／撤销行为；disabled／卸载取消未完成序列。Link 只提供样式，不自动打开 URL。

### 11.2 Spinner

`spinner(configure: SpinnerBuilder.() -> Unit = {})` 与 ChildrenBuilder.spinner 返回普通 SpinnerProps／Spinner 组件。字段为 size: Double? = None、color: Color? = None、running: Boolean = true、period: Duration = Duration.seconds(1L)、theme: ThemeSource? = None；builder 另有 key。size 为有限非负逻辑尺寸，None 使用操作字号的 16／14；color=None 使用当前操作文字颜色。尺寸为零合法且不请求动画帧，period 必须大于 ZERO。

图形采用 scoop.icons.lucide.loaderCircle 的原始 SVG，保存来源与许可证；解析文档由挂载作用域持有，不逐帧分配。rotation 使用 scope.animation、线性 Tween 与 Repeat.Restart，running／period／减少动态变化才调整动画，普通刷新不重启。停止或 Reduced 显示静态图形且不请求帧。Spinner 在成功帧后用自身图形范围与 Canvas.localClipBounds 的保守交集设置该 Animatable.isFrameEnabled，实际零尺寸或透明图形也不请求帧；滚回视口沿同一时间轴恢复，不扫描离屏子树或建立定时器。虚拟保留、窗口隐藏和卸载继续沿已有动画组与 Surface 参与规则处理；局部开关不越过所属组的资格。它没有计时线程、后台任务或全局状态；父控件通过 ActionContentStyle 显式传入大小与颜色。

## 12. 内容面板、分隔线与比例布局

### 12.1 类型化内容与公共组合

Card、Alert、EmptyState 的必需 body 是 View。标题／说明使用 `PanelContent.Label(LabelProps)／Custom(View)`，可分别提供纯文字、StyledText 或完整 View；普通文字接受根的字体与当前角色样式，StyledText 和显式 baseStyle 保留自身样式，Custom 不被检查或修改。三个 builder 的 title／description 成员各有 String、StyledText、View 重载，直接赋入 None 撤销该可选区；fonts、theme、style、key 的约定与现有控件一致。PanelBuilder 仅复用这些实际消费者及第 17 节 Item 的字段和成员，不建立插槽注册表或挂载树上下文。

无内容的可选区域不产生节点、间距或边框。各区域有稳定的局部 key；移除 header／description／action 等相邻区域，或窄宽换行，不重新挂载仍存在的 body 与其状态。header、action、footer、media 等 View 都是调用方内容，既不克隆，也不偷偷增加输入行为；root 的显式 theme 只用于自身表面与便利文字，任意子 View 保留自己的主题选择。构造和配置只发布描述，字体、Path 和 painter 的所有权仍沿第 7 节。

Card 头部及 Alert 的正文／动作布局在有限宽度下优先并排：动作使用自然宽度，正文取得余量；余量不足当前正文字号的 8 倍时，动作移到下一行的逻辑末端。无界宽度按两者自然尺寸排列。两种布局均使用同一子树、方向和最终测量，不以窗口宽度猜测 CSS breakpoint，也不裁掉长动作。

### 12.2 Card

`card(content: View, configure: CardBuilder.() -> Unit = {})` 创建 CardProps／Card。除公共 title／description、fonts／theme／style 外，字段为 header／action／footer: View? = None、size: CardSize = Default、headerSeparator: Boolean = false；CardSize 为 Default／Sm。builder 的 header／action／footer(View) 写入对应字段；同名 ChildrenBuilder.card 追加一次。

Nova 下 Default／Sm 的区域间距和内缩分别为 16／12，随 body 字号相对 14 缩放。header 中自定义内容、标题和说明按 4 间距排列，action 位于逻辑末端；标题 Default 为 16／22、Sm 为 14／19.25，使用操作字重，说明为 body 与 muted.foreground。body 独立左右内缩；footer 存在时使用同样内缩、顶边分隔线和 muted 背景 alpha 0.5，根不再重复加尾部内缩。headerSeparator 仅在实际 header 存在时添加底边与对应留白。

表面使用 card 配色、large 圆角、foreground alpha 0.1 的 1 单位边线及内容裁剪。style 最后覆盖。header、body、footer 的可组合边界由明确的 View 槽表达，不为每一层无行为的容器另建持久组件。

### 12.3 Alert

`alert(content: View, configure: AlertBuilder.() -> Unit = {})` 创建 AlertProps／Alert。额外字段为 variant: AlertVariant = Default、icon／action: View? = None；AlertVariant 为 Default／Destructive。icon／action(View) 为真实 builder 成员。

表面为 card 背景、border 边框和 medium 圆角，水平／垂直内缩为 10／8；图标在逻辑起端，与正文间隔 8、向下偏移 2，正文标题、说明和 body 之间间距 2。标题使用操作字重；Default 的说明使用 muted.foreground，Destructive 的标题使用 destructive.background、说明使用其 alpha 0.9。尺寸随 body 字号缩放，动作窄宽行为见 12.1。任意内容保持自身文字或图标颜色，便利文字随 variant 更新。Alert 是静态内容，不创建焦点、计时器、关闭动作或弹层。

### 12.4 EmptyState

`emptyState(content: View, configure: EmptyStateBuilder.() -> Unit = {})` 创建 EmptyStateProps／EmptyState，保留 UI.empty() 的原含义。额外字段为 header／media: View? = None、mediaVariant: EmptyMediaVariant = Default、outlined: Boolean = false；EmptyMediaVariant 为 Default／Icon。header／media(View) 写入对应字段。

根使用 large 圆角、24 内缩和 16 区域间距；有限父宽下占满可用宽度，无界时使用自然宽度。header 中 media、自定义 header、title、description 按 8 间距排列，media 后另留 8，标题为 14 的操作文字，说明为 14／22.75 的 muted 文字。header 和 body 分别限制为 384 建议宽并在可用宽度中居中；父宽更小时正常收缩换行，不强制最小 384。Icon media 使用 32 方形、medium 圆角和 muted 背景，Default 保留内容自然尺寸。这些尺寸按 body 字号相对 14 缩放。

outlined 提供 1 单位、3 开／3 间隔的圆角虚线，默认关闭；显式 style.border 覆盖该预设，可改实线或清除边框，style.background 可设置背景。虚线由已有 Path／PathMeasure 生成有限段并按最终尺寸／圆角缓存，只在几何变化时重建，卸载关闭；不引入绘制后端或周期任务。面板自身不参与输入，body 中按钮、文本选择或表单保持原行为。

### 12.5 Separator

`separator(configure: SeparatorBuilder.() -> Unit = {})` 创建 SeparatorProps／Separator，字段为 axis: FlexAxis = Horizontal、length: Double? = None、thickness: Double = 1、color: Color? = None、theme: ThemeSource? = None；builder 另有 key。length／thickness 必须有限非负，零表示空线。默认颜色使用当前 border。

length=None 使用父约束该轴的有限上限；无界时使用该轴下限，不虚构自然长度。父约束决定最终外框，线条保持指定 thickness 并在交叉轴居中；父交叉尺寸不足时收窄到可用值。只绘制逻辑坐标中的矩形，由 Canvas 应用一次 DPI，不创建 InputArea。

### 12.6 AspectRatio

`aspectRatio(content: View, ratio: Double, configure: AspectRatioBuilder.() -> Unit = {})` 创建 AspectRatioProps／AspectRatio；ratio 必须有限且严格大于零，builder 字段为 clip: Boolean = true、key。ratio 为宽／高。

有有限最大宽时优先用该宽推算高度，再受有限最大高限制；只有有限最大高时反向推算宽度。两轴无界时用内容自然尺寸求能包含它的比例外框。随后在不越过最大值的前提下满足可兼容的最小值；比例与父约束不可同时满足时，父约束优先，不报告比例配置错误。计算出的实际尺寸必须有限；不可表示的几何正常报参数错误。

实际子项最后按外框紧约束测量并放在原点；空尺寸合法。clip=true 裁剪同一外框，clip=false 允许内容自身的显式溢出。图片继续使用 ImageView 的 Contain／Cover，AspectRatio 不复制图像适配、读取像素或预乘 DPI。

## 13. 头像与加载状态

### 13.1 Avatar 与头像组

`avatar(fallback, configure: AvatarBuilder.() -> Unit = {})` 的 fallback 接受 String、StyledText 或 View，按 PanelContent 保存。AvatarProps 的其余输入为 image: AvatarImageState = Empty、size: AvatarSize = Default、badge: AvatarBadge = None、fonts／theme、style；builder 另有 key。AvatarSize 为 Sm／Default／Lg，对应 Nova 24／32／40，按 body 字号相对 14 缩放；回退文字分别为 12／14／14，使用 muted 前景，普通文字居中。

AvatarImageState 为 Empty／Loading／Failed／Ready(Image)。前三种状态都显示当前 fallback，Ready 使用同一 ImageView 的 Cover；资源由调用方装载并拥有，状态和图片替换不关闭借用 Image，不创建下载任务、重试或定时器。已关闭的 Ready 图片沿 ImageView 的普通资源错误处理，不偷偷改写业务状态。默认背景仅在 fallback 时使用 muted，外框为圆形裁剪和 1 单位 border；默认边框在 Light／Dark 下分别用 Darken／Lighten 混合，显式 style.border 覆盖或清除它，其他局部装饰也继续有效。父约束决定最终外框，圆角使用实际短边的一半。

AvatarBadge 为 None／Dot(Color?)／Content(View, Color?)。builder 的 badge(color: Color? = None) 和 badge(content: View, color: Color? = None) 写入对应值。标记位于逻辑末端底部，Sm／Default／Lg 的边长为 8／10／12，使用 primary 背景和 2 单位 background 外环；Sm 仅显示圆点，Content 的 View 不呈现。它没有额外输入行为，调用方内容也不被克隆或增加动作。

`avatarGroup(size: AvatarSize = Default, configure: AvatarGroupBuilder.() -> Unit)` 收集 avatar 的三个 fallback 重载和 count(Long)／count(View) 成员；size 是条目配置的初始尺寸，显式条目 size 可覆盖。count 的数值必须非负，默认文字为 `+N`，使用组 size 与 muted 颜色。组不推断缺失人数、不截断数据。每项使用稳定 key，后项绘制在前项之上；默认重叠 8，方向只改变逻辑排列。overlap 可配置为有限非负逻辑长度，每个接缝最多重叠相邻较小项的宽度，位置不倒退。组在每项外绘制 2 单位 background 环，布局保留最外侧环的 2 单位空间；空组尺寸为零。组和条目均不增加选择或 roving 导航语义。

### 13.2 Skeleton

`skeleton(configure: SkeletonBuilder.() -> Unit = {})` 和 `skeleton(content: View, configure: SkeletonBuilder.() -> Unit = {})` 创建同一个 SkeletonProps／Skeleton。字段为 content、loading: Boolean = true、animated: Boolean = true、shape: SkeletonShape = Rectangle、width／height: Double?、period: Duration = 2 秒、color: Color?、theme；builder 另有 key。无内容入口以 empty() 为正文并默认 height=16；显式内容入口默认 height=None。width 默认 None，两入口可显式覆盖；所有明确尺寸必须有限非负，period 必须严格为正。

width=None 使用有限父宽，否则使用内容自然宽度；height=None 使用实际内容高度。内容在两种 loading 状态下均按相同约束测量；loading=true 时不放置或呈现内容，只画占位，内容不能命中或保持活动焦点。loading=false 时放置原内容并停止占位动画，保留该子树及业务状态，不在切换时重建正文。Rectangle 使用 small 圆角和整个外框；Circle 在外框中居中绘制短边为直径的圆。默认颜色在 muted 背景中混入 12% background.foreground，使明暗主题的脉冲都具有可见对比度；显式 color 保留原值。

默认脉冲周期为 2 秒，透明度从 1 到 0.5 再回到 1，两个半周期使用 cubic-bezier(0.4, 0, 0.6, 1)。animated=false、loading=false、Reduced、透明、零尺寸或不可见时不留下循环帧需求；静态占位使用完整透明度。

### 13.3 Progress

`progress(value: Double?, configure: ProgressBuilder.() -> Unit = {})` 创建 ProgressProps／Progress；另有 Double 便利重载。None 表示未知进度，Some 表示确定值；min／max 默认为 0／100，与 [Base UI Progress](https://base-ui.com/react/components/progress) 的值模型一致。minimum／maximum 必须有限、差值有限且 maximum>minimum；确定值必须有限，显示位置通过现有 RangeSpec 钳制到 0～1，不反写调用方的值。控件不创建任务、轮询或完成回调。

builder 提供 minimum／maximum、label／valueLabel: PanelContent?、showValue: Boolean = false、thickness: Double?、indicatorColor: Color?、style: StyleOverride、transition: StyleValue<AnimationSpec?> = Inherit、period: Duration = 2 秒、fonts／theme／key。label／valueLabel 有 String、StyledText、View 成员；valueLabel 优先于 showValue。showValue 生成取最近整数的百分比，未知进度显示省略号；调用方可用自定义文字承担本地化和业务格式。

可选 label／value 在轨道上方，分别使用 action 与 muted body 文字，位于逻辑起端／末端；窄宽时允许换行，不叠字，区域间距为 12。轨道填满有限宽度，无界时自然宽度为零，默认高 4、muted 背景、圆角为半高，指示使用 primary。尺寸按 body 字号缩放，明确 thickness 必须有限非负。style 仅覆盖轨道装饰；指示始终裁剪到同一轨道几何，RTL 从右侧增长，不镜像图像或文字。

确定值首次挂载直接显示当前值，后续更新默认使用主题 selection 动画；transition 可显式替换或禁用，并最终服从 Reduced。未知进度使用占轨道 30% 的移动段，以 period 沿逻辑方向穿过轨道；Reduced 下在轨道中央静态显示该段。确定／未知切换停止前一种动画，最新 Props 决定当前目标，不创建另一份业务进度状态。停止、隐藏、离屏和卸载的帧资格遵守 13.4。

### 13.4 可见动画与资源

Spinner、Skeleton 与 Progress 复用 scope-owned Animatable 的循环和可见性处理。成功帧按图形范围与当前 Canvas clip 的保守交集设置既有 isFrameEnabled；未知 Progress 使用整个轨道作为可见范围，避免移动段暂时出界后永远停住。窗口隐藏、未呈现子树和卸载继续由已有 Surface／ComponentScope 处理。失败帧不发布新的可见资格，离屏暂停不改写原时间轴；恢复后沿原时钟求值。控件不增加全局动画管理器、独立 timer 或新的调度入口。

## 14. Typography 与快捷键提示

### 14.1 文字角色与段落

`typography(text: String, role: TypographyRole = P, configure)`、StyledText 重载及 `typography(role: TypographyRole = P, configure: TypographyTextBuilder.() -> Unit)` 创建 TypographyProps／Typography。角色为 H1／H2／H3／H4／P／Blockquote／InlineCode／Lead／Large／Small／Muted。当前设计采用 [Typography 的明确角色](https://v3.shadcn.com/docs/components/typography)，不引入 Typeset、Markdown 解析或代码块。

默认尺寸按主题 body 字号相对 14 缩放，使用其字体族和当前语义前景：H1 为 36／40、800，H2 为 30／36、600，H3 为 24／32、600，H4 为 20／28、600；标题字距为字号的 -0.025。P 为 16／28、400；Blockquote 为 16／24、斜体；InlineCode 为 14／20、600、monospace；Lead 为 20／28、muted 前景；Large 为 18／28、600；Small 为 14／14、500；Muted 为 14／20、muted 前景。没有浏览器视口断点，H1 的更大字号由显式文字覆盖表达。段落外间距由父布局决定，不推断相邻节点或 CSS margin collapse。

H2 带底边 1 和底部留白 8；Blockquote 带逻辑起端边 2 和留白 24；InlineCode 使用 muted 背景、small 圆角、水平 4.8／垂直 3.2 留白。尺寸随正文密度缩放，H2 的细线保持 1；所有装饰可用 style 覆盖。InlineCode 先取自然宽，再在父约束内换行／收缩，不占满段落为行内对象提供的最大宽度；基线包含实际垂直留白。普通文字使用角色基础样式；StyledText 保留原基础样式与片段，显式 textStyle: TextStyle 覆盖最终基础样式，不重写嵌套 span。

builder 公共字段为 fonts／theme、textStyle、style、settings、selectable: Boolean = true、selection: SelectableTextOptions? = None、focus、actions／decorations、onSelectionChanged、inlines、key；settings／textStyle／style／focus 提供对应接收者配置。选择模式直接使用 SelectableStyledText，非选择模式使用 Label。文字更新、方向、主题与局部样式更新沿现有文本宿主保留合法选区；没有额外编辑文档或剪贴板实现。选择以各个实际段落为边界，不建立跨段落文档模型。

TypographyTextBuilder 另有 text、add(TextSpan)、span、code(String, InlineKey)、inline(InlineKey, View, alternateText, configure)。code 创建带真实大小、基线和圆角背景的非选择 InlineCode 子 View，作为原段落内的一个行内对象参与排版／选择，复制时使用原代码文字；不会给子 View 再创建选择宿主。明确 key 保持行内对象身份，默认 code key 按声明位置生成；重复 key 沿 StyledText 规则报错。其他行内 View 也通过现有 InlineView 测量、命中和替代文字合同处理。range action 的位置始终是 StyledText 的 UTF-8 字节位置，行内对象占 U+FFFC 的三个字节。

### 14.2 列表与文字表格

`typographyList(configure: TypographyListBuilder.() -> Unit)` 收集 `item(String／StyledText／View, key = Position)`。普通项使用 P，可选择和换行，圆点使用同一正文基线；内容起端缩进 24、项间距 8，随密度缩放。View 可组合嵌套列表或其他内容，容器不检查其内部结构。builder 提供 fonts／theme／key；显式条目 key 保留挂载身份。

`typographyTable(configure: TypographyTableBuilder.() -> Unit)` 收集 header／row 接收者，行 builder 用 cell(String／StyledText／View) 按顺序添加单元格。header 至多一行且必须先声明，row 可指定稳定 key。所有行列数必须相同且非零；空表合法，返回零自然尺寸。columns: Array<GridTrack>? 默认 None，由实际列数生成等分 Fraction(1)；明确 columns 必须覆盖所有列，直接复用 Grid 的轨道规则。有界默认列共享可用宽度，无界则从各列真实内容取得自然尺寸；所有行共享同一 Grid，长文字换行决定实际行高。

表格普通文字为 16／24，表头为 700；单元格水平留白 16、垂直 8、边线 1，接缝只画一次，偶数正文行使用 muted 背景。列顺序、起端对齐和单边线随 RTL 转换，不镜像文字。builder 提供 fonts／theme／key；单元格的 StyledText 和 View 保留明确样式或行为。本入口只负责静态文字排版；P7 的 Table／DataTable 另行提供完整表格部件和交互，不把这里的文字组合计为 P7 已完成。

### 14.3 Kbd 与 KbdGroup

`kbd(content, configure: KbdBuilder.() -> Unit = {})` 接受 String、View、ShortcutChord 或 ShortcutLabel，创建 KbdProps／Kbd。builder 提供 fonts／theme、textStyle: TextStyle?、style、key。默认使用 muted 颜色对、small 圆角，最小宽与高度 20、水平留白 4，文字 12／16、500；数值按 body 字号相对 14 缩放。宽度来自内容自然测量并满足父约束，不把普通 Label 的有限段落宽当作键帽的自然宽。

ShortcutChord 在挂载后通过 ComponentScope.nativeWindow.shortcutLabel 取得当前平台／键盘布局的 parts 与 separator，单键帽按原顺序连接。`kbdGroup(chord／label, configure: KbdBuilder.() -> Unit = {})` 为各 part 分别创建键帽，并在 separator 非空时绘制原分隔文字；顺序始终按平台标签保持 LTR，外层布局可为 RTL。显式 ShortcutLabel 使用调用方已有结果。后续 Props 或主题更新重新查询当前窗口标签；没有键盘布局轮询或自动绑定注册。

`kbdGroup(configure: KbdGroupBuilder.() -> Unit)` 则收集普通 ChildrenBuilder 子项，以中心交叉对齐和默认 4 的 spacing 排列，支持组合快捷键、说明文字或自定义键图标；spacing 必须有限非负。Kbd 自身只绘制，不创建 Press、焦点或快捷键注册。实际动作与提示由调用方复用同一个 ShortcutChord；嵌入 Button、文字行内对象或其他区域不改变其事件归属。资源沿普通 Label／Frame 与作用域管理，借用字体不关闭。

## 15. FieldLabel 与控件关联

`FieldTarget()` 是标签使用的稳定窄句柄；`isAttached` 表示存在尚未卸载的控件关联，`isEnabled` 表示该关联的当前 enabled 输入。它不暴露组件实例或任意调用入口，也不替代 FocusHandle。一个句柄同时只能关联一个已挂载控件；重复绑定报告普通参数错误。InputProps／TextareaProps／CheckboxProps／SwitchProps 及对应 builder 提供 `labelTarget: FieldTarget? = None`。控件作用域拥有关联，更新 Props 时更新目标及动作，替换或卸载解除旧关联；多个标签可以使用同一个目标。

`fieldLabel(text: String, target: FieldTarget, configure: FieldLabelBuilder.() -> Unit = {})` 及 StyledText／View 重载创建 FieldLabelProps／FieldLabel，ChildrenBuilder 有同名成员。Props 的 content 为 FieldLabelContent.Text(LabelText) 或 Custom(View)；builder 提供 fonts／theme、textStyle: SpanStyle?、settings: ParagraphStyle?、style: StyleOverride、key。文字使用现有 Label 排版，不可选择，不增加 Tab 停靠点。普通文字以当前 body 字体族、14／14、500 和 foreground 为基础，尺寸按 body 字号相对 14 缩放；StyledText 保留明确基础样式和片段，textStyle 覆盖基础样式。Custom 保留完整 View 及自身样式，标签只提供原有指针关联，可包裹含控件的 choice card；子控件消费的点击不再次触发标签动作。无关联或目标禁用时整体透明度为 0.5，局部装饰仍由 style 表达；原有 label 保持纯文本用途。

标签的指针操作复用非聚焦区域上的 Press，正常取消拖出、取消序列和被子动作消费的点击。激活时检查标签与控件属于同一窗口、双方仍在当前输入域、控件 enabled 且实际区域可聚焦；未挂载、禁用、隐藏、未放置、域外或旧关联均不触发动作。Input／Textarea 只按 Pointer 来源请求焦点，保留文本、选区及只读语义；Checkbox／Switch 请求焦点后执行与自身相同的一次选择动作，读取最新 Binding。FocusOptions 被替换后使用当前 FocusTarget.handle；不合成键盘／指针事件。标签目标或实际关联在按下期间改变时取消该次点击，不把旧按压转交新控件。作用域收尾不关闭借用目标或向已退役控件发起请求。

FieldLabel 的 Props／builder 提供 `semantics: ComponentSemantics = ComponentSemantics()`。它拥有 Group 语义节点，合并自己的纯静态标签，保留 Custom 中的独立交互后代；覆盖名称不改写子内容或指针动作。Group 的 enabled 与实际标签输入区域一致，目标未绑定或禁用时，子按钮也报告不可用，文字仍可阅读。FieldTarget 同时登记这些实际节点，已接入默认语义的 Button、Checkbox、Input／Textarea 从原 FieldLink 取得 labelledBy。多个独立标签按关联登记顺序提供文字，稳定挂载重排不改变既有关联顺序；需要完整自定义名称时使用控件的显式 name。注释节点、控件或目标替换／卸载时更新关系，不复用退休引用；跨窗口关联保留原指针规则，但不导出跨窗口语义引用。

相同 FieldTarget 也可登记第 23 节的说明和错误节点。控件每类显式非空关系优先于该类自动关系，显式 name／description／error（包括空串）继续优先于关系解析。关系变化在普通逻辑更新中刷新现有控件节点，不要求布局、绘制、焦点或用户动作；正文变化沿已有引用依赖更新名称和说明。关联资源由注释的挂载拥有，FieldTarget 只借用活跃资源，不保活已卸载组件。

独立 Checkbox／Switch 与 FieldLabel 横排组合时，示例采用 `row { alignment = CrossAlignment.Center }`，把标记及其留白与标签的紧行高放在同一垂直中心；不改变 Row 的通用默认对齐，也不去掉控件的焦点留白。NumberBox、TimePicker 和 ColorPicker 的 Gallery 选项行使用这一组合。

## 16. ButtonGroup

`buttonGroup(configure: ButtonGroupBuilder.() -> Unit)` 创建 ButtonGroupProps／ButtonGroup，ChildrenBuilder 提供同名成员。根字段为 entries: Array<ButtonGroupEntry>、axis: FlexAxis = Horizontal、fonts／theme: None、style: StyleOverride = styleOverride()；builder 另有 key。ButtonGroupEntry 保存明确的 ButtonGroupContent、key: ViewKey = Position 和 layout: FlexItemOptions = FlexItemOptions()。ButtonGroupContent 区分 Button(ButtonProps)、Input(InputProps)、Text(PanelContent, FontCollection?, StyleOverride)、Separator(Color?)、Custom((GroupPosition) -> View)、Plain(View)、Nested(View)，不检查或克隆不透明 View。空组自然尺寸为零。

builder 的 button 提供现有四种内容重载及相同配置，input 接收 TextEditorState／InputBuilder，text 接受 String／StyledText／View 和 ButtonGroupTextBuilder（fonts、style、key）。separator(color: Color? = None, key = Position) 创建内部接缝；item(render: (GroupPosition) -> View, key = Position, configure: FlexItemBuilder.() -> Unit = {}) 接入自定义条目；add(View, key = Position, configure: FlexItemBuilder.() -> Unit = {}) 保留调用方已完成的外观；group(configure: ButtonGroupBuilder.() -> Unit) 加入嵌套组。Button／Input 的 key 来自自己的 builder，其他条目使用明确的外层 key；不读取 View 的内部 key。根 fonts／theme 为未明确指定的内置条目提供默认来源，嵌套组拥有自己的配置。

GroupPosition 是含 axis、first、last 的普通值。ButtonProps、InputProps／TextareaProps 及对应 builder 增加 group: GroupPosition? = None，自定义条目可把当前位置明确传给实际控件。组内没有选择状态、roving 导航或额外 Press。没有嵌套组时，按条目位置连接相邻表面；含嵌套组时各直接条目保持独立边角并使用 8 的间隔，按 body 字号相对 14 缩放。Plain 始终保留原外观，Custom 自行使用位置值；多个窗口和主题不共享可变位置上下文。

连接表面去掉内部圆角和后项逻辑起端边框，垂直组去掉后项上边框；第一项起端保持原圆角，末项末端默认使用主题 large 圆角，明确的局部圆角覆盖保留外侧值。测量、内容内缩、边框内轮廓、绘制和焦点环使用同一连接结果，RTL 只解析逻辑起止侧。父约束继续优先，零尺寸合法。文本条目使用 muted 背景、border、14／20 的 medium 文字和水平内缩 10；内部分隔线使用 input 颜色、主轴厚度 1、交叉轴两端各留白 1。尺寸随正文密度缩放，细线保持 1。

排列复用现有 Flex 测量、收缩及交叉轴 Stretch。纵向先取条目自然宽度，再受父宽约束统一拉伸；普通有限宽上限不把组撑满，明确的最小宽仍生效。builder 的内置 Input 默认 grow=1，其余条目默认 grow=0。本组中含实际焦点的条目最后呈现，保证接缝上的焦点环可见；这只改变绘制顺序，不改变布局、Tab 顺序或子组件动作。组默认不裁剪溢出的环，显式根 style 仍可裁剪。移除、增添、重排和方向／主题更新沿普通 key 匹配保留仍存在的控件及文本模型。

## 17. Item

### 17.1 内容、尺寸与排列

`item(configure: ItemBuilder.() -> Unit = {})` 与 `item(content: View, configure: ItemBuilder.() -> Unit = {})` 创建同一个 ItemProps／Item。content: View? 默认 None；title／description: PanelContent?、media／actions／header／footer: View? 也均默认 None。标题／说明已经足以组成条目，不为未提供的正文创建空 View 或间距。ItemBuilder 继承 PanelBuilder，提供 media／actions／header／footer 的同名 View 成员；title／description 沿用 String、StyledText、View 重载，正文由所选工厂重载提供。ChildrenBuilder 使用 `contentItem` 的两个重载，避免与现有 LinearBuilder.item 的 Flex 配置产生歧义；顶层工厂仍为 item。

其余字段为 variant: ItemVariant = Default（另有 Outline／Muted）、size: ItemSize = Default（另有 Sm／Xs）、mediaVariant: ItemMediaVariant = Default（另有 Icon／Image）、onClick: (() -> Unit)? = None、enabled: Boolean = true、focus: FocusOptions = FocusOptions()、focusOutline: OutlineStyle? = None、states: InteractionStyles = interactionStyles()、transition: StyleValue<AnimationSpec?> = Inherit、fonts／theme: None、style: StyleOverride = styleOverride()；builder 另有 key。style／states／focus 提供既有接收者配置，transition 明确 Set(None) 关闭过渡。

默认外框为 large 圆角、1 单位透明边框与透明背景；Outline 使用 border 颜色，Muted 使用 muted 背景的 0.5 透明度。Default／Sm 水平内缩 12、垂直 10、区域间距 10；Xs 为 10／8／8。尺寸按主题 body 字号相对 14 缩放，细边保持 1。条目填满有限父宽，无界时取内容自然宽；父约束和零尺寸沿普通布局合同处理。

header 和 footer 独占全宽，中心区域按逻辑方向排列 media、content 和 actions。content 依次包含实际存在的 title、description 与正文，Default／Sm 间距 4，Xs 为 0。标题普通文字为 body 字体族的 14／19.25、500，默认一行省略；说明为 muted 前景的 14／21、400，Xs 为 12／18，默认两行省略。普通文字方向随挂载方向；明确的 LabelProps.settings、StyledText 基础样式和自定义 View 保留自身配置，正文可直接使用 Typography／SelectableStyledText 提供选择与复制。

动作区域先取自然宽度；留给内容不足当前 body 字号的 8 倍时，动作移到下一行的逻辑末端。并排时正文和动作垂直居中；media 在有说明时顶端对齐并下移 2，其他情况居中。Default 媒体保持自然尺寸，可放 Avatar 或任意 View；Icon 使用 16 方框，Image 使用 Default／Sm／Xs 对应的 40／32／24 方框与 small 圆角裁剪，内容按实际方框紧约束测量。`media(image: Image)` 便利成员创建借用该图片的 Cover ImageView 并选择 Image 变体，不读取文件或下载资源；`media(View)` 不检查图片或修改其适配方式。

可选区域使用稳定的局部 key；标题／说明、媒体、动作、头尾的增删及窄宽换行，保留仍存在的正文与内部控件。Group 与 Item 都不推断列表选择、导航目的地或数据源，不自行打开 URL。

### 17.2 行动作与输入归属

无 onClick 时只展示，不建立行 Press 或 Tab 目标，正文和动作里的控件仍保有自己的输入行为。有动作时建立一个可聚焦区域，使用同一 Press 的 default 阶段与 routeChildren；行空白或非交互文字可点击，Space／Enter 可激活。子按钮消费激活，选择文字与 Drag 接管指针序列时取消行点击，不在整行上覆盖透明按钮，也不合成子输入事件。事件读取最新回调和 FocusOptions。

动作行的 hover／press 默认过渡为 100ms，hover 使用 muted 背景，pressed 在其上混入 8% background.foreground；局部 style／states 覆盖默认表面，focusOutline 可覆盖当前主题焦点环，Reduced 最终关闭过渡。enabled=false 禁用本行及其子树，并采用主题 disabledOpacity；展示模式也可禁用内部控件。禁用、移除及卸载取消未完成的行输入。onClick 有无变化按普通子树替换规则建立／撤销行为；同一动作模式内的 Props 更新不重新挂载行内容。借用字体、图片、FocusHandle 和业务模型不随行关闭。

### 17.3 ItemGroup 与 ItemSeparator

`itemGroup(size: ItemSize = Default, configure: ItemGroupBuilder.() -> Unit)` 收集普通 ChildrenBuilder 子项，并提供 `item(configure)`／`item(content, configure)` 成员。size 决定组间距并作为这些条目的初始尺寸，明确条目 size 可覆盖；Default／Sm／Xs 间距为 16／10／8，按 body 字号缩放。ItemGroupProps 保存 children、size、theme 和 style；builder 的 theme／style／key 只配置容器，条目字体与主题继续显式配置或取 ambient。组填满有限宽度并按声明顺序排列，不增加焦点、选择或输入行为；key 沿普通子项匹配。

`itemSeparator(configure: ItemSeparatorBuilder.() -> Unit = {})` 创建 ItemSeparatorProps／ItemSeparator；Props 保存 color: Color? = None、theme: ThemeSource? = None，builder 另有 key。内容为水平 Separator，颜色默认 border，上下各留白 8 并随 body 字号缩放。ChildrenBuilder 提供同名成员，ItemGroup 可混排分隔线和自定义内容。实现复用原 Separator 的有限／无界测量与绘制，不另建分隔线或列表框架。


## 18. Switch 与 Toggle

### 18.1 Switch

`switchControl(checked: Binding<Boolean>, configure: SwitchBuilder.() -> Unit = {}): View` 以及同名 ChildrenBuilder 成员构造 Switch。SwitchProps 接收 checked、enabled=true、invalid=false、size=SwitchSize.Default、style=switchStyle()、theme=None、focus=FocusOptions()、labelTarget=None；builder 提供相同选项及 key，并提供 style／focus 接收者配置。SwitchSize 为 Default／Sm。控件读取并写入当前 Binding；有效指针、Space 或关联 FieldLabel 激活时读取最新值并取反一次。业务 setter 可以拒绝写入，不保存镜像或乐观值；外部更新不合成激活。Enter 不切换。取消、重复键、失焦、禁用和卸载遵守 Checkbox 的 Press 合同；替换绑定、FocusHandle、FieldTarget 或主题保留挂载和输入区域。

SwitchStyle 的 track: SurfaceOptions、thumb: StyleOverride、states: InteractionStyles、hitInsets: Insets? 默认未覆盖；transition／selectionTransition 为 StyleValue<AnimationSpec?>.Inherit。switchStyle 及 copy 使用 SwitchStyleBuilder，track／thumb／states 有接收者配置，两个 transition 也可显式写 None。hitInsets 未指定时为左右 12、上下 8；必须有限且非负，不参与布局。主题 body 字号／14 作为默认尺寸密度；显式 hitInsets 不再缩放。

默认轨道为 32×18.4，Sm 为 24×14，边框 1，圆角为完整胶囊，thumb 为 16／12。有限父约束优先，零尺寸合法；轨道使用最终布局 bounds。滑块尺寸不超过轨道内框可用尺寸，垂直居中，水平方向保留同样的居中余量（受内框宽度限制）；Unchecked 在逻辑起点，Checked 在逻辑终点，RTL 反向。命中范围在轨道 bounds 外扩 hitInsets，沿正常场景裁剪；实际零宽／零高不增加命中范围。

主题可通过 ThemeTokens.switchAppearance 提供开／关状态颜色及交互滑块缩放，合同见主题规范 §1；与原选择动画使用相同采样。局部 track／thumb 仍最后覆盖；高对比度及减少透明度恢复原语义解析。

未选中背景为 palette.input，Dark 乘 0.8 alpha；选中为 primary.background。Light thumb 为 background.background，Dark 未选中为 background.foreground、选中为 primary.foreground。轨道和 thumb 颜色以及 thumb 位移使用同一个 0…1 选择动画采样；首次挂载直接显示当前值，后续使用主题 selection（shadcn 为 150ms），局部可覆盖或禁用。hover／press 使用已有交互动画；disabled 停止过渡，Reduced 最终关闭所有过渡，普通重建不重启动画。没有独立时钟或定时线程。

track 使用公共 SurfaceKind.Plain 的几何和 painter；focus、invalid、disabled opacity 沿主题统一合同。局部 track／thumb Style 最后覆盖预设，states 应用于轨道。默认轨道透明边框，focus-visible 使用 ring 边框、invalid 使用 validation.borderColor，invalid 优先。禁用透明度包住轨道与 thumb 整体，避免重复衰减。动画不活动或卸载后没有额外帧需求。

### 18.2 Toggle

`toggle(content, pressed: Binding<Boolean>, configure): View` 提供 String、StyledText、View、(ActionContentStyle) -> View 四种内容入口及 ChildrenBuilder 成员；对应 ToggleBuilder、StyledToggleBuilder、ContentToggleBuilder。ToggleProps 使用同一 ButtonContent，并接收 pressed、enabled=true、invalid=false、variant=ToggleVariant.Default、size=ToggleSize.Default、style=buttonStyle { kind=Plain }、theme=None、focus=FocusOptions()。builder 另有 key；String／StyledText 借用 fonts，StyledText 可指定 settings／inlines。style 和 focus 的接收者配置沿 Button 合同，构造只发布描述，不创建资源或调用 setter。

ToggleVariant 为 Default／Outline，ToggleSize 为 Sm／Default／Lg。pressed 是业务选择值；鼠标或 Space／Enter 的短暂按下仍由 Press.interaction.pressed 表达，两者独立。每次有效激活读取最新 Binding 并取反一次，setter 可拒绝；外部更新、更换绑定和普通重建不生成第二份状态。取消、重复键、禁用、失焦、卸载和子动作消费遵守 Button 的输入规则，复用同一 ActionInk／内容解析路径。

默认透明背景、无边框；Outline 为透明背景和 1 单位 input 边框。hover 或选中时背景 muted.background、文字 background.foreground；瞬态 pressed 在 muted 背景上混入 8% background.foreground，松开后恢复对应选择／悬停状态；未选中文字也为 background.foreground。height／minimum width 为 28／32／36，paddingX=10、paddingY=0，gap=4，默认字号 14、Sm 为 12.8，行高 20；图标 16、Sm 为 14。尺寸按主题 action 字号／14 缩放，圆角使用主题 large，Sm 使用 min(medium,12)。内容自然宽度和父约束优先；explicit style／文字设置仍可覆盖。focus-visible、invalid 和 disabled 沿统一主题合同；选择不伪造短暂按下，禁用透明度覆盖文字与图标。ToggleProps／builder 可接收 group: GroupPosition? = None，沿 ButtonGroup 的圆角、单接缝及焦点绘制合同；分组选择策略属于 ToggleGroup。

## 19. Input OTP

`inputOtp(state: TextEditorState, length: Long, configure: InputOtpBuilder.() -> Unit = {}): View` 和 ChildrenBuilder 的同名成员创建一个 InputOtpProps／InputOtp。length 必须为正；Props 包含 state、length、parts: Array<InputOtpPart>=[]、pattern=Digits、enabled=true、readOnly=false、invalid=false、fonts／theme／labelTarget=None、focus=FocusOptions()、style=inputOtpStyle()、caretBlink=None、onEdited／onComplete 两个默认空回调。所有编辑、选区、composition 和撤销历史只有一份 TextEditorState；整体只有一个 Tab 目标和 TextEditHost，FieldTarget 沿现有输入标签关联。

InputOtpPart 为 Group(InputOtpGroup)／Separator(View)。InputOtpGroup 保存非空的 Array<InputOtpSlot>，slot 包含 index 和 invalid=false；全部 group 的索引必须按正文逻辑顺序恰好覆盖 0..<length。parts 为空时使用一个默认组。显式描述必须以组开始和结束，不能出现连续 separator；相邻组可直接相连。builder 的 `group { slot(index, invalid=false) }` 和 `separator(content: View)` 构建描述，`separator()` 使用 16 单位的减号图形。分隔内容是正常 View，保留其 key 与挂载；槽和组是同一编辑表面的几何，不各自挂载输入控件。方向改变按逻辑起止侧翻转布局，组和分隔符不进入正文、粘贴结果或复制文本。

InputOtpPattern 为 Digits／Alphanumeric／Custom(TextEditPolicy)。前两者只接受 ASCII 数字／ASCII 数字与字母，粘贴先移除新增片段中的 ASCII 空白和连字符；新增片段中的其他非法字符使本次提交拒绝，不顺带清理外部写入的旧正文。Custom 保留调用方的 paste／transform／acceptsInsertedText，长度上限取其明确 maxLength 与 length 的较小值；未设上限时使用 length。统一通过 TextEditPolicy 处理过滤、grapheme 计数和截断，一次粘贴只产生一个撤销项。preedit 不提前过滤或截断，最终提交使用当前策略；外部模型更新不触发完成通知。

onEdited 沿 TextEditHost 的正文通知；onComplete 只在宿主接受的操作改变已提交正文、组合已经结束且新正文恰为 length 个 grapheme 时调用。满长度下真正替换内容可再次完成；纯选择、主题／方向／分组变化、重复 render、取消或拒绝后恢复原基线不重复通知。回调读取最新 Props，允许调用方替换正文或移除控件，不自动提交表单或移走焦点。

InputOtpStyle 配置 cellSize: Size?、gap=8、surface: StyleOverride、text: SpanStyle?、focusOutline／validation: OutlineStyle?、selectionColor／inactiveSelectionColor／selectionTextColor／inactiveSelectionTextColor／caretColor／markedColor: Color?、caretWidth: Double? = None。提供 inputOtpStyle、copy 和对应 builder；surface 只覆盖槽的装饰，text 覆盖主题正文。默认槽为 32×32，按主题正文大小／14 缩放；组内接缝只画一条 input 边框，组首尾使用 medium 圆角。普通偏好下 Dark 底色为 input 的 0.3 倍 alpha、Light 透明；高对比度或减少透明度时默认采用不透明主题背景。活动槽按统一焦点规则显示 ring，invalid 优先，局部装饰继续优先。禁用透明度作用于整个组合，readonly 仍允许选择、复制和导航。

槽位、间隙、鼠标命中、方向导航、选区、marked 装饰与原生 caret 共享 UI 规范第 7.5.3.1 节的 TextEditLayout。空槽中的可见 caret 居中，已有字符处使用真实插入边缘；只在 caret 确实可见时闪烁。临时超长 preedit 或外部超长正文按同一槽几何向逻辑末尾扩展，延续末组边框并可滚动显露；不改写模型来凑固定槽数。测量为外侧焦点环预留空间；有限窄宽和零尺寸沿同一视口裁剪，主题／分组／方向变化保留输入宿主与选区；卸载释放排版、取消闪烁及输入连接，字体由调用方持有。


## 20. Radio Group 与 Toggle Group

### 20.1 选择项及分组协议

`Choice<T: Equals<T>>(key: ViewKey, value: T, label: String, enabled: Boolean = true)` 是两类分组共用的不可变领域元数据。key 必须显式；同组 key 和 value 均唯一，新的 Props 快照接入时检查，报告 IllegalArgumentException；普通内部交互重绘不重复校验。选择值使用 Equals<T>，不转换为字符串、反射类型或挂载 key。外部绑定值不在当前条目中时保留；空条目合法且不产生 Tab 停靠点。

组按条目 key 保留内部 FocusHandle，重排不重新挂载项；可通过项 focus 提供外部 handle，替换遵循 FocusTarget 合同。组只有一个 roving Tab 停靠点，默认循环；方向及 Home／End 复用 KeyNavigation，跳过 disabled／不可达项，水平轴继承 RTL。组的 enabled=false 禁用整个输入子树；条目可独立禁用，组 invalid 与项 invalid 合并。绑定 setter 可拒绝写入；渲染不调用 setter，不保存选择镜像，激活使用最新绑定。

### 20.2 Radio Group

`radioGroup(selected: Binding<T?>, configure: RadioGroupBuilder<T>.() -> Unit = {}): View` 及 ChildrenBuilder 成员使用 RadioGroupProps／RadioGroup。builder 的 `item(choice: Choice<T>, configure: RadioItemBuilder.() -> Unit = {})` 收集 RadioGroupEntry<T>，`add(entry)` 接受完整值。组属性为 entries、selected、axis=Vertical、spacing=8、loop=true、enabled=true、invalid=false、fonts=None、theme=None、style=styleOverride()，builder 另有 key。项属性为 choice、focus=FocusOptions()、labelTarget=None、invalid=false、marker=radioOptions()、content=None。

默认项的圆形 indicator、圆点与边框使用主题 RadioMetrics／RadioGeometry，indicator 按 focusOutset 为外侧状态层及焦点预留四周空间，与 14／20 的标签相隔 8。自定义内容接收的 indicator 使用同一布局；focus-visible 和 invalid 使用主题 ring，颜色／选择动画复用主题及 Surface 时间轴。禁用透明度只对整项叠加一次，包含 indicator 与文字；转交绘图几何时保留已解析的 stateLayer。默认纵向项占用可用宽度，横向按内容布局；spacing 有限非负，父约束和 RTL 优先。所有主题使用既有 radioMetrics／radioGeometry／drawRadio 路径。

项的自定义 `content: ((RadioItemContent) -> View)?` 收到 indicator: View、selected、enabled、invalid、textStyle: TextStyle，可组合说明与 choice card。indicator 是普通非交互绘制描述，整项拥有一套 Press／FocusTarget，子动作消费仍能取消整项动作；不检查或改写不透明 View。Pointer／Space／FieldLabel 激活选择该项，已选项不清空、不重复写入；Enter 不选择。方向／Home／End 接受组内焦点请求后选择目标；Tab 优先已选有效项，当前仍持有焦点的有效项优先，未知或禁用选择回退到历史／首项。直接请求焦点不改变选择。FieldTarget 关联使用与整项相同的最新选择动作。

### 20.3 Toggle Group

`toggleGroup(selected: Binding<T?>, configure: ToggleGroupBuilder<T>.() -> Unit = {})` 与 `toggleGroup(selected: Binding<Array<T>>, configure)` 及 ChildrenBuilder 对应成员提供单／多选。完整 ToggleGroupProps 使用 `ToggleGroupSelection<T>.Single(binding)`／`.Multiple(binding)`。builder 以 `item(choice, configure: ToggleGroupItemBuilder.() -> Unit = {})` 或 add(ToggleGroupEntry<T>) 收集项；项默认使用 choice.label，可提供 ButtonContent（包括 Resolved 自定义图标／文字），以及 focus、invalid、可选 ButtonStyle。

组属性为 entries、selected、axis=Horizontal、spacing=8、loop=true、enabled=true、invalid=false、variant=Default、size=Default、fonts=None、theme=None、style=styleOverride()，builder 另有 key。每项复用 Toggle／ActionInk。单选再次激活清空，多选按当前数组追加／删除本值，保留未知值及其顺序；重复本值删除全部。方向键只移动焦点，Space／Enter／指针更改选择，Tab 遵循当前／历史焦点，不因外部选择变化合成焦点请求。

spacing=0 时沿轴连接边框和圆角，Outline 相邻处只画一条边，首末保留外角，焦点项最后绘制；默认左右 padding=8，独立或有间距项保持 Toggle 的 padding=10，显式项样式优先。横向按内容宽度，纵向按最宽内容宽度并拉齐各项；样式、尺寸、禁用透明度和主题更新沿 Toggle 合同，不新建绘图或按压状态机。


## 21. Slider

`slider(values: Binding<Array<Double>>, range: RangeSpec, configure: SliderBuilder.() -> Unit = {}): View` 及 ChildrenBuilder 成员构造 SliderProps／Slider。values 使用稳定 thumb 下标；支持零个、单个、范围及多个 thumb，重建不交换其实例或焦点。组属性为 orientation=Horizontal、enabled=true、invalid=false、keyboardStep=None、thumbs=[]、labelTarget=None、style=sliderStyle()、theme=None、onValueCommit={}、onValueCancel={}，builder 另有 key。thumb(configure: SliderThumbBuilder.() -> Unit) 收集 SliderThumbOptions(focus=FocusOptions(), labelTarget=None)，addThumb 接受完整选项。未指定 thumbs 时每个值使用默认选项；指定时数量须与 values 一致。根 labelTarget 关联首个 thumb，显式项 labelTarget 优先；标签只请求焦点，不改值。

输入快照沿 RangeSpec 检查有限性、范围、离散步、排序和 minimumGap；非法输入报告 IllegalArgumentException，禁止排序或静默改写外部值。连续范围必须提供有限正 keyboardStep，离散范围使用 RangeSpec.step。相同不可变 values 数组和等值范围复用校验结果；内部指针／键盘计算复用已检查的界限，不重复全量验证。临时 Binding 或 RangeSpec 对象可以在普通配置中重建；业务更新以当前数值及范围字段变化识别，不以适配闭包的对象身份判断。

每个 thumb 有独立 FocusTarget 和正常 Tab 停靠点。仅真实、无修饰的 key-down／repeat 执行动作：水平 Left／Right、垂直 Down／Up 分别减少／增加，水平 RTL 和 reversed 各反转一次；Home／End 到当前 thumb 允许的最小／最大值，PageUp／PageDown 增减十个步长。其他轴箭头、Space／Enter 及 key-up 保留给外层。只移动当前 thumb，保持邻居和身份，达到边界仍消费已认领的键。每次实际被 Binding 采纳的键盘变化调用 onValueCommit 一次，拒绝或无变化不通知。

鼠标、直接触摸和笔尖输入复用 threshold=0 的轴向 Drag，覆盖轨道和 thumb 扩展命中区。轨道按下选取最近可移动 thumb，同距优先当前聚焦项，再按下标；点击 thumb 保留抓取位置，点击轨道立即移动最近 thumb。第二触点沿公共 Drag 规则取消单接触拖动。移动使用最近 Accepted 的轨道／thumb 几何和该次样本，不从待提交布局推算；横向与纵向的端点将 thumb 保留在控件尺寸内。只有正常 release 提交一次实际最终变化；onValueCommit 接收当前采纳的完整数组，外部同步更新不合成通知。

取消恢复本次按下前的数组，但仅在当前值仍等于最后一次自身写入结果且范围未被业务替换时尝试恢复，setter 仍可拒绝。外部值／范围、thumb 数量、方向、orientation 变化使旧拖动结束；外部新值与范围保留。禁用、失焦、几何丢失、Escape、被阻止的释放和卸载均有取消出口。`onValueCancel(values, reason: DragCancelReason)` 报告收尾后的实际数组及原因；取消不再调用 commit。所有动作使用最新 Props，回调可以移除控件；取消只读取仍有效的业务配置和值，不依赖已卸载作用域的主题或几何查询。输入资源随挂载收尾，没有常驻时钟或第二份受控值。

SliderStyle 的 length／thickness／thumbSize／hitInsets 可覆盖默认 160／4／12／8（按主题 body 字号／14 缩放）；长度有限非负。有限主轴填充可用空间，无界主轴使用 length；交叉轴取 thumbSize，父约束优先，包括零尺寸。纵向最小值在下端，reversed 翻转；单 thumb 的 range 从数值最小端延伸到 thumb，多 thumb 在首末之间填充。track／range 使用普通 StyleOverride，默认 muted.background／primary.background 与全圆角；thumb 使用普通 StyleOverride 并映射为现有 SurfaceOptions，默认白底、ring 色 1 单位边框。hover／pressed／focus-visible 使用 3 单位主题 ring，invalid 使用统一 validation。主题及样式更新走现有 geometry／StylePainter／ThemePainter；disabled 透明度对整控件覆盖一次。动画只平滑交互颜色／光环，值位置立即响应绑定；reduced motion 遵循主题，静止后停止请求帧。

## 22. Input Group

`inputGroup(configure: InputGroupBuilder.() -> Unit): View` 及 ChildrenBuilder 成员收集一个编辑控件和附加区域。InputGroupProps 必须有 `control: InputGroupControl`，其变体为 Input(InputProps)、Textarea(TextareaProps)、Custom(View, FocusHandle)；其余属性为 addons=[]、enabled=true、invalid=false、fonts=None、theme=None、surface=surfaceOptions()。builder 另有 key；input(state, configure)、textarea(state, configure) 或 control(view, focus) 恰好调用一次，重复／缺失立即报告 IllegalArgumentException。这只是正常的配置校验，不检查不透明 View 或反射类型。

`addon(align=InlineStart, configure: InputGroupAddonBuilder.() -> Unit)` 收集 InputGroupAddon(content: View, align, key=Position, padding=None, style=styleOverride())，也可 addAddon 完整描述。InputGroupAlign 为 InlineStart／InlineEnd／BlockStart／BlockEnd。addon builder 提供 add(View)、text(String)、button 的文字／View／解析后内容入口，spacing 默认继承 8（按字号缩放），可配置 key、padding、style；button 默认 Ghost／Xs，其余变体和尺寸使用现有 ButtonBuilder。text 使用 Muted 文字角色，图标、Kbd、Spinner、菜单等通过普通 View 组合；内置文字与按钮继承根 fonts／theme 的缺省值，显式配置仍优先。

正文始终位于逻辑子序列首位，附加区域按声明顺序挂载、按 align 放置；RTL 只交换横向逻辑起止。添加、移除、改位置或按 key 重排 addon 不改变正文父级与描述类型；保留文本模型、选区、撤销历史、IME 连接和实际焦点。相同描述类型下替换配置回调不更换实例。Input 与 Textarea 是不同控件类型，显式切换遵守通常卸载／挂载规则。

内置控件显式使用 Bare 模式；根只消费其 enabled／invalid／focus 等已知 Props，既不遍历后代，也不创建编辑器或转写正文。根 enabled 与内置 enabled 共同控制输入，invalid 合并为外框状态。根使用原 Theme Plain 表面，内缩默认 0，只增加一份边框；内置控件的 padding 负责文字留白。禁用透明度对整组应用一次，附加按钮仍通过原 Press 接收有效状态和取消。内置 description 保留在编辑槽内；需要组外帮助文字时由 Field 或普通兄弟视图组合。

每个组有稳定的内部 FocusHandle，只有内置控件未提供外部 handle 时使用；撤销外部 handle 回到原内部 handle。外框的 focus-visible 只跟随编辑控件，附加按钮显示自己的焦点环。点击未被后代默认动作处理的附加内容／空白，以 Pointer 来源请求同一控件焦点，不改选区或合成提交；按钮、链接等自己的动作优先。自定义控件必须由调用方实际连接所给 FocusHandle，并自行采用无外框外观及 FieldTarget 关联；组不为其补挂另一个输入区域或 IME 连接。禁用、未挂载、零尺寸、隐藏或域外的目标不能通过附加区域获取焦点。

有限宽度填满父约束，无界宽度采用 surface.suggestedSize.width 或 240。顶部／底部区域按可用宽度测量，起始／末尾区域占用各自自然宽度，正文取得剩余宽度；高内容按实际尺寸扩展整组。Inline 默认水平内缩 8、垂直 0，Block 默认水平 10、垂直 8，均按字号缩放，可逐区覆盖。窄宽和紧高度下各区域受剩余空间约束，正文可以为零尺寸；整个组零尺寸时不发布子输入区域。边框、文字基线、裁剪与命中使用同一次测量结果，失败帧不替换成功几何。

验收覆盖全部四个位置、RTL、窄宽／零尺寸、单行与多行、外部 handle／模型更新、正文与 keyed addon 的实例保留、真实中文 preedit／commit、复制／撤销、密码显隐、输入策略、只读／禁用／invalid、附加按钮动作与 Tab 顺序、标签、静止停帧及卸载收尾。Gallery 的文件输入示例接应用选择动作，不在本库增加文件对话框或文件解析。

## 23. Field 与表单分组

`field(control: View, configure: FieldBuilder.() -> Unit = {}): View` 和 ChildrenBuilder 成员构造 FieldProps／Field。control 必需且始终保留在同一直接父级的固定槽中；其余输入为 heading: FieldHeading?、description: PanelContent?、errors: Array<String>=[]、error: PanelContent?、orientation=Vertical、controlPlacement=End、descriptionPlacement=AfterControl、required=false、requiredText="Required"、invalid=false、breakpoint／controlWidth／spacing／contentSpacing=None、fonts／theme=None、padding=Insets()、style=styleOverride()；builder 另有 key。FieldHeading 为 Label(FieldLabelContent, FieldTarget) 或 Title(PanelContent)，label／title 成员选择一个标题，支持 String／StyledText／View；description／error 同样接受这些内容。required 显示可本地化说明，并向明确关联的语义目标发布必填属性，不执行校验或创建提交规则。

Field 不读取不透明 control 的属性或后代，不拥有编辑模型、选择绑定、控件工厂或校验状态。invalid 只决定自动标题与必填说明的错误色；error 自定义内容优先于 errors，错误数组忽略空字符串并按首次出现顺序去重，一条直接显示、多条显示带缩进的项目符号，空数组不产生错误槽。控件自身的 enabled／invalid、Field 的状态和业务错误由调用方明确传入；没有自动状态同步、通用 Form engine、类型反射或额外类型身份。FieldLabel 沿第 15 节关联目标并反映其 enabled；普通 title 没有激活动作。自定义标题／说明／错误 View 保留调用方样式与交互。

FieldProps／FieldBuilder 增加 `target: FieldTarget? = None`，用于明确关联普通 title、description 和 error。None 时从 FieldHeading.Label 取得原目标；显式 target 与该标签目标必须相同，避免一个 Field 的标题和说明指向不同控件。控件仍须通过自己的 labelTarget 绑定目标，Field 不搜索或改写 control。Title 提供 labelledBy，description 提供 describedBy，实际呈现的错误提供 errorMessages；错误去重结果及自定义内容优先级与视觉一致，项目符号为装饰。没有目标时保留普通文字阅读，invalid 等其余状态投影随 S5 继续实现。

Field 的 required 同时通过这个目标向已接入语义的 Button、Checkbox、Input／Textarea 发布 SemanticProperties.required。必填来源由 Field 挂载拥有，只在同一窗口中参与目标的当前状态；存在任一活跃 required=true 来源即为必填，关闭、换绑或全部恢复 false 后清除。普通逻辑更新传播该事实，不以标签或错误是否存在为条件，也不等待绘制。目标在同一窗口中已有活跃语义节点时，requiredText 继续显示，但作为装饰退出阅读树，避免同时读属性和重复提示；没有这样的目标时保留普通文字阅读。它仍不执行验证、不禁止操作，不改变业务模型；ComponentSemantics 的命名覆盖不改写此实际状态。

FieldOrientation 为 Vertical／Horizontal／Responsive。Responsive 仅在本次有限可用内容宽度达到 breakpoint 时横排；默认阈值为 448，按主题 body 字号／14 缩放，无界宽度按纵排。FieldControlPlacement 为 Start／End，按逻辑方向决定控制槽在标题前／后；FieldDescriptionPlacement 为 AfterControl／WithHeading。纵排按标题与 control 的指定顺序排列说明及错误，错误总在最后；WithHeading 将说明紧随标题。横排把标题和 control 分列，说明依配置归列；End 的错误在 control 列，Start 的错误在标题列，适用于 Checkbox／Switch 与说明组合。RTL 只交换逻辑横向位置，不改变挂载、键盘顺序或输入方向的显式设置。

默认主间距为 8、同列内容间距为 2，均按字号缩放。有限宽度填满父约束；横排先以 controlWidth 或扣除间距后可用宽度的 60% 为最大宽度测量 control，紧凑控件保持自然宽度，标题列取得实际余量；无界横排按内容自然宽度。controlWidth、breakpoint、间距及 padding 必须有限非负。正文每轮只测量一次，布局切换和标题／说明／错误增删不重新挂载它，也不丢失焦点、选区、preedit 或撤销历史。窄宽和有限高度遵守父约束，内容超出最终布局时裁剪；正常布局保留控件自身向外绘制的焦点环。零尺寸只测量、不放置子节点，Accepted 帧按既有规则撤销输入资格，恢复时沿同一实例继续。外框装饰复用 Frame／StyleOverride，Field 自身没有 Press 或焦点停靠点。

`fieldTitle`、`fieldDescription`、`fieldLegend` 的 String／StyledText／View 入口构造 FieldTextProps／FieldText；普通字段文本使用 body 字号和 20／14 行高，Title／LegendLabel 字重 500，Description 为 muted.foreground，Error 为 destructive.background。Legend 默认字号 16、行高 24／16、字重 500，可选 FieldLegendVariant.Label；尺寸仍按字号缩放。FieldTextBuilder 配置 fonts／theme、textStyle: SpanStyle?、style 和 key，FieldLegendBuilder 另有 variant。自动标题与说明和这些独立入口使用同一解析函数；自定义 View 不被重写。

`fieldError(errors: Array<String>, configure: FieldErrorBuilder.() -> Unit = {})` 及自定义内容重载使用 FieldErrorProps／FieldError，遵循上述错误数组和优先级规则；builder 支持 content、fonts／theme、textStyle、style、key。多条错误间距为 4、项目符号列与正文缩进共 16，按字号缩放；错误与普通说明不增加 Tab 停靠点，富交互内容由调用方显式提供。没有内容时尺寸为零。

FieldTextProps／FieldTextBuilder 和 FieldErrorProps／FieldErrorBuilder 提供 `target: FieldTarget? = None` 与 `semantics: ComponentSemantics = ComponentSemantics()`；FieldLegendBuilder 继承这两个字段。Title／Legend／LegendLabel 在指定目标时作为标签，Description 作为说明，Error 作为错误。使用同一 Group 容器合并静态正文并保留独立操作后代，错误为空时不创建注释节点。更新、换绑、关闭及显式覆盖沿第 15 节规则；这些注释不增加 Tab 目标、重复编辑模型或验证引擎。

`fieldGroup { ... }` 与 `fieldContent { ... }` 使用同一 FieldStackProps／FieldStack，FieldStackKind.Group／Content 的默认间距分别为 20／2，按字号缩放。FieldStackBuilder 继承 ChildrenBuilder，提供 spacing、theme、padding、style、key；子项是普通 View，嵌套组或选择组的间距由调用方显式配置，不检查后代类型。`fieldSet(content: View) { legend(...); description(...) }` 使用 FieldSetProps／FieldSet，FieldSetBuilder 提供 legend: PanelContent?、variant=Legend、description、spacing、fonts／theme、padding、style、key，默认间距 16。legend／说明增删保留固定 content 槽；字段组和集合不建立另一套焦点域或禁用状态。

`fieldSeparator()` 及 String／StyledText／View 内容重载提供分组间的水平线，可配置 fonts／theme、color、style、key。两段 Separator 均分内容以外的宽度，内容两侧间距 8；没有内容时为一条完整线。最小建议高度 20，较高内容自然增高，窄宽和零尺寸遵守约束；颜色默认 border，内容默认 muted.foreground。它不增加输入区域或焦点。

验收包括纵排／横排／实际宽度切换、RTL、窄宽／零尺寸、单／多／重复／空错误、自定义错误与 required 说明、标签／目标换绑、choice card 内外点击仅激活一次、禁用与只读、标题／说明／错误更新保留实例和 IME、keyed 分组重排、嵌套 FieldSet／FieldGroup、静止停帧与卸载收尾。Gallery 提供带校验的设置表单组合 InputGroup、OTP、Checkbox／Radio／Switch 和 Slider；DatePicker 在 P7 接入同一表单。真实窗口行为验收不等于 OS accessibility 认证。


## 24. Collapsible 与 Accordion

### 24.1 触发器与受控 Collapsible

`collapsible(open: Binding<Boolean>, content: View, configure: CollapsibleBuilder.() -> Unit = {})` 使用 CollapsibleProps／Collapsible。Props 为 open、content、trigger: TriggerSpec?=None、enabled=true、retention=ContentRetention.Dispose、spacing=8、transition: StyleValue<AnimationSpec?>=Inherit、onOpenChange: (Boolean) -> Unit={}、fonts／theme、style=styleOverride()；builder 同名并有 key。spacing 须有限非负。没有 trigger 时可用外部按钮或程序写入 binding。构造不读取 binding、不挂载内容、不调用回调。

TriggerSpec 包含非交互的 ButtonContent、enabled=true、indicator=true、variant=Ghost、style: ButtonStyle?=None、focus=FocusOptions() 和 fonts=None。TriggerBuilder 配置这些字段，提供 style／focus 配置块。CollapsibleBuilder.trigger 的 String／StyledText／View 重载构造此描述；String／StyledText 使用原有 Label，View 直接组合。实际触发器只有一份 Button／Press／焦点登记，不能把另一个 Button 作为原始 trigger 内容。箭头位于逻辑 End，以同一 Presence 进度旋转，不建立第二个循环动画。调用方可以关闭 indicator 或使用自定义内容。

触发时读取最新 Props 和 binding；禁用不写入，允许时取反当前值，写入后只按 setter 实际采纳的变化调用最新 onOpenChange。外部写入和换绑不回放用户通知，不另存一份业务 open。Space／Enter、指针取消、焦点指示及禁用沿用 Button。根 enabled=false 停用触发器和正文输入，但不更改受控 open 或隐式收起。增删 trigger 保留正文槽。

### 24.2 折叠布局、保留与动画

ContentRetention 为 Dispose／KeepMounted。Dispose 在初始关闭时不创建正文，开始退出时保留正文到 Presence.Absent 后卸载；KeepMounted 即使初始关闭也挂载正文，关闭完成后以 MeasureContext.skipChild 保留但不测量、不放置、不接收输入或 Tab，但继续接收 Props／State 更新。两种模式开始关闭就通过内容作用域撤销输入、指针候选、焦点和 IME，并关闭其帧资格；退出绘图继续由外层 Presence 驱动。不能提前 deactivate 正文或用反射检查其类型。关闭过程中重开复用正文并从当前进度返回；输入在新内容场景 Accepted 且有非零呈现区域后恢复，不恢复关闭前的焦点。最终卸载后重开则创建新实例。

默认过渡为 200ms cubic-bezier(0.4, 0, 0.2, 1)，由 ThemeMotion 解析；显式 StyleValue.Set(None) 或 Reduced 立即达到终值，热切换 Reduced 也收束当前过渡。首次挂载直接呈现受控初值。动画只改变正文可见高度和 trigger／正文间距，不缩放文字；正文以可用宽度及无界高度每轮最多测量一次，取自然高度乘进度，最后服从父约束。正文自身更新或宽度变化重新测量；零尺寸不放置内容，恢复沿原挂载。过渡和约束溢出时绘制／命中共用裁剪，完全展开且未溢出时保留子控件向外的焦点环。关闭完成、不可见和卸载均不保留循环帧请求。保留挂载与像素缓存是两件事。

style 仅装饰根，内容装饰可组合 Frame。默认有限宽度填满，未约束宽度从触发器和正文自然宽度取得；RTL 使用同一子树和逻辑排列，不反转模型。外层显示过渡与正文动画使用各自现有 scope AnimationGroup，不引入新调度器或按帧读取 binding。

### 24.3 Accordion

AccordionSelection<T: Equals<T>> 为 Single(Binding<T?>, allowCollapse=true)／Multiple(Binding<Array<T>>)。`accordion(selected: Binding<T?>) { ... }` 与 `accordion(selected: Binding<Array<T>>) { ... }` 构造同一 AccordionProps<T>／Accordion<T>；Single builder 另有 allowCollapse=true。Props 包含 entries、selected、enabled=true、loop=true、variant=AccordionVariant.Default、retention=Dispose、transition=Inherit、fonts／theme、style 和 onOpenChange: (T, Boolean) -> Unit={}。

AccordionEntry<T> 包含 Choice<T>、必需 content、可选 TriggerSpec、可选 retention 和 style。builder 的 `item(choice, content) { trigger(...); ... }` 收集它们，item 的 trigger 默认使用 Choice.label 作为 heading，采用 Link 触发外观、逻辑 End 箭头和 hover 下划线。每项需显式且唯一的 key，value 也唯一；沿用 Choice 校验。根与项 enabled 共同决定交互。keyed 重排、标题／内容 Props 变化、绑定替换和主题／方向变化按普通描述匹配保留实例，不把 ViewKey 当作类型身份。

Single 展开一项时写入它的 value；allowCollapse=false 只禁止用户关闭当前项，不替调用方选择初值，不改写外部 None、缺失或禁用值。Multiple 只切换目标值，保留其余值和顺序，选中不重复追加，取消移除该值的全部出现。缺失值不呈现面板但不清洗外部数组；disabled 项仍按外部值呈现，只停用交互。每项以 Boolean binding 适配同一 Collapsible 实现，不复制动画和内容保留状态机。onOpenChange 只报告用户实际改变的目标项；Single 隐式关闭的旧项不另发一次用户事件。

所有可用 heading 默认参与普通 Tab；同一根用 KeyNavigation 的非 roving Vertical 规则处理 Up／Down／Home／End，跳过禁用或不可用项，loop 控制首尾环绕，只移动焦点，不改变展开值。Space／Enter 仍由各 heading 的唯一 Press 激活；正文编辑器的按键不被祖先截获。Default 各项间使用 border 分隔，最后一项不画底边；Card 每项使用 card 配色、完整圆角边框与 12 的间距。触发器纵向留白和正文尾部留白默认 10，按 body 字号／14 缩放。

验收覆盖受控 setter 拒绝、换绑和最新回调；默认卸载／KeepMounted 的工厂次数、局部状态、Props 更新、重排与嵌套；关闭途中停止输入／IME／Spinner、重开与 Reduced 热切换、零尺寸、隐藏／恢复、静止和卸载；Single／Multiple、缺失值、禁止全关、禁用跳过、键盘只导航与激活分离；真实 Gallery 组合输入、按钮和加载内容。

## 25. Tabs

`tabs(selected: Binding<T?>, configure: TabsBuilder<T>.() -> Unit = {})` 构造 TabsProps<T>／Tabs<T>，T 遵守 Equals<T>。Props 包含 entries、selected、activation=TabActivation.Auto、axis=FlexAxis.Horizontal、variant=TabsVariant.Default、retention=ContentRetention.Dispose、enabled=true、loop=true、spacing=8、fonts／theme、style=styleOverride()、listStyle=styleOverride() 与 onValueChange: (T?) -> Unit={}；builder 同名并有 key。spacing 有限非负。

TabEntry<T> 含 Choice<T>、必需 content、trigger: ButtonContent?=None、focus=FocusOptions()、retention: ContentRetention?=None、triggerStyle: ButtonStyle?=None 和 panelStyle=styleOverride()。`TabsBuilder.item(choice, content) { ... }` 收集 TabItemBuilder；trigger 的 String／StyledText／View／ActionContentStyle 回调重载设置非交互原始内容。缺省使用 Choice.label；内置 Label 未配置 fonts 时继承根字体，自定义 View 自行配置。一个 header 只有一份 Press／FocusTarget。显式 key 与 value 必须分别唯一，沿用 Choice 校验，不以 key 替代普通描述类型匹配。构造不读取 binding、不创建面板或触发动作。

Auto 通过同一个 roving KeyNavigation 在沿 axis 的方向键、Home／End 导航被接受后选择目标；Horizontal 遵守当前 RTL，Vertical 使用 Up／Down，loop 控制首尾。Manual 只导航，Space／Enter 或指针激活才选择。普通 Tab 以当前可用选中项为入口，在组内已有焦点时保留该目标；组只有一个 Tab 停靠点，随后进入当前面板的普通可聚焦内容。disabled 与不可用 header 跳过，正文编辑器不被祖先导航截获。程序聚焦或外部 selected 更新不模拟导航，也不把焦点移入面板。

选择动作按 key 读取最新 Props，禁用或值相同不写入。写入候选 Some(value) 后，只有实际值与旧值不同才调用最新 onValueChange，并传入 setter 实际采纳的可空值；拒绝 setter 保留原选择和面板，但不强制退回已移动的 header 焦点。None、缺失或 disabled 的外部值均不清洗、不自动选择第一项；缺失值不显示面板，已选 disabled 项仍显示对应面板并停用该项输入。根 enabled=false 同时停用 header 与面板输入，不改写选择。

面板默认 Dispose，未选中不挂载，切换时立即卸载旧面板；KeepMounted 从初始状态保留全部面板实例，未选中时跳过布局、输入／IME、Tab 和动画帧请求，但继续接收逻辑更新。复用 §24 的内容门控，不另建生命周期协议。切换没有高度过渡；重新显示只在 Accepted 非零几何后恢复输入，不恢复旧面板焦点。每项可覆盖 retention；改为 Dispose 立即卸载未选中的保留内容。同父级稳定 key 的重排、标题／内容 Props、主题、横纵及 Default／Line 切换保留实例与编辑状态，类型变化仍按普通规则重新挂载。

Horizontal 为 header 在上、面板在下，Vertical 为 header 在逻辑 Start、面板在 End；固定同一逻辑父级和两个槽，方向／轴变化只更新几何。列表按内容取宽，面板使用剩余可用宽度，spacing 分开两槽。Default 列表为 muted 背景、large 圆角、3 的 padding；header 默认高 26、横向 padding 6、14／20 medium 文字、medium 圆角；选中采用 background 色，Dark 使用 input 边框及 input／30 底色。Line 列表透明、项间距 4，选中条使用 foreground、厚 2，Horizontal 在下边、Vertical 在逻辑 End。尺寸按 action 字号／14 缩放。未选中文字为淡化 foreground（Dark 使用 muted.foreground），hover／选中恢复 foreground；pressed 具有可区分的反馈。hover／press 和焦点环复用 ActionInk／ThemePainter，选中条使用 ThemeMotion.selection，Reduced 热切换立即收束。局部 triggerStyle、panelStyle、listStyle、根 style 各作用于对应部分，不重叠登记输入。

验收包含 Auto／Manual、横纵／RTL、Tab 入口、禁用跳过、拒绝 setter／换绑／实际值通知、None／未知／禁用外部值；Dispose／KeepMounted 的工厂次数、状态、关闭 Props 更新、IME 与停帧；keyed 重排、轴／变体／主题切换保留编辑；零尺寸与恢复、Reduced、卸载清理；真实 Gallery 中的表单与加载内容及 Default／Line 焦点外观。

## 26. Breadcrumb

`breadcrumb(configure: BreadcrumbBuilder.() -> Unit = {})` 与 ChildrenBuilder 成员构造 BreadcrumbProps／Breadcrumb。Props 为 entries=[]、separator: View?=None、spacing=6、lineSpacing=6、enabled=true、fonts／theme、style=styleOverride()。spacing／lineSpacing 有限非负，按 action 字号／14 缩放；根使用普通 Wrap，RTL 交换逻辑起止。separator 未配置时为 14 的 ChevronEnd，可配置任意非交互 View；首项不显示分隔符，分隔符与后项同组换行。

BreadcrumbEntry 含 `content: BreadcrumbContent`、key=Position、enabled=true、focus=FocusOptions()、maxWidth: Double?=None、style: ButtonStyle?=None。BreadcrumbContent 为 Link(ButtonContent, onNavigate)、Current(ButtonContent)、Ellipsis、Custom(View)。builder 的 item(String／StyledText／View／ActionContentStyle 回调, onNavigate)、current(String／StyledText／View)、ellipsis()、custom(View) 收集条目，配置块设置其余字段；add 接收完整条目。maxWidth 有限非负，限制整项（含其前置分隔符）的逻辑宽度；内置 Label 默认单行省略，未指定字体时继承根 fonts。自定义正文自行遵守约束。

Link 使用同一个普通 Button／Press／FocusTarget，普通 Tab、Space／Enter 与指针激活只调用最新 onNavigate；根与条目 enabled 共同控制。Current、Ellipsis、默认分隔符不登记输入、无跳转；Custom 保留调用方自己的行为，可放置 Dropdown trigger 等已有控件，根 enabled 不推断或改写不透明 Custom 的内部状态。没有内置 URL 打开或路由。相同父级、key 和描述类型按普通规则复用，重排及首项改变不改变正文槽；类型变化仍重新挂载。

内置文字为 action 字号、20／14 行高、normal weight；链接默认 muted.foreground，hover／pressed 恢复 foreground，按下有轻微背景反馈，焦点环不影响布局；Current 为 foreground。Ellipsis 为 20 的容器和 16 的 MoreHorizontal 图标。所有预设尺寸按字号缩放，局部 ButtonStyle 可覆盖链接外观。验收覆盖普通／自定义分隔符、长项省略与换行、RTL、当前项无动作、最新回调、禁用、键盘与 keyed 重排；Dropdown 组合在菜单批次交付后接入同一 Custom 槽。

## 27. Pagination

`pagination(page: Binding<Long>, pageCount: Long, configure: PaginationBuilder.() -> Unit = {})` 与 ChildrenBuilder 成员构造 PaginationProps／Pagination。页码从 1 开始；pageCount 可以为 0，pageCount／siblings=1／boundaries=1 必须非负。`paginationItems(page, pageCount, siblings=1, boundaries=1): Array<PaginationItem>` 是实际控件和调用方共用的纯范围计算，PaginationItem 为 Page(Long)／Ellipsis。显示首尾 boundaries 项及当前页两侧 siblings 项，重叠去重；只缺一页时直接显示该页，多页缺口显示省略号。未知外部 page 只在计算窗口时夹到有效范围，不写回 binding；空数据没有页码。算术覆盖 Long 上界，不遍历被省略的页。

其余 Props 为 items: Array<PaginationItem>?=None、enabled=true、showPrevious=true、showNext=true、compact=false、previousText="Previous"、nextText="Next"、pageLabel: (Long)->String、pageContent: ((Long, ActionContentStyle)->View)?=None、ellipsis: View?=None、fonts／theme、buttonStyle=buttonStyle()、style=styleOverride()、previousFocus／nextFocus=FocusOptions()、pageFocus: (Long)->FocusOptions、onValueChange: (Long)->Unit。None items 使用自动范围；Some 使用显式顺序，Page 必须在 1..pageCount 内且不重复。builder 另有 key，item(page)／ellipsis() 追加显式条目，ellipsis(View) 设置省略号正文；add 接收完整 PaginationItem。构造和 DSL 不读取 binding、不调用业务回调或内容工厂。

数字按钮用 Ghost／Icon，实际有效选中页用 Outline；Previous／Next 用 Ghost／Default、逻辑方向的 Chevron 和可本地化文字，compact 只隐藏文字。缺省省略号是 32 的非交互容器及 16 的 MoreHorizontal 图标。列表间距 2，使用普通 Row／Button，有限宽度居中，无界宽度取内容宽度；父约束优先，不创建第二套键盘导航或命中。逐页 key 来自页码，边缘按钮有独立稳定 key；页码窗口变化保留仍存在的按钮实例和焦点。根 style 和 buttonStyle 分别作用于整体及按钮，预设尺寸按 action 字号缩放，RTL 镜像布局和方向图标。

动作读取最新 Props／binding。Previous 在 page<=1 时不可用，page>pageCount 时指向最后一页；Next 在 page>=pageCount 时不可用，page<1 时指向第一页；空数据、根 disabled 时两者不可用，计算避免溢出。数字或边缘动作只提交有效且不同的候选；setter 拒绝时不伪造选择，实际改变后通知 setter 采纳的 Long。外部值与 pageCount 更新不主动修正页码、不合成通知，控件不取数据。普通 Tab、Space／Enter 和指针走原 Button，禁用／卸载／隐藏取消在原层收尾。

验收覆盖空数据、单页、首尾、缺口合并、Long 上界、显式条目错误、拒绝 setter／换绑／实际值通知、动态 pageCount、局部状态与焦点保留、RTL／窄宽／compact、明暗主题及真实应用页码驱动的数据视图。

## 28. Popover

`popover(open: Binding<Boolean>, content: View, configure: PopoverBuilder.() -> Unit = {})` 与 ChildrenBuilder 同名成员构造 PopoverProps／Popover。完整内容、受控 open 为必需参数。Props 包含 trigger: PopupTriggerSpec?=None、anchor: LayoutAnchor?=None、title／description: PanelContent?=None、width=288、side=Bottom、alignment=Center、gap=4、viewportPadding=8、matchAnchorWidth=false、anchorVisibility=Close、mode=NonModal、focus=OverlayFocusOptions()、handle=None、enabled=true、dismiss: OverlayDismiss?=None、transition: StyleValue<AnimationSpec?>=Inherit、onOpenChange、onCloseRequest、onClosed、fonts／theme、style。必须提供 trigger 或外部 anchor；width／gap／viewportPadding 有限且非负。builder 增加 key，并继承 PanelBuilder 的 title／description／fonts／theme／style 配置。

PopupTriggerSpec 保存 ButtonContent、enabled=true、variant=Outline、size=Default、style=buttonStyle()、focus=FocusOptions()、fonts=None。trigger(text／StyledText／View) 块配置上述按钮选项，View 是单个按钮的非交互正文。内置 trigger 沿用 Button 的 Press、Tab 与焦点合同，以最新 Props 切换绑定；setter 真实采纳不同值后才通知 onOpenChange。外部更新不合成通知。anchor=None 时用 trigger 的真实场景矩形；外部 anchor 使用公共 LayoutAnchor，触发器可省略，关闭不需要私有节点或自存窗口坐标。根布局固定 trigger／Portal 两槽，开闭不重建触发器。

内容以 Portal 呈现，默认非模态、明确初始／恢复焦点；初始 None 选第一个 Tab stop。NonModal／FocusContained 默认 Escape 与外部 CloseAndContinue，Modal 默认 CloseAndConsume，两者默认 includeAnchor=true，避免触发器按下先关再开；完整 dismiss 可覆盖；无效 Modal＋Continue 沿 Portal 报错。关闭请求先经过业务 veto，再提交绑定；拒绝 setter 不伪造关闭。enabled=false 禁用触发器和内容输入，不改变 open。Presence 默认 100ms，按真实定位边做 8 的短位移、0.95 到 1 缩放与淡入淡出；Reduced Motion 即时结束。退出立即停用内容输入，中途重开保留内容与进度；最终移除释放内容。焦点保存、恢复、嵌套关闭及三种模式沿 UI §7.6，不另建键盘或焦点处理器。

默认内容宽 288、padding 与主体 spacing=10、主题 medium 圆角、popover 配色、foreground 10% 的 1 边框及 floating 阴影；Header 的 title／description 间距 2，title 为 action，description 为 muted body。尺寸按字号缩放并服从父级／视口约束；局部 style 覆盖面板。所有文字槽和自定义正文可组合输入、表单与按钮。验收包含可编辑内容、普通／仅焦点约束／模态、Tab 与 Escape、外部继续／消费、veto／拒绝绑定、最新回调、退出重开／资源释放、锚点翻转与裁剪、RTL、明暗 System／Neutral、Reduced Motion 与窄窗口。

Popover 另有 arrow: PopupArrow?=None。`PopupArrow(width=10, height=5, paint: Paint?=None)` 是普通配置值，尺寸有限且非负，None paint 继承最终面板背景；没有背景时不画继承色箭头。箭头与面板共用进入／退出变换，依据实际翻转后的 OverlayLayout.side 与 anchor 中心定位，在圆角以内钳制；零尺寸或无可用边长时不画。箭头不新增输入或布局锚点，不改变正文实例、Tab 顺序或面板测量尺寸。尺寸按字体密度缩放，局部 paint 可以覆盖继承色。

## 29. Tooltip

`tooltip(trigger: View, content: View, configure: TooltipBuilder.() -> Unit = {})` 及 String／StyledText 正文重载、ChildrenBuilder 同名成员构造 TooltipProps／Tooltip。Props 的正文为 PanelContent；trigger 必需且保持原有交互。选项为 open: Binding<Boolean>?=None、side=Top、alignment=Center、gap=4、viewportPadding=8、maxWidth=320、openDelay=0ms、closeDelay=0ms、transitDelay=350ms、corridorPadding=6、focus=true、enabled=true、arrow=Some(PopupArrow())、handle=None、transition=Inherit、onOpenChange、onClosed、fonts／theme／style；builder 增加 key。尺寸与延迟使用相同有限非负校验。

未提供 open 时仅持有一份局部短期打开 State；提供时直接读写当前 Binding，不镜像、不提前求值。实际值改变后通知 onOpenChange，拒绝 setter 不合成关闭或回调。包装器只有无激活动作的区域和 anchor，观察子内容的 hover／focus，已有 Button 保留唯一 Press、动作和焦点；不会检查、克隆或改写 View。提示不请求／恢复焦点，正文整棵输入子树停用，不加入 Tab，也不执行自定义正文的按钮动作；面板本身仍可参与悬浮通路。键盘焦点立即打开，鼠标遵守 openDelay；Escape、触发器按下／激活、离开窗口或失焦关闭并取消等待，显式关闭沿 Hover 的离开后再进入规则。关闭不消费原触发器的动作。

默认 inverse 配色取 background.foreground／background.background；前景色先按其 alpha 与不透明 background.background 合成，作为不透明提示底色，避免系统半透明文字色透出后面的控件。12 字号、水平 padding=12、竖直=6、主题 small 圆角、自然宽度不超过 maxWidth，正文过长正常换行；自定义正文保留其样式。默认含箭头，100ms 淡入缩放位移，Reduced Motion 无动画。Portal 为 NonModal、focus=None、Escape／外部按下关闭且外部继续处理；退出重开保留正文实例。验收覆盖原触发动作只执行一次、延迟取消、Escape 抑制及重新进入、正文不可交互、拒绝绑定／换绑、定位／箭头翻转、禁用／失焦／卸载和静止停帧。

TooltipProps／HoverCardProps 及共用 builder 提供 longPress: LongPressOptions=LongPressOptions()，透传公共 Hover 的直接触摸入口。长按显示同一提示／卡片，释放后保持；组外按下、Escape、禁用与窗口失活按原关闭路径收束。Tooltip 在新的触发器接触开始时关闭已有提示，但不消费普通短按。子内容已处理的文本长按、直接拖动或滚动不会同时触发外层提示。enabled=false 只停止提示／卡片的打开行为，不把触发内容的输入或辅助功能节点标记为禁用；触发器自己的 enabled 仍独立生效，停用提示时不再提供可展开动作。

## 30. HoverCard

`hoverCard(trigger: View, content: View, configure: HoverCardBuilder.() -> Unit = {})` 及 ChildrenBuilder 同名成员构造 HoverCardProps／HoverCard。与 Tooltip 共用可选受控 open、定位、Hover 延迟／通路、回调、字体／主题／样式及生命周期规则；默认 side=Bottom、width=256、openDelay=600ms、closeDelay=300ms、transitDelay=350ms、corridorPadding=6、focus=true、arrow=None，其他默认与 Tooltip 相同，不提供 maxWidth。正文是完整 View，可选择文字、按按钮或编辑；悬浮打开不主动取走焦点，点击进入正文后普通焦点与 Hover 组内保持规则生效。没有模态屏障或自动焦点恢复。

面板默认 popover 配色、10 padding、主题 medium 圆角、foreground 10% 的 1 边框及 floating 阴影，100ms 动画与 Popover 相同。触发器可复用已有链接式 Button、头像或组合内容，包装不截取原动作。验收包含鼠标跨间隙进入正文、反向离开与有限通过期限、键盘入口、文字选择／正文动作、Escape、关闭后再次进入、当前回调与绑定、嵌套 Portal、明暗 System／Neutral、RTL 和 Reduced Motion。


## 31. Dialog 与 AlertDialog

`dialog(open: Binding<Boolean>, content: View, configure: DialogBuilder.() -> Unit = {})`、`alertDialog(open, content, configure: AlertDialogBuilder.() -> Unit = {})` 及 ChildrenBuilder 同名成员分别构造 DialogProps／Dialog 与 AlertDialogProps／AlertDialog。两者使用普通 Portal 的 Modal 模式、Viewport 定位、同一焦点会话与 Presence；不另建窗口、挂载树或焦点管理器。业务 Binding 必需，描述构造不读取它；触发器、关闭按钮及 Portal 写入后，仅实际值改变才通知最新 onOpenChange，外部直接写入不合成控件回调。同类型配置变化及退出中重开遵守既有实例保留规则。

共同配置在 Props.options: ModalOptions 中保存为不可变快照，三个 builder 直接展开同名配置成员。ModalOptions 的配置为 trigger: PopupTriggerSpec?=None、title／description: PanelContent?、header: View?=None、scrollable=false、scrollState: ScrollState?=None、focus=OverlayFocusOptions()、handle=None、enabled=true、viewportPadding=16、contentPadding=16、backdrop: Paint?=Some(Black 10%)、transition=Inherit、onOpenChange、onCloseRequest、onClosed、fonts／theme／style；builder 继承 PanelBuilder 的标题便利成员并增加 trigger(String／StyledText／View, PopupTriggerBuilder block)、header(View)、focus block、transition(AnimationSpec?)，key 沿正常描述规则。外部普通 Button 也可直接写同一 Binding，不要求内置 trigger。trigger 的 View 必须是非交互内容，内置 Button 是唯一激活目标，不检查或克隆 View。

Dialog 额外配置 width=384、footer: View?=None、showCloseButton=true、close: PopupTriggerSpec?=None、dismiss=OverlayDismiss(escape=true, outsidePress=CloseAndConsume)。默认关闭按钮是右上逻辑 End 的 Ghost／IconSm X，语义名称为 “Close”；Dialog／Sheet／Drawer 共用此默认入口。可通过 close 内容／样式替换或完全隐藏；自定义文字内容沿普通按钮取名，自定义图标可用 close 的 semantics.name 提供本地化名称。关闭按钮调用当前 OverlayHandle.requestClose，统一经过 veto 与受控 setter。Modal 禁止 CloseAndContinue。所有显式尺寸与 viewportPadding 有限且非负。关闭请求、失败帧屏障、嵌套域、初始／循环／恢复焦点和退出重开均沿 Portal 合同；Escape 一次只请求最上层，点击背景不穿透。

默认面板采用 popover 配色、foreground 10% 的 1 边框、主题 large 圆角、16 padding／区域间距，标题 16／500、描述 body／muted 色，header 自定义时替换标题和说明区域；关闭按钮为头部保留空间。footer 在面板底部，默认带顶边框、muted 50% 背景、16 padding 和下方圆角；正文滚动不移动 header／footer。scrollable=true 时复用 ScrollArea 的滚动控制与 ScrollViewport，正文占据可用的有限高度并可借用调用方 ScrollState，关闭不销毁借用状态；false 时正文按自然高度测量，并受可用高度与裁剪约束；切换 scrollable 保留同一正文与滚动 owner。正文的 16 内边距属于滚动内容，视口包含这段留白，不能紧贴子控件外框裁掉焦点环；页脚动作排列及标题排列不额外裁剪各自的布局外框，溢出仍受面板和显式视口约束。焦点环按主题的 outset 向外绘制，不增加控件测量尺寸，也不重复叠加环的 border width。视口过小时各区受有限非负约束，不产生负尺寸。100ms 淡入／缩放 95%→100%，遮罩只淡入不缩放，Reduced Motion 关闭动画。绘制、输入、编辑器光标与选区共用实际面板变换。

`dialogFooter(configure: ChildrenBuilder.() -> Unit): View` 及 ChildrenBuilder 同名成员构造 DialogFooterProps／DialogFooter；子项为普通 View，保留 key 与输入归属。可用宽度足够时按逻辑顺序靠 End 排列，间距 8；不足以容纳自然宽度时反向纵排、占满可用宽度，符合窄屏取消／确认次序。它不注入或改写按钮动作。

AlertDialog 不提供外部点击关闭或右上关闭按钮。额外配置 size: AlertDialogSize=Default（Default 最大宽度 384，Sm 为 320）、media: View?=None、action: View?=None、cancel: PopupTriggerSpec=Outline 的本地化可替换 “Cancel”。media 使用 40 方框、muted 背景和 6 圆角；较宽的 Default 将媒体与标题说明并列，窄宽和 Sm 居中纵排。footer 保留取消按钮，可选 action 是原样组合的真实业务 View；提供 action(String, onClick, ButtonBuilder block) 便利入口，但不自动关闭、提交或管理异步状态。应用在动作中决定是否写 open，提交期间可通过自身 enabled／onCloseRequest 控制继续打开。默认初始焦点为当前 cancel 的 FocusHandle（未提供时用本挂载自有 handle），明确 focus.initialFocus 可覆盖；Escape 走关闭／取消路径，绝不激活 action。取消与 Escape 都经过 onCloseRequest 和当前 Binding，拒绝时继续打开。Sm 的两项操作采用等宽两列；Default 使用响应式 DialogFooter，只有取消时保持普通单项布局。

验收包括普通／受控拒绝／veto、外部点击不穿透、Enter／Space／Escape、默认取消与明确初始焦点、嵌套域及恢复、最新 Props／Binding、滚动正文和固定 footer、窄宽／零约束／RTL、退出重开保留局部状态、卸载与静止停帧。

## 32. Sheet

`sheet(open: Binding<Boolean>, content: View, configure: SheetBuilder.() -> Unit = {})` 及 ChildrenBuilder 同名成员构造 SheetProps／Sheet。共享 Dialog 的受控状态、触发器、标题／描述／自定义 header、footer、关闭按钮、滚动正文、焦点、dismiss、回调、字体／主题／样式和模态生命周期；不提供拖动或 snap，那属于 Drawer。

SheetSide 为 Top／Bottom／Start／End，默认 End；Start／End 在每次布局按当前 LayoutDirection 转为物理侧，不重挂载内容。width: Double?=None 只控制 Start／End 的宽度，默认取视口 75% 与 384 中较小者；height: Double?=None 只控制 Top／Bottom 的高度，默认自然内容高度。垂直侧铺满视口高度，水平侧铺满视口宽度；明确主轴尺寸受视口约束。viewportPadding 默认 0，可显式保留边缘留白；所有尺寸有限且非负。

默认面板采用 popover 配色、直角、内侧 1 边框与 floating 阴影；header／body／footer padding=16，header 标题／描述间距=2，footer 贴近底部，普通正文和 footer 的业务 View 保持原样。关闭按钮放在逻辑 End 上方。默认 200ms 淡入并从对应物理侧向内移动 40，遮罩只随同一 Presence 淡入；Reduced Motion 无动画。侧别、尺寸、主题与方向改变更新同一内容实例及输入变换，关闭恢复遵守 Portal。验收覆盖四边／RTL、可调宽高、滚动和固定操作区、嵌套 Dialog、拒绝关闭、退出重开与借用状态保留。

## 33. DropdownMenu、ContextMenu 与 Menubar

三个入口共享 `MenuContent(entries: Array<MenuEntry>)`、菜单行、roving KeyNavigation、Typeahead、Hover 通路和 Portal。MenuContent 在新快照入口检查同级显式 key 唯一，不以标题作为身份；相同标题合法，子菜单各有独立 key 空间。MenuEntry 为 Action(item, onSelect, closeOnSelect=true)、Checkbox(item, checked: Binding<Boolean>, closeOnSelect=false, onCheckedChange)、Radio(item, isSelected, onSelect, closeOnSelect=false)、Submenu(item, content)、Label(key, content: PanelContent, inset=false)、Separator(key)。MenuItemSpec 保存 key、label（同时作为搜索文字）、enabled=true、destructive=false、inset=false、可选 content／icon／shortcut、FocusOptions 和 ButtonStyle。自定义行正文／图标为非交互 View，唯一 Press 执行动作；Label、Separator 不成为焦点或候选。

`menu { ... }` 用 MenuBuilder 收集 item／checkboxItem／radioItem／submenu／label／separator／add。radioItem 的领域值与 Binding 使用同一 `T: Equals<T>`，内部只封装读取与选择闭包，不把领域值转换成 Any 或字符串；只在 setter 实际采纳变化后通知 onValueChange。Checkbox 同样通知实际采纳值。所有动作读取当前 Props，禁用项不执行；Action／Radio 回调正常返回后才执行 closeOnSelect，异常沿正常 UI 路径传播。选择、悬浮焦点和 open 各自独立，重排保持 keyed 实例／当前焦点，缺失或禁用项不被错误激活。

共同 MenuOptions 保存 width=192（有限非负逻辑长度）、mode=NonModal、loop=true、enabled=true、fonts／theme／style、transition=Inherit、typeahead=700ms 且默认 Unicode casefold 前缀匹配、submenuHover（open=100ms、close=150ms、transit=350ms、padding=6、focus=false）。面板使用 popover 配色、foreground 10% 的 1 边框、主题 medium 圆角、4 padding、floating 阴影和 100ms 淡入缩放位移；根／子菜单都受视口约束并滚动显露候选。行文字为 14／20、400，逻辑两侧 6、上下 4、间距 6、主题 small 圆角；inset 为起侧 28；当前焦点或子菜单打开使用 accent 配色；指针进入／移动请求该行焦点，键盘导航后静止指针所在旧行不保留额外高亮，destructive 使用 destructive 文字及明／暗 10%／20% 填色。Checkbox／Radio 的 16 check 位于逻辑 End；快捷键显示 window 对同一 ShortcutChord 的平台标签，不自行注册动作。图标、快捷键和指示符保留自然宽度，普通标题使用剩余空间并单行省略；快捷键保持单行及平台标签的 LTR 顺序，不因窄菜单换行。Label 为 12／16、500、muted 色。局部样式最终覆盖，字体尺度来自 Theme。

`dropdownMenu(open: Binding<Boolean>, content: MenuContent, configure: DropdownMenuBuilder.() -> Unit = {})` 构造 DropdownMenuProps／DropdownMenu。trigger 使用 PopupTriggerSpec，外部 anchor 可替代内置 trigger；至少有其一。默认 Bottom／Start、gap=4、viewportPadding=8、anchorVisibility=Close；可配置 handle、OverlayFocusOptions、dismiss、onOpenChange／onCloseRequest／onClosed。触发器是唯一 Button，支持 group: GroupPosition? 与 ButtonGroup 连接表面。普通激活／ArrowDown 进入首个有效项，ArrowUp 进入末项；没有有效项时沿 Portal 的默认焦点退路。非模态外部按下关闭并继续，Modal 消费且禁止 CloseAndContinue。拒绝 setter／veto 保持实际状态，外部赋值不伪造通知。

菜单内 Up／Down／Home／End 导航跳过 disabled 和装饰项，Enter／Space 选择；loop 同时控制菜单行和 Menubar 入口的首尾循环，false 时在边界停留。typeahead 使用现有非编辑逻辑字符协议，不创建 TextEditorState。指针移动将焦点移到可用行，子菜单通过 Hover 延迟及已提交几何走廊打开；悬浮打开使用 autoFocus=false 的焦点会话，不主动移动至子菜单，指针进入后关闭仍按同一会话恢复父行；键盘逻辑 End 进入首项，逻辑 Start 退出子菜单并恢复其父行，RTL 对调左右。Escape 只关闭最内层。Tab／Shift+Tab 请求关闭整条菜单链，保存方向，在根 onClosed 后通过 ComponentScope.moveFocus 从恢复的入口继续；拒绝关闭时保持菜单，退出期间重开清除旧续行意图。所有层共享根关闭请求，不在多个层重复业务回调。

`contextMenu(content: View, menu: MenuContent, configure: ContextMenuBuilder.() -> Unit = {})` 构造 ContextMenuProps／ContextMenu；open 可选，缺省为该挂载的本地 State，其他菜单选项及回调同上。右键 Press 使用原生事件的窗口逻辑坐标打开 AtPoint，消费此右键动作而不触发原内容主动作；没有有效已提交区域时不打开。Menu 键或 Shift+F10 在焦点所属内容的作用域打开，以已提交内容矩形逻辑起侧下角定位，不猜测未放置几何。包装区域提供 tabStop=false 的焦点退路，原内容的按钮／选择／编辑保留各自输入所有权；键盘打开不覆盖原后代焦点。

右键与键盘入口均沿普通默认动作从内向外处理。命中后代自己的 ContextMenu 或文字菜单时，由后代先消费，外层菜单不抢先打开；禁用的内层菜单不消费，允许仍有效的外层入口处理。ContextMenu 的 enabled 只控制菜单入口，不禁用所包装的正文或其后代；正文保留自身的输入与无障碍 enabled 状态。Portal 菜单内容按 UI 无障碍规范从窗口语义根发布，虚拟表格行内的菜单同样可由原生客户端读取和执行。

ContextMenuProps 与 ContextMenuBuilder 的 longPress 默认为 LongPressOptions()，通过公共 LongPress 接入 Touch／Pen；可单独关闭或配置延迟、移动容差。成功后以真实接触的窗口逻辑位置打开同一菜单，正文已有焦点保留，无焦点时沿同一包装退路。普通短按仍交给正文，内层文本长按或滚动已接管时不再打开外层菜单；菜单已经打开、触发器禁用或失效时不另建候选。关闭触摸长按不改变右键、Menu 键和 Shift+F10。

`menubar(open: Binding<ViewKey?>, configure: MenubarBuilder.() -> Unit = {})` 构造 MenubarProps／Menubar；menu(key, trigger, content) 添加 MenubarEntry。外部 None／缺失／禁用 key 保留原值且不打开对应层。trigger 共享横向 roving 导航；关闭时左右只移动焦点，打开时左右／hover 切换菜单，Down／Up 进入首／末项，子菜单方向键优先。切换设置新的菜单 key 并请求聚焦其入口；各根以 OverlayFocusOptions.restoreTarget 指定自己的入口，约束模式阻止提前聚焦时，Escape 后仍恢复当前入口，旧层恢复不得覆盖新意图。hover 切换只响应相应焦点模式允许的背景指针事件。默认横向 2 spacing、含边框的 4 padding、32 高、background 配色、1 border、主题 medium 圆角；trigger 为 24 高、6／2 padding、主题 small 圆角的无边框表面，hover／打开使用 muted 配色。宽窄、明暗、RTL 和动态条目变化保留稳定 key。三个入口均有 ChildrenBuilder 真正成员 DSL。

验收覆盖动作／勾选／单选、快捷键标签、重复 key 错误、类型化 DSL、真实 typeahead／roving／Tab 续行、右键及键盘菜单、多根切换、嵌套／悬浮通路、拒绝绑定／veto／最新回调、禁用／零尺寸／重排／卸载、长菜单滚动、主题／RTL、退出重开与静止停帧；Breadcrumb、InputGroup、ButtonGroup 和 Dialog 组合复用同一实现。


## 34. Select

`select<T: Equals<T>>(value: Binding<T?>, choices: Array<Choice<T>>, configure: SelectBuilder<T>.() -> Unit = {})` 以及省略 choices 的部件 DSL 构造 SelectProps／Select。SelectContent 保存带明确 key 的 SelectEntry.Item(SelectItem(choice, content?, icon?, focus, style))、Label(key, PanelContent)、Separator(key)；key 与候选值唯一。Builder.item、label、separator、group 组成有序候选，ChildrenBuilder 提供同名入口。显示文本只用于展示与 typeahead，不作为身份。选择、活动焦点与 open 各自独立；open 可借用外部 Binding，缺省为挂载内 State。未知或禁用的外部选择保留原值，不写回或自动改选；未知值显示 unavailableText，None 显示 placeholder。

唯一的 Button trigger 支持 Default／Sm（32／28 高）、width、invalid、enabled、ButtonStyle、ThemeSource、fonts、FocusOptions、labelTarget、group 与自定义 valueContent／icon。默认最小自然宽 144、1 input 边框、8 圆角（Sm 为 10）、单行省略、14 正文、16 chevron；逻辑起／止 padding 为 10／8。Dark 底色与 hover 分别使用 input 原 alpha 的 30%／50%，局部 surface 与状态覆盖仍优先。焦点环、校验、禁用及父级连接表面沿已有 Button 合同。FieldTarget 标签只聚焦当前 trigger。

触发器的语义 value 独立于名称，来自当前 Choice.label；设置显式 name 或 Field 标签后仍可读取所选值。已知但禁用的选择保留真实标签，未知外部值使用 unavailableText，None 不发布选择值，空标签保留为空字符串。自定义 valueContent 不改变该值，也不因语义查询而构造 View；外部选择及标签更新同步到同一节点，不伪造选择通知。名称依次采用显式 name、实际 labelledBy（包括 FieldTarget 连接的标签）、当前选择文字；无选择且没有标签时才使用 placeholder。仅绑定 FieldTarget 而没有实际标签，不阻止选择文字回退。

默认 SelectPosition.ItemAligned 通过 UI ContentAligned 和 popup 根 LayoutMetrics.overlayAnchor 对齐打开时的可用选中行；无可用选择时退回 Anchored。SelectPosition.Popup 总是侧边定位。两者使用同一个 ScrollViewport、最终绘制及命中几何，不访问内部节点。面板匹配 trigger 宽度，受 maxHeight（默认 320）及视口限制，4 padding、主题 medium 圆角、popover 配色、1 ring 和浮层阴影。候选默认 28 高、14 字、主题 small 圆角、逻辑末端 16 勾选标记；分组标签和分隔线沿菜单部件。打开时显露选中行，退出期间重开也按当次选择重新对齐；本次打开首次 Accepted 的局部滚动参考用于后续对齐；用户滚动不使面板跟随上下移动。长列表使用有限候选的普通滚动；溢出时默认显示上下 24 高的滚动按钮，点击或悬停按行滚动，窗口失焦／隐藏／禁用／到达边界／卸载停止计时。

Enter／Space／ArrowDown 打开并聚焦可用选择，否则首项；ArrowUp 在没有可用选择时进入末项。打开后复用 roving 真实焦点及 typeahead，Up／Down／Home／End 跳过禁用项和装饰项，Enter／Space 提交。关闭时字符 typeahead 直接选择匹配项。提交读取最新 Props 和 Binding，通知实际被采纳的变化；setter 拒绝时保持打开，选择成功再请求关闭，关闭 veto 可保留当前面板。Escape／外部按下按 Portal 合同关闭和恢复，Tab／Shift+Tab 在实际 onClosed 后沿原方向继续；退出期间重开清除旧续行。可配置 mode、loop、typeahead、popupFocus、handle、onValueChange／onOpenChange／onCloseRequest／onClosed；外部赋值不伪造用户通知。ItemAligned 缺省无过渡，Popup 缺省 100ms 淡入缩放，显式 transition 与主题减少动画策略继续生效。

验收覆盖受控／本地开关、未知与禁用选择、重复身份、分组、自定义正文、两种定位及窗口边缘／RTL、长列表初始显露和滚动稳定、真实键盘／鼠标／typeahead、拒绝更新和关闭、标签、退出重开、动态候选／主题／窄宽、卸载及静止停帧。

## 35. Command

`command(source: CommandSource, query: TextEditorState, configure: CommandBuilder.() -> Unit = {})` 及 ChildrenBuilder 同名成员构造 CommandProps／Command。CommandProps 保存 source、input: InputProps（query 为 input.state）、active: Binding<ViewKey?>?=None、filter=Ranked、autoHighlight=true、loop=true、width=320、maxHeight=288、empty（默认 “No results found.”）、showSearchIcon=true、searchIcon: View?=None、scroll: ScrollState?=None、listHandle: VirtualListHandle?=None、panelStyle 和 onSelect(ViewKey)。CommandBuilder 继承 InputBuilder，完整复用输入的样式、主题、字体、焦点、标签、编辑策略及通知；style 配置输入外观，panelStyle 配置整体外观，empty 接受 String／StyledText／View。尺寸有限非负，width 指含内边距的外框；空结果按实际内容测量并限制在 maxHeight 内。输入是唯一 Tab 目标；列表只改变活动 key，不抢走编辑焦点。

CommandSource 是不可变元数据快照，继承 NavigationSource，增加 itemCount 和 entryAt(index)。count 包括装饰项，itemCount 只计实际命令（含 disabled），默认 keyAt／enabledAt／searchTextAt 从对应条目得到；indexOfKey 由来源保证稳定映射。CommandEntry 为 Item(CommandItem)、Label(key, PanelContent)、Separator(key)。CommandItem 包含显式 key、label、onSelect、enabled=true、keywords=[]、content／icon／shortcut=None 和 style；自定义内容与图标非交互，唯一激活区域由命令行创建，shortcut 只显示现有 ShortcutChord 的平台标签。CommandContent(entries) 是数组快照，检查所有 key 显式且唯一并建立索引；`commandItems { item(key, label, action) { ... }; group(key, title) { ... }; separator(key) }` 生成它。相同 label 合法。

Ranked 模式使用 cmdk 的 MIT 评分算法，连续匹配、词首、大小写、跳跃和有限相邻换位的权重保持上游规则；索引采用 Unicode 标量，大小写展开保留原字符映射，不将 UTF-8 字节当作字符。空 query 保留来源顺序；有 query 时排除零分条目，组内按分数降序，组按最高分降序，同分保持输入顺序，空组和首尾分隔符移除。Custom(score) 用有限非负的 `(CommandItem, String) -> Double` 替代评分；Provided 直接消费来源和顺序，不二次筛选排序。只在 Props 快照或已提交 query 改变时重新计算，不因高亮、光标闪烁或滚动重复评分。来源 itemCount 为零时显示 empty，装饰行不进入导航。

active 缺省由本挂载持有，外部 active 则使用当前 Binding。有效 key 在重排中保留；消失／禁用后清空，autoHighlight=true 再选择首个可用候选，false 保持 None。Up／Down／Home／End 复用 ActiveItems，在输入框默认编辑动作之前处理；Enter 仅激活本次结果中的有效活动项，无候选时不提交旧 key，Shift／Primary 等修饰组合仍交给编辑器。输入法总是在 Window 层先解释按键；若之后仍有活动 composition，而原生层继续转发上述候选键，则消费该键，既不导航／激活命令，也不让普通光标移动或提交默认动作间接结束组合；preedit 不参加筛选。Escape 继续沿 IME／Portal 顺序处理。指针移动高亮可用项，按下／松开使用 Press 的取消及禁用合同，真实焦点留在输入；调用条目动作后通知 onSelect，既不自行关闭 Dialog，也不注册全局快捷键。

默认外观为 popover 配色、12 圆角和 4 内边距；搜索输入用 InputGroup、32 高、8 圆角及 16 搜索图标。列表最大高度 288，滚动条隐藏、滚动残量限制在列表；组标题 12／500、muted 色，条目正文 14／20、逻辑水平 padding 8／垂直 6、4 圆角、图标 16；活动行 muted 背景，disabled 整行 50% 透明度，shortcut 为 12，未带 shortcut 的活动行显示末尾勾号。尺寸随主题正文密度缩放，RTL 解析逻辑顺序；单行省略的条目正文继承布局方向并沿逻辑 Start 对齐，平台快捷键保留 LTR。VirtualList 消费同一元数据，只有可见／overscan 项创建 View，活动项通过 scrollToItem 显露且不调用 focusItem；调用方可提供超大 Provided 来源。Dialog 通过普通 `dialog(open, command(...))` 组合，初始焦点指定该输入的 FocusHandle，动作和关闭策略由应用决定；借用编辑器／字体／滚动模型卸载后保留。

Command 的 VirtualList 用同一 CommandRows 快照提供 ItemSemantics：实际命令的名称来自 label，enabled 来自命令与输入的实际资格；活动高亮不是业务选择，不发布为 selected 或键盘焦点。组标题仅在 PanelContent 有明确文字时提供名称，自定义 View 不为取名而构造。名称查询与离屏描述不 build、滚动或执行命令。实际挂载行提供 Button 语义并合并装饰文字；辅助技术沿同一按 key 选择入口执行当前命令及 onSelect，禁用／组合中拒绝，旧 key 不转发到另一项。该入口不请求输入焦点，指针与键盘原有焦点行为保留。

## 36. Combobox

`combobox(value, choices, query) { ... }` 同时提供 `Binding<T?>` 单选及 `Binding<Array<T>>` 多选重载，`T: Equals<T>`，query 为调用方的唯一 TextEditorState。choices 接受 ChoiceSource<T> 或小规模 Array<Choice<T>>。ComboboxProps 保存 ComboboxSelection.Single／Multiple、source 和 InputProps；ComboboxBuilder<T> 继承 InputBuilder，输入样式、字体、焦点、标签、编辑策略和通知直接沿用。选择值、已提交 query、active key 和 open 为四份不同含义的状态；搜索和导航不写入选择，外部替换选择不打开弹窗，也不改写 query。

ChoiceSource<T> 继承 NavigationSource，提供 choiceCount、entryAt(index) 和 indexOfValue(value)；count 包括装饰行，choiceCount 包括所有实际选项（含 disabled），keyAt／enabledAt／searchTextAt 有基于 entry 的缺省实现。ChoiceEntry<T> 为 Item(ChoiceItem<T>)、Label(key, PanelContent)、Separator(key)。ChoiceItem 保存原有 Choice<T> 及 keywords、非交互 content／icon、style。ChoiceContent(entries) 检查显式唯一 key 和唯一领域值并建立 key 索引；`choiceItems<T> { item(choice) { ... }; group(key, title) { ... }; separator(key) }` 生成快照。大来源自行保证此合同并提供 key／value 定位，Provided 模式不为筛选枚举全部元数据，View 只在虚拟列表需要时创建。

ComboboxFilter.Contains 为默认，使用 Unicode case-fold 后的 label／keywords 包含匹配，保持输入顺序，移除空组与首尾分隔。Custom 接受 `(ChoiceItem<T>, String) -> Boolean`，Provided 不再次筛选。结果仅在 Props 快照或 committedText 改变后重算。可选 customChoice(query) 在非空已提交查询时提供一个额外 Choice 或返回 None；来源中已存在该领域值时不重复追加，新 key 必须显式且唯一，不会将显示文字当身份。空结果使用 empty 内容，不能成为活动项。active 可绑定或由本挂载持有，重排保留有效 key，消失／禁用后清空，autoHighlight（默认 false）可再选首项；键盘主动打开则选择已选项或相应端点。候选复用 Command 的 ActiveItems 路由，真实焦点留在输入，composition 处理及外层事件取消与第 35 节相同。

单选提交当前有效候选，多选切换该值并按选择顺序显示 chips。onValueChange／onValuesChange 仅在 setter 采纳的实际值改变后通知；拒绝选择不清 query、不关闭。clearQueryOnSelect 默认 true；closeOnSelect 默认按模式取单选 true／多选 false，可显式覆盖。showClear 默认 false，清空选值与查询并返回输入；输入为空且无 composition 时 Backspace 删除最后 chip，chip 的独立删除按钮支持左右方向、Home／End、Backspace／Delete，并按逻辑方向切换焦点。删除被拒绝时不假报成功。已有选择不在来源中仍被保留，显示 valueText(value) 或 unavailableText（默认 “Unavailable selection”），不在 render 中写 Binding。

inputPlacement 默认 Inline：InputGroup 包含搜索输入和可选展开／清空按钮，多选 chips 与输入在同一表面内换行；单选在空 query 时用当前值文字作为输入的前景色提示，实际 query 仍为空。Popup 模式由普通按钮显示值，搜索输入放在弹窗内；labelTarget 关联当前可见入口。showTrigger 默认 true，width=240、maxHeight=252，popupWidth 可独立指定，尺寸有限非负。open／active／scroll／listHandle／OverlayHandle 均可借用；默认点击输入或实际已提交编辑可打开，程序改 query 不自行打开。enabled=false 或 readOnly 禁止打开和选择；禁用与卸载取消 Press／导航，不关闭借用模型。

弹窗使用同一 Portal 锚定入口，默认 Bottom／Start、gap=4、viewportPadding=8，popover 配色、8 圆角、1 像素 foreground 10% 边框、floating 阴影和 100ms 动画，Reduced Motion 复用主题。Inline 不把焦点移入列表，Popup 初始聚焦搜索并在关闭后恢复入口；Tab 关闭后沿原方向移出，Escape／外点／veto／退出重开沿用 Portal，不保存第二套关闭会话。候选行正文 14、垂直 padding=4、逻辑开始 padding=6、末尾勾号宽 16；组标题 12、muted、padding 8／6，列表 padding=4，活动行 accent 背景／前景、disabled 整行 50% 透明度。chips 为 21 高、12 字号、muted 背景、4 圆角，换行间距 4，最小输入宽 64；芯片旁的 Bare 输入仅按正文与水平 4 的内缩测量，32 的默认建议高度由 InputGroup 外框承担，不能再叠加一份独立输入高度。表面完整复用 InputGroup 的焦点环与 invalid。RTL 解析布局与段落方向，按钮值文字单行省略。popupStyle／triggerStyle 及行 style 提供通常的局部外观覆盖。

Combobox 的条目描述读取本次筛选结果与 render 捕获的选择值，不能在已发布描述的 getter 中读取正在变化的 Binding。名称来自 Choice.label，selected 只表达实际领域值是否被选中；active 高亮与编辑焦点保持独立。单选实际行使用 RadioButton，重复选择不取消单选；多选使用 Checkbox，Press 切换该值，checked 与逻辑条目的 selected 来自同一选择模型。辅助技术复用选择入口及其 setter 采纳检查，拒绝时返回 Rejected 且不清 query、不关闭；正常采纳后仍执行原清查询、关闭与通知策略，不额外请求编辑焦点。描述／查询不创建离屏行；需操作远处条目时，沿已有 Realize／Reveal 取得真实行控件。

## 37. NavigationMenu

`navigationMenu(open: Binding<ViewKey?>? = None) { ... }` 创建 NavigationMenuProps／NavigationMenu。builder 的 `item(key, label, content) { ... }` 接受 String／StyledText／非交互 View 触发内容，`link(key, label, onNavigate) { ... }` 添加一级链接；`add(entry)` 接收明确的 NavigationMenuEntry.Panel／Link。条目 key 必须显式且同级唯一，显示文字可重复。Panel 保存 PopupTriggerSpec、普通 View 正文、width=360、可选 initialFocus 和局部 panelStyle；Link 保存 NavigationMenuLinkProps。链接和内容面板没有命令菜单的勾选、单选、typeahead 或菜单项动作规则。

根提供 orientation=Horizontal、viewport=true、alignment=Start、loop=true、enabled=true、fonts／theme、style、popupStyle、gap=8、viewportPadding=8、hover 和 transition。默认 HoverOptions 为打开／关闭各 50ms、跨间隙上限 350ms、走廊内扩 6；共用既有 Hover 和原生 deadline。viewport=true 时面板锚定整个入口列表，false 时锚定当前触发器；横向面板在下方，纵向面板在逻辑末端，并遵守 Portal 的翻转与可用空间约束。有效面板由唯一 open key 决定，缺失／禁用 key 不显示内容也不暗写借用 Binding；onOpenChange 只通知 setter 采纳的实际变化。

列表保留内容自然宽度，在父级给予额外宽度时沿逻辑起点对齐，布局锚点取实际列表矩形。一级入口保留普通 Tab 顺序，主轴方向键及 Home／End 通过 KeyNavigation 跳过禁用项，循环由 loop 控制；有面板打开时切换入口会切换相应内容，链接入口关闭面板。横向 Down 或纵向逻辑末端方向键打开当前面板并聚焦 initialFocus 或首个可聚焦内容；Enter／Space 使用入口唯一 Press。悬浮打开不抢焦点，面板内的普通链接、表单和其他控件保持自身按键行为；Tab 可从触发器进入逻辑上的面板内容并继续移出。内容获得焦点后离开指针不会关闭，焦点和指针均离开后按 Hover 延迟关闭。程序打开但尚未进入悬浮或内容焦点会话时，不因指针原本在外面而自动关闭；hover.focus 可显式开启入口焦点触发，默认关闭。Escape／外点／受控关闭复用 Portal；onCloseRequest(key, reason) 可以拒绝关闭，onClosed(key, reason) 观察完整退出，关闭后的焦点按原非模态恢复规则处理。切换面板立即退去旧面板，防止旧内容在新内容上叠放；外部关闭保留正常退出过渡。禁用和卸载收尾 Hover、Press、动画及焦点，不清空应用模型。

`navigationMenuLink(label, onNavigate) { ... }` 提供独立内容链接，label 接受 String／StyledText／非交互 View，builder 继承 ButtonBuilder，另有 active=false 和 inPanel=true。NavigationMenuLinkProps 保留 ButtonProps、active 与 inPanel。唯一 Button 执行 onNavigate，应用负责实际路由及面板内链接是否关闭根；一级 link 激活时关闭当前面板。active 表示当前页面，不等于焦点或展开状态。自定义正文可组合标题、说明、图标和分栏，普通 View 内容不被遍历或改写。

Nova 入口建议高 36、正文 14／500、圆角 8、横向内缩 10／纵向 6；入口无外围边框，hover／focus 使用 muted，展开或 active 的静态背景为 muted 50%。面板内链接使用 8 padding、6 圆角和普通字重，保留完整焦点环。面板为 popover 配色、1 像素 foreground 10% 边线、8 圆角、4 padding 和 floating 阴影；焦点环的外绘制空间由内容留白承担。箭头宽 12，300ms 旋转；面板 350ms 进入、150ms 退出，淡入并从 90% 缩放到原尺寸；显式 transition 和主题 Reduced Motion 同时约束这些动画。方向热切换更新布局、侧边定位、段落和图标，不重挂载同 key 的入口。

## 38. Resizable

`resizable(sizes: Binding<Array<ResizableSize>>) { panel(key, content) { ... }; handle(afterKey) { ... } }` 创建 ResizableProps／Resizable。ResizableSize 为显式 key、fraction（有限 0..1）与 collapsed=false；展开项的 fraction 按相对权重分配，全部为零时等分。缺失项使用等权默认值，未知 key 保留，显示和窗口缩放不暗写 Binding。模型 key 唯一。折叠项保留最近展开时占全部面板实际长度的比例，恢复时用当前总长换算并受相邻面板约束；不允许折叠的面板忽略模型中的 collapsed，不改写模型。

每个 ResizablePanelProps 保存唯一显式 key、普通 View 正文、minimum=0、maximum=None、collapsible=false、collapsedSize=0 和 style。尺寸为有限非负逻辑长度，maximum 不小于 minimum，可折叠项的 collapsedSize 不超过 minimum。面板之间自动生成一个把手，handle(afterKey) 覆盖其 withHandle／enabled／FocusOptions／style／hitWidth；hitWidth 默认为 20，是有限正的主题密度逻辑宽度，只改变以分隔线为中心的命中带，不改变面板分配或可见线宽。最后一个面板没有后继，不挂载把手的输入、焦点或无障碍节点；单个面板因此没有把手。面板以反向场景顺序呈现，使每个尾部分隔把手覆盖后一个面板的交互内容；逻辑挂载、Tab 和语义阅读顺序仍按声明顺序。afterKey 必须对应一个有后继的面板且不重复。根支持 orientation=Horizontal、enabled=true、withHandle=false、length=None、keyboardStep=10、dragThreshold=4、theme、style、clip=false、onSizesChange／onSizesCommit／onSizesCancel。有限父约束内默认占满主轴，未约束时取 length 或 320；交叉轴可用空间有限时铺满，否则取正文自然尺寸。

分配复用 allocateFlex：折叠项使用 collapsedSize，展开项按比例和 min／max 分配剩余长度；分隔线占 1 主题密度单位。最小尺寸总和超出可用长度时保留明确 overflow，不产生负面板；所有项到达 maximum 后允许尾部空白。逻辑顺序和 key 稳定，横向 RTL 只转换放置坐标与拖动符号。正文按面板边界裁剪，零尺寸正文不放置但保留挂载；缩放、方向切换、重排和折叠恢复不替换正文实例。根仅在 clip=true 或明确 style.clipContent 时裁剪，焦点环向外绘制且不增加分隔线布局尺寸。

鼠标、Touch／Pen 拖动复用同一个 Drag 的主轴阈值、归属与取消；第二触点取消当前单接触拖动，不提交尺寸。仅通过 resizePair 转移相邻两项的实际长度，保留这对及其他面板总长。可折叠项的 collapsedSize 与 minimum 之间不作为持久尺寸，取距离目标最近的合法展开／折叠边界。写回展开项比例以复现实际分配，折叠项保留恢复比例，未知模型项不丢弃。onSizesChange 只报告 setter 实际采纳的变化；松开后整体有变化时调用一次 onSizesCommit。取消在 Binding 未被外部替换且配置兼容时恢复手势前模型，再通知 onSizesCancel(value, reason)；外部更新、相邻项／约束／方向变化、禁用、窗口尺寸变化、失焦、零几何、阻止默认释放及卸载都终止手势，不覆盖新的外部状态。

把手保留普通 Tab 顺序，主轴方向键按物理方向调整（水平 RTL 对换），PageUp／PageDown 增／减十倍步长，Home／End 到达相邻约束端点。Enter 折叠／恢复相邻的第一个可折叠面板；Escape 取消当前拖动。一次有效键操作提交一次，拒绝 Binding 不假报提交。只有把手焦点处理这些键，正文编辑／按键保留自身默认行为。把手使用 1 像素 border 色分隔线、居中的 hitWidth 命中带，可选 4×24 圆角握柄（纵向布局旋转），可见焦点使用 ring 色 1 像素外环；光标为对应轴的系统 resize 光标，无持续动画或轮询。

## 39. Carousel

`carousel(source: ItemSource) { ... }` 与 `carousel { item(key, content) { ... } }` 创建 CarouselProps／Carousel。复用 ItemSource 的不可变快照约定，key 必须显式且唯一；普通有限轮播保留每个项目的唯一挂载实例，数据源变化更新描述，同 key 重排保留局部状态。CarouselItemSize 为 Fraction、Length 或 Content：Fraction 是视口内主轴长度的比例，并减去 `spacing * (1 - fraction)`，使等分项目及间距可以正好容纳；Length 是逻辑长度，Content 使用正文真实测量。比例必须有限且大于零，长度／间距／内缩非负有限。DSL 的 item 配置 size 与 style；外部 source 用 itemSize(index) 提供同一规则。

根支持 orientation=Horizontal、selected: Binding<Long>?=None、initialIndex=0、loop=false、enabled=true、length=None、spacing=16、dragThreshold=4、projectionSeconds=0.15、autoplay=None、handle、theme、style、viewport、previous／next 及 onSelect(index, key)／onDragCancel(reason)。不受控时保留已选 key，删除它后夹取原索引；受控索引按当前 source 解释，越界仅夹取显示，不暗写应用状态。选择请求只通知 setter 实际采纳的索引／key，不因 resize、主题或方向变化假报选择。CarouselHandle 仅绑定一个活动挂载，提供 snapshot、position、snapPositions、previous／next／scrollTo(index, animated)，未挂载或无有效几何时返回 false；卸载解除绑定。

主轴有限时填可用长度，无界时默认 320；length 可明确覆盖。默认两侧各为导航按钮保留 48 密度单位，按钮 32、圆形 Outline；窄宽保留合法零尺寸视口。viewport 默认各边 4 内缩，为正文焦点环提供绘制空间，内部裁剪与输入几何同变换；交叉轴取正文自然尺寸并遵守父约束。完全离屏项目继续逻辑更新，但暂停子树帧请求并退出输入／Tab 顺序；重新可见后在 Accepted 几何后恢复。横向按逻辑起点排列、RTL 对换物理方向，纵向向下为下一项。

吸附由实际测量项目起点产生。非循环位置夹在 0 与内容末端减视口之间，重合的尾部锚点不产生无意义的上一／下一动作；不足一屏时两个方向都不可用。循环按实际总长和接缝间距移动同一批内容，每个 key 仅有一个交互实例；仅在移走任一项后余下环长仍可覆盖视口时启用，否则按非循环处理。内容、尺寸、方向或外部定位改变使旧拖动／动画目标失效，以当前选择重新定位；不清空项目状态。

鼠标、Touch／Pen 的 Drag 到达主轴阈值后认领原输入路径并取消子项 Press，未达阈值保留子项点击；释放用当前位置、速度和 snapTarget 投影到实际锚点。循环选择最近的相邻周期目标，完成后归一化坐标；非循环越界有有限阻力，释放吸附。Escape、失焦、禁用、几何失效、阻止默认释放及卸载结束手势，取消回到当前选择且不改写选择 Binding。正文按键保留自己的默认动作；仅视口自身焦点处理主轴方向键、Home／End 与 PageUp／PageDown（一屏），普通 Tab 和按钮 Press 独立。

CarouselAutoplay(interval) 是显式配置，interval 必须大于零。轮播区域内有活动触点（含尚未达到拖动阈值的候选及导航按钮）时暂停，最后一个接触结束或取消后重新等待完整 interval，不依赖 hover 或焦点暂停开关。只在可见、窗口活动、可继续前进、未拖动／未动画且未命中 pauseOnHover=true 或 pauseOnFocus=true 时预约一个原生 deadline；暂停取消预约，恢复后等待完整 interval，不补播隐藏期间的轮次。待播放时 interval 改变从这次配置更新重新等待完整新间隔；相同间隔的重复刷新保留原截止点。一次迟到回调至多前进一项，完成后按当前状态预约下一次。非循环抵达末尾、禁用、隐藏、零尺寸及卸载停止预约。位移只用本挂载的一条 Animatable，默认 300ms EaseOut 过渡，主题 Reduced Motion 或 transition(None) 立即定位；静止和暂停不持续请求帧。

CarouselProps／CarouselBuilder 的 nativeSwipe 默认 true，使用公共 SwipeGesture 接收系统已识别的有限方向动作。主轴按实际 LTR／RTL 映射到同一 previous／next 请求，复用现有绑定、循环和边界规则；识别时取消旧拖动与动画意图，不创建第二份选择或自动播放状态。关闭 nativeSwipe 保留直接 Drag、按钮和键盘操作，滚轮不转换为 swipe。

## 40. Drawer

`drawer(open: Binding<Boolean>, content: View) { ... }` 创建 DrawerProps／Drawer。标题、说明、header／footer、trigger／close、字体、主题、滚动正文及关闭 veto 复用 ModalOptions 和 DismissibleModalBuilder；默认 side=Bottom、showCloseButton=false、viewportPadding=0。side 使用 SheetSide 的 Top／Bottom／Start／End，横向随 RTL 解析。mode 默认 Modal，也可显式选择 NonModal／FocusContained；只有 Modal 默认绘制遮罩，三种模式的指针、Tab、Escape、初始／恢复焦点、退出重开及 onClosed 均由同一 Portal 处理。swipe 关闭沿 OverlayHandle 的 Explicit 请求，不直接绕过业务 veto 或拒绝绑定。

根另有 width／height、viewportGap=96、viewportStyle、snapPoints、snap: Binding<Long>?、initialSnap=0、swipeToClose=true、dragThreshold=4、projectionSeconds=0.15、swipeHandle、controller: DrawerHandle?、parent: DrawerHandle?、onSnapChange(index) 和 onDragCancel(reason)。尺寸、间距、阈值及投影时长有限非负。snapPoints 是垂直方向的 `Array<DrawerSnapPoint>`，Fraction 为面板最大高度的有限比例 `(0,1]`，Length 为有限正逻辑长度；水平方向不接受 snapPoints。保留声明索引，按实际高度夹取显示，重复位置不产生多余键盘步骤。不受控时在本 Drawer 挂载中保留索引；受控索引越界只夹取显示。snap 的可观察来源在 render 中登记依赖，外部状态变化更新索引与实际位置，无需另行替换 Props，即使同时打开／关闭子抽屉也保持一致。外部替换不回放用户通知，只有 setter 实际采纳的变化才通知。

无显式高度及 snapPoints 时，垂直面板按正文自然高度测量，上限为视口高度减 viewportGap；有 snapPoints 时使用该上限或明确 height，按可见高度位移吸附。横向默认宽为可用宽度的 75%、最大 384 密度单位，高度填满。固定高度或横向面板的滚动正文填满头尾之间的剩余空间，页脚位于面板底部；自然高度的垂直面板仍随短正文收缩。窗口缩放、方向／尺寸／吸附配置变化使旧手势失效，按当前模型重新定位，不重建同类型正文。默认 popup 使用 popover 配色、内侧主题 large 圆角和 1 像素边线；正文仍保留内部 16 留白保护焦点环，滚动位置复用 ScrollState。viewportStyle 只装饰外层视口，popup 外观使用公共 style。

swipeHandle 通过 `swipeHandle { visible=true }` 配置，默认隐藏；可设 only、focus、style 和普通 View content。only=true 要求把手可见。默认握柄为主轴厚 4、交叉轴长 96 的 muted 圆角条，位于面板内侧的 12 单位区域，命中带至少 20；四个方向均有实际布局和命中。把手是独立焦点目标，主轴方向键按物理方向展开／收缩到下一个不同锚点，Home／End 到最小／最大吸附位置；正文编辑器保留自己的按键。Escape 在活动拖动中取消本次手势，其余由 Portal 关闭。

鼠标、Touch／Pen 使用同一 Drag，达到主轴阈值后才认领原输入路径，未达阈值保留正文点击；第二触点取消活动拖动。起始区域用该次输入位置和 Accepted 几何精确命中，不依赖鼠标悬停。把手和非滚动头尾可直接拖动；从正文起步时，Bottom 要求滚动已到顶部，Top 要求已到底部，横向不接管纵向滚动。正文的 ScrollPan 使用同一 dragThreshold，并设置 claimAtBoundary=false；阈值为零时，正文触点按下只登记候选，仍等待首个非零移动决定滚动方向。可滚方向先由正文接管，起步已经处于相应边界且向外移动时让 Drawer 接管。已开始的正文滚动到达边界后仍保持本次滚动归属，不中途改成抽屉拖动。正文仍有可消费的主轴滚动时不抢手势；滚轮／外部 ScrollState 意图到来时取消已有拖动。释放使用实际可见长度、速度和 snapTarget 投影；swipeToClose 允许零位置作为关闭目标，否则只在现有锚点间吸附。超过最大展开长度时采用有限阻力。取消、失焦、几何失效、禁用、外部模型替换、阻止默认释放及卸载不提交 snap，回到当前有效模型；关闭被拒绝同样回弹。

DrawerHandle 只绑定一个活动 popup，提供可观察 snapshot（snapIndex、extent、visibleExtent、dragging、nestedDepth）和 `snapTo(index, animated=true)`。popup 完成退出或卸载后解除绑定，应用可以继续保留句柄。parent 显式关联同窗口内已挂载的父 DrawerHandle，用于嵌套外观与手势协调；不能自指、成环或跨窗口。焦点层级仍来自正常 Portal 嵌套，parent 不建立另一套模态或恢复会话。父面板按实际前层尺寸缩放，每层缩小 5%、向内露出 16 并略微压暗；子层拖动时逐渐还原父层。子层打开期间不启动父层拖动，子层关闭／重开和整体卸载正常解除关联。

默认进入 450ms、退出 400ms，位移从对应窗口外侧进入，采用 Nova 的缓出曲线；吸附／回弹与嵌套缩放使用本挂载 Animatable，Presence 继续承担退出生命周期。主题 Reduced Motion 或 transition(None) 同时关闭这些过渡。动画、手势和可见性结束后不保留持续帧请求；本地受控触点和桌面指针分别验证；真实触屏／笔与各平台原生输入按设备矩阵验收。

DrawerProps／DrawerBuilder 的 nativeSwipe 默认 true。系统离散 swipe 使用公共行为及同一 Accepted 正文／把手准入规则：朝内请求下一较大停靠点，朝外请求下一较小停靠点；已经在最小停靠点且 swipeToClose=true 时沿原 Overlay 关闭请求执行，保留拒绝绑定与 veto。方向由实际 side 与 RTL 解析，横向单停靠抽屉的朝外动作同样关闭。直接拖动继续使用原位置／速度投影，不同时建立另一份触点识别；关闭 nativeSwipe 不改变它及键盘操作。

## 41. Sidebar

`sidebar(open: Binding<Boolean>, content: View) { ... }` 返回 Sidebar；另有 `(SidebarPresentation) -> View` 内容重载。SidebarContent 为 Custom(View)／Resolved(factory)，header／footer 也接受这两种明确内容。SidebarPresentation 只描述本次 mobile、collapsed（桌面 Icon 折叠）及 expanded，不保存业务值。SidebarProps 保存 open、content、header=None、footer=None、inset=None、variant=Sidebar、collapsible=Offcanvas、side=Start、layout=Auto、width=256、iconWidth=48、mobileWidth=288、breakpoint=768、rail=false、enabled=true、scrollState=None、focus=OverlayFocusOptions()、shortcut=Primary+B、transition=Inherit、onOpenChange={}、onCloseRequest={true}、onClosed={}、fonts=None、theme=None、style／insetStyle 空覆盖。SidebarVariant 为 Sidebar／Floating／Inset；SidebarCollapse 为 Offcanvas／Icon／None；SidebarSide 为 Start／End；SidebarLayout 为 Auto／Desktop／Mobile。长度有限且非负，并按正文密度缩放；None 始终使用展开的内联导航，忽略窄布局及折叠动作，不改写 open。

Auto 按父级本次可用宽度与 breakpoint 判断窄布局，无界宽度采用桌面。实际布局成功后发布改变，后续帧切换宿主；不在测量或绘制中写 Binding。可选 inset 是相邻的主内容，拥有剩余宽度且在桌面／窄布局转换时保持同一父级和槽。未给 inset 时返回导航自身占用宽度。桌面 Sidebar 占 width；Icon 折叠为 iconWidth；Offcanvas 折叠为零并从逻辑侧退出。Floating／Inset 外侧留白 8，Floating 用 8 圆角、sidebar border 和小阴影；Inset 主内容背景为 background，8 外边距、12 圆角及小阴影，展开时贴导航一侧不留重复外边距。默认宽度过渡为 200ms linear，Reduced 立即就位。

桌面折叠保留内容实例；Offcanvas 关闭立即停止内容输入／IME／Tab 和子树帧请求，退出画面仍可绘制，完全隐藏不测量或放置正文。Icon 模式保留真实菜单按钮及图标，隐藏标签、分组标题／动作、badge、菜单动作和子菜单；这些内容保留普通逻辑更新。恢复输入等待 Accepted 非零几何。切换窄宿主时导航依正常挂载规则卸载／重建，编辑模型、选择和业务开关由调用方提升；不进行任意子树迁移。窄布局使用同一 open 的模态 Drawer、mobileWidth、逻辑侧及原焦点／关闭合同，正文滚动与拖动由 Drawer 仲裁，头尾固定。

SidebarBuilder 提供 header／footer／inset 成员和 content 重载；sidebarTrigger(open) 是 Ghost／IconSm 普通按钮，使用 Lucide panel-left 并随 RTL 翻转，可替换内容／焦点／样式。rail 是 16 宽、非 Tab stop 的侧边点击区域，悬浮显示 2 宽 sidebar border 和横向 resize cursor；点击切换开关并保留已有键盘焦点，不承担拖动改变宽度。快捷键通过已有 ShortcutScope，在本 Sidebar 及 inset 的逻辑输入域工作；窄布局内容也注册同一动作。尊重 IME、内层消费、禁用、重复键和上层焦点域，不安装全局事件总线。按钮、rail、快捷键只通知 Binding 实际采纳的变化；窄层的快捷键及 Drawer 关闭请求先经 onCloseRequest。独立 sidebarTrigger 与外部直接写 open 一样，按调用方 Binding 的 setter 决定是否采纳，遵循 Portal 的普通规则。调用方可用 shortcut=None 禁用默认组合。

`sidebarGroup(content) { label(...); action(...); collapsed=false }` 用 8 padding，标题高 32、12／500、sidebar 前景 70%，动作是单独真实 View；分组内容保留原样组合。`sidebarMenu { item(key, label, onClick) { ... } }` 提供 SidebarMenuProps／SidebarMenuItemProps；同级显式 key 唯一，稳定重排保留按钮／正文实例。menu 配置 collapsed=false、enabled=true、fonts／theme、style；item 支持 icon=None、content=None、active=false、enabled=true、variant=Default／Outline、size=Default／Sm／Lg、badge=None、action=None、actionOnHover=false、submenu=None、submenuOpen=None、focus、style。submenuOpen 存在时用现有 Collapsible KeepMounted，展开值由应用负责；没有绑定时显示提供的子菜单。普通导航保留 Tab，不加菜单角色或 roving 焦点，动作由当前 onClick 完成。按钮高 32／28／48，字号 14／12／14，水平 8 padding、8 图文间距、16 图标、主题 small 圆角；Icon 折叠按钮 32 方形。icon／badge 接受普通 View 或 ActionContentStyle 内容回调，回调获得当前文字前景色、密度尺寸和交互状态；badge 在按钮内容内布局，action 保持独立。标签单行省略并继承布局方向，action／badge 的实测宽度为正文让位且动作不会触发主按钮。active 使用 sidebar accent 与 500 字重；禁用项保留主题已解析的禁用文字色，Outline 增加背景和边框。悬浮显示的 action 在行悬浮或行内焦点时可见；折叠时退出输入。折叠菜单的 Tooltip 使用原标签，普通按钮保持唯一 Press 和焦点。

`sidebarMenuBadge(text)` 提供高／最小宽 20 的 12／500 标签，可通过 color 覆盖文字颜色；`sidebarMenuAction(content, onClick)` 提供 20 方形 Ghost 动作；`sidebarSubmenu(content)` 提供逻辑起边 1 border、两侧 14 外距及内部水平 10／垂直 2 留白，collapsed 可隐藏；`sidebarMenuSkeleton { showIcon=false; collapsed=false; textFraction=0.7 }` 组合已有 Skeleton，行高 32、图标 16、文字高 16，比例明确在 [0,1]，不在 render 随机。`sidebarInput(state)` 沿用 Input，32 高、background 背景及无阴影。各部件有对应 Props／builder、fonts／theme 和必要局部样式，不建立 Provider 或选择镜像。

ModalOptions／ModalBuilder 同时增加 contentPadding=16，统一控制 header、body、footer 的逻辑内边距，有限非负并随密度缩放；默认行为不变。Sidebar 的窄层使用 contentPadding=0，自己的组与头尾留白保护完整焦点环，避免重复添加 Dialog 内边距。

验收覆盖三种变体／折叠、逻辑侧／RTL、窄宽 Drawer 及窗口缩放、受控拒绝／换绑／实际值通知、真实快捷键／Tab／文本编辑、滚动与关闭拦截、稳定 key、动作及子菜单、静态／动画停帧、宿主切换和卸载；不把桌面指针测试记为触屏验收。

## 42. Toast

`ToastState()` 是 owner 线程显式通知模型；`show(ToastProps)`／`show(title) { ... }` 返回不透明 ToastId，`update(id, props)`／`update(id, title) { ... }` 替换同一条记录，`dismiss(id)` 请求退出。count 包括排队与退出中的记录，contains 仅对仍可更新的记录为 true。记录处于退出或已经完成时 update／dismiss 返回 false；没有宿主或尚未显示的通知可同步完成关闭。每个状态仅绑定一个活动 Toaster，跨状态的 id 不相互匹配；getter 与 mutation 都遵守 State 的 owner 线程和求值期间禁止修改合同。

ToastProps 使用普通 PanelContent title、可选 description／icon／action，提供 Default／Success／Info／Warning／Error／Loading、可选 position、duration=5 秒、dismiss=ToastDismiss()、style 和 onClosed(id, reason)。String／StyledText／View 标题与说明有 builder 入口；ToastAction 为 ButtonContent、onClick、dismiss=true、enabled、focus 与样式。普通 duration=None 表示持续，非空必须大于零；Loading 不计时。update 从新 Props 重置持续时间，Loading→Success／Error 获得完整新时长。关闭原因 Explicit／Timeout／Action／Swipe／Escape 只确定一次；先标记关闭，再运行独立动作回调，避免重入双执行，onClosed 在记录移除后只调用一次。

`toaster(state) { ... }` 创建零布局占位宿主。默认 position=BottomEnd、visibleCount=3（每位置）、order=OldestFirst、expanded=false、width=384、offset=16、gap=12、enabled=true、transition、fonts／theme／style。位置为 TopStart／TopCenter／TopEnd／BottomStart／BottomCenter／BottomEnd，Start／End 按 RTL 解析；记录可覆盖宿主位置。队列按声明的 OldestFirst／NewestFirst 补充空位，已经显示的记录保留，退出项仍占展示槽直到完成；降低上限使多余未退出项回队列并暂停剩余时间。新进入的可见项位于叠层前方；hover／焦点进入该位置任一通知时展开自然高度与 gap，离开后收叠，expanded=true 始终展开。默认收叠每层向视口内偏移 12、缩小 10%，后层背景使用前层高度并隐藏正文；隐藏正文退出输入／Tab 与子树动画，模型和实例保留。

每条实际显示的通知复用一个 NonModal Portal，autoFocus=false，忽略全局 Escape 和 outsidePress；只在该条正文的未消费 Escape 上关闭，不干扰应用输入。动作、关闭按钮保留普通 Tab，非交互通知不额外加入 Tab。拖动达到阈值后复用 Drag 取消子项 Press，并将焦点放到非 Tab 卡片目标以便 Escape 取消。边侧通知沿对应物理水平边、居中通知沿上下边拖动；反向位移有有限阻力，释放的位移加 0.15 秒速度投影达到 max(40, 主轴长度×0.4) 时退出，否则回弹。外层取消、禁用、窗口失焦、几何变化及卸载结束手势；焦点恢复沿同一 Portal 会话和 revision，不盖过应用较新的显式聚焦。

进入／退出复用 Presence，布局与回弹使用本挂载动画时钟；默认 500ms cubicBezier(0.22,1,0.36,1)，Reduced Motion 或 transition(None) 立即完成。每宿主仅预约一个最早 deadline，使用 MonotonicTimeSource；Accepted 且进入完成后开始计时。该位置 hover／焦点／拖动、窗口失活／隐藏／遮蔽、禁用或无有效几何时保存剩余时长并取消不需要的排期，恢复继续剩余时长；排队不耗时。deadline 与 Window 活动观察分别通过 ComponentScope.createDeadline／observeWindowActivity 进入根错误边界，不轮询。卸载先解除绑定并暂停全部记录，再完成已退出记录和取消挂载资源；一个关闭回调失败不能阻止其余记录收尾。异步任务由应用 Job 负责，同 id 的迟到结果不会复活关闭记录。

控制器、输入与绘图资源在构造作用域取得，不经 onMount 向 State 发布资源。更换 state 时若旧记录的关闭回调失败，根错误收尾仍解除旧、新状态的宿主绑定，不留下已退休宿主。卡片位置、尺寸与子项放置保存为完整布局结果，Accepted 后才更新可交互几何和实测高度；高度改变使同位置的实际卡片布局失效，悬浮展开由普通观察状态触发更新。稳定布局下的进入／退出、平移和回弹只更新场景。默认字体从根借用，Toaster 的显式 fonts 覆盖保持有效。

卡片采用 popover 背景／前景、1 像素 border、16 圆角、floating shadow、16 内边距及 12 横向间隔；标题 14／medium、说明 14／muted、垂直间距 4。语义图标 16，Error 使用 destructive，Loading 复用 Spinner。动作默认 Outline／Sm，按自然宽度与正文并排；正文剩余宽度不足 96 密度单位时移到下一行，并按扣除图标占位后的可用宽度约束。关闭默认 Ghost／IconSm。保留普通内容的自然换行、窄宽和零尺寸处理；内部控件焦点环允许在 padding 内外扩，绘制和命中使用同一动画变换。


## 43. Calendar

`CalendarSelection.Single(Binding<LocalDate?>)`、`Multiple(Binding<Array<LocalDate>>)` 和 `Range(Binding<DateRange?>)` 是完整且互斥的选择入口；对应 `calendar`、`calendarMultiple`、`calendarRange`，均显式传入 initialPage: LocalDate。DateRange 构造要求 start≤end，长度以 start.daysUntil(end) 的夜数表示，同日为 0。CalendarValue 是通知／解析使用的同形日期快照，不携带 Binding。Multiple 拒绝重复日期，选择值不包含时区或 Instant。

CalendarRules 默认 required=false、minimumDates=0、maximumDates=None、minimumNights=0、maximumNights=None、minDate／maxDate／disabled=None、allowDisabledInside=false。限制非负且上下界有序。Single 再次选择可清空非 required 值；Multiple 只增删目标日期，最小数量限制删除，最大数量限制增加。Range 首次激活只记录内部起点，第二次激活排序两端、检查端点和夜数，并在不允许内部禁用日时检查实际区间，成功后一次写入完整值；失败保留起点，Escape／取消清除起点和预览。控件不把禁用日跳过后组成另一段范围。setter 拒绝时保留实际值，不通知虚假的 onValueChange；异常沿所属 UI 根交付。外部改变值只更新高亮，syncSelection=false 默认不移动月份；显式启用后移到新的首个选中日期。

CalendarOptions 默认 monthCount=1、pagedNavigation=false、showOutsideDays=true、fixedWeeks=false、weekNumbers=None、caption=Label、cellSize=28、monthGap=16、syncSelection=false、today=None。CalendarLocale 显式提供 12 个月名及简称 shortMonths、从星期一开始的 7 个星期名、weekStartsOn=Sunday、firstWeekContainsDate=1、数字／日期格式化，以及翻月按钮名称 previousMonth="Previous month"、nextMonth="Next month"；默认英文及 ISO 日期文字，不访问系统时区或时钟。更新这些名称只更新同一按钮的语义，不重置当前页面、选择或焦点；按钮身份和翻页方向不使用显示文字。DatePicker 通过既有 CalendarOptions.locale 使用相同配置。月份下拉使用简称，普通标题使用完整月名，不从任意语言文字截取简称。Iso 周号使用星期一和每年包含 1 月 4 日的周；Locale 周号采用 locale 的两项规则。年份下拉可指定 years 数组，缺省显示当前页年前 100 年到后 20 年，并限制到日期库可表示范围。Label／Dropdowns 两种标题均保留前后页动作，Dropdowns 使用现有自绘 Select。

多月标题下拉改变整个显示序列，使所选页保留在该标题的原索引；前页沿来源的 previous 链取得，来源无法提供足够前页时保留原显示序列。下拉 Binding 即时回读实际显示页，成功选择关闭当前 Select，外层日历弹层仍保持打开。

CalendarPageSource.page(CalendarPageRequest) 返回不可变 CalendarPage：规范页 anchor、caption、完整七列 weeks、previous／next／previousYear／nextYear 和月／年选项。每个 CalendarDayData 有实际 LocalDate、显示 label、outside 和 enabled；空格显式为 None，同页日期唯一且按日期递增。页选项携带实际目标 anchor 和标签，来源负责非公历翻页和文字，UI 不猜测历法。默认 GregorianCalendarPages 复用 LocalDate／YearMonth 算术；自定义月页消费与公历相同选择、禁用和焦点代码。本轮不提供 Persian／Hijri 换算引擎。

同一份页快照驱动 Grid、选择与键盘。日期按钮通过 KeyNavigation 提供单一 roving Tab 停靠；左右键按 LTR／RTL 前后一天，上下七天，Home／End 到当前周首尾，PageUp／Down 到来源的前后页，Shift+Page 到来源的前后年。目标禁用时只在本次可显示页内寻找同方向可用日期，整页不可用则退到可用翻页入口；不跨年无限搜索。CalendarHandle 可显式 showDate、focusDate、focusFirst、cancelRange；focusFirst 请求当前可用日期，没有可用日期时退到翻页入口，卸载后请求返回 false。跨页聚焦只在对应 Accepted 场景后尝试一次，不用预估矩形。

月份使用有限七列 Grid，窄宽时多月自动纵向排列，所有月份和日期保留稳定 key。cellSize 是日期按钮的最小表面尺寸，轨道额外保留主题实际 focusOutset；字体、密度、样式和可用宽度变化参与测量，完整焦点环不可被月页边缘裁切。日期按钮在格中居中，短日期内容按自然宽度居中，过宽的自定义内容接受格内约束。范围底色与按钮共用垂直边界，在起点及终点的按钮中心与相邻格相连，随逻辑方向解析。CalendarProps／builder 提供 enabled、fonts／theme／style、dayStyle、handle、onValueChange、onPageChange 和 header／monthGrid／day／weekNumber／footer 内容入口；自定义 day 位于原日期按钮内部，保留原激活和导航。

## 44. DatePicker

`datePicker(Binding<LocalDate?>, initialPage)` 和 `dateRangePicker(Binding<DateRange?>, initialPage)` 组合同一 Calendar、Popover 和按钮／Input。DatePickerProps 接收 Single／Range，Multiple 非法。默认非模态、关闭时恢复触发器焦点、确认完整日期后 closeOnSelect=true；受控 open、关闭拦截、过渡、禁用、readonly、FieldTarget 和字体／主题沿现有控件合同。CalendarOptions／Rules、presets、可选 footer 及独立时间 Input 是正常组合入口，时间保存为 LocalTime，不推测 timezone。触发区分别按 inputStyle／buttonStyle 的实际 focusOutset 保留外侧留白和内部间距，不用日历单元格样式代替触发器尺寸。

未提供 draft 时使用格式化选中值的按钮；提供 DatePickerDraft 时使用其唯一 TextEditorState。draft.error 是可观察解析错误，reset(text) 是应用显式接受外部值／丢弃草稿的入口，控件不再维护每字符同步的 String。默认 Enter 提交，commitOnBlur=false；可选 blur 提交在焦点离开整个日期控件后，通过一个可取消的原生 deadline 延后到输入事件结束后执行；内部切到日历按钮不提交，打开日历和刚接受日历选择时取消旧 blur。composition 中不解析或重置编辑模型，Escape 先由 IME 消费，再取消草稿／暂定范围和关闭弹层。

非编辑期间外部值变化同步格式化草稿；聚焦或 composition 期间保留用户草稿，直到明确提交／reset／日历选择。解析器只在提交动作执行，接收 text、referenceDate 和 CalendarLocale，返回 DatePickerParse.Date／Range／Empty／Invalid(message)；默认严格 ISO 日期，范围用 `start .. end`。模式不符、required／日期限制不满足均保留草稿并显示错误，不改变选中值。默认 referenceDate=initialPage；自然语言示例必须传入真实 parser，不在 render 中猜测日期。成功写入后按 setter 实际采纳值格式化；拒绝时不关闭、不通知成功。Calendar 选择先接受业务值，再替换草稿并关闭，迟到 blur 不能重新提交旧文字。

DatePickerHandle 提供 commit／reset／openCalendar／closeCalendar，绑定只属于一个活动控件，卸载后返回 false。presets 提供明确 CalendarValue 和标签，复用同一次约束检查和提交。日期、范围、生日年份选择、预设、严格输入、显式自然语言解析和 LocalTime 组合均须有实际示例；验收覆盖键盘／中文编辑模型、失败草稿、外部更新、受控拒绝、暂定范围取消、弹层焦点及静止停帧。

## 45. Table 与 DataTable

`table { header { row { head(...) } }; body { row(key) { cell(...) } }; footer { row { cell(...) } }; caption(...) }` 是有限呈现入口，部件接受 String／StyledText／View，cell 可指定 span 与逻辑对齐。行内实际列跨度必须与 columns 一致；省略 columns 时按首行推导等比例列。header／body／footer 保持声明顺序和稳定行 key，自动 Position 与显式 key 沿用普通 View 身份规则，caption 位于表格之后。Table 不隐式筛选、排序或虚拟化。默认文字 14、head 高 40／medium、cell 四侧 8 留白、行底部 1 border、hover 为 muted 的 50%、selected 为 muted、footer 使用 medium 与 muted 的 50%，caption 上距 16、muted 前景；长度随密度缩放，普通输入与按钮的实际 focusOutset 可增大 cell 留白。表头、footer 及 Center／End 内容先按自然宽度测量，在共享列内逻辑对齐，过长时受列内可用宽度约束；正文 Start 内容允许填充列宽，保留输入框的正常尺寸。

Table 的表头语义引用同样遵循 [UI 规范第 5 节](SCOOP-UI-SPEC.md#5-创建身份与复用)的身份规则。自动行位置使用完整行序列的索引，自动单元格位置使用该行完整单元格序列的索引；两者分别与显式 Text／Number key 区分，不能把位置转换成用户可指定的数字 key。列坐标与 span 只决定语义位置和表头覆盖关系，不参与单元格身份；前方单元格的 span 改变时，位置未变的单元格保留原表头引用。显式行／单元格 key 的正常重排保留对应引用，合法的 keyed／unkeyed 组合不能使不同单元格绑定同一个内部表头引用。

TableColumnSize 使用 GridTrack.Fixed／Auto／Fraction、minimum=48、maximum=None 和显式文字 samples。Fixed／Auto 在最小最大值间夹取；Fraction 从 minimum 起分配可用剩余宽度，达到 maximum 后将剩余空间分给其他比例列。总最小宽度超出视口时横向滚动，不压成负宽。Auto 只测表头文字与显式 samples，使用真实字体，不扫描数据源或挂载行。Custom 表头没有可自动提取的文字时由 samples 或 minimum 决定宽度。表头、footer 和正文行共用同一不可变列宽结果；测量缓存只依赖列配置、字体、密度和宽度，不保存待发布几何。一次横向 ScrollViewport 移动整个表格；DataTable 的 header 固定在垂直 VirtualList 之外。零尺寸跳过子项，Discarded 不发布交互几何。

`TableTracks(columns, natural, density = 1.0)` 公开复用上述列宽分配器；natural 与 columns 等长，保存已经测量的逻辑自然宽度，各项有限非负，density 有限且为正。`resolve(width): TableWidths` 接受有限非负视口宽度，返回不可变 values 和 total，均为施加密度后的逻辑布局尺寸；它不测量字体、不读数据源、不创建 View。相同宽度或已解析的溢出总宽度复用原结果，结果不携带待发布几何。总宽度溢出按参数错误报告。

`TableSource<Row>` 是不可变行快照，提供 count、keyAt、indexOfKey 和 rowAt；显式 key 不可为 Position，重复显示值合法。`TableRows<Row>` 从有 key 的 TableRecord 数组构造并检查唯一性。任意来源按普通 ItemSource 合同保证映射，控件不为了验证或 Auto 列宽遍历巨大来源。`TableColumn<Row>` 使用稳定 String id、header、类型化 cell `(Row) -> View`、size、alignment、可选 compare／filter、remoteSort、hideable、resizable；compare 为 `(Row, Row) -> Int`，filter 为 `(Row, String) -> Boolean`，无 Any 或字段反射。

`DataTableState<Row>(data, columns, query, selectable)` 是应用持有的模型，`dataTable(state) { ... }` 消费其快照。TableData.Local 提供完整来源；Provided 提供已排序筛选的当前页及 totalRows，pageCount 按 pageSize 推导。TableQuery 保存有序 TableSort、TableFilter、pageIndex=0 和 pageSize=10；重复列查询、未知列、负页号和非正页大小非法。Local 过滤后使用标准库稳定多列排序，同值保持来源顺序，再取页；没有筛选排序时直接切片来源。分页复用相同的筛选排序结果，选择／显隐／宽度变化不重跑查询。Provided 只呈现来源，不执行列比较或过滤回调。

setQuery／toggleSort／setFilter／setPage／setPageSize 是显式模型动作；排序或筛选改变默认回第一页。toggleSort 按未排序→升序→降序→未排序循环；additive 保留其他排序列，改变已有列方向时保留其优先级，新列追加到末尾。replaceData 在一次动作中更新结果、夹取失效页并移除 Local 中确实删除的已选 key；Provided 不因本页缺失而删除选择。模型动作成功更新后才交付可选 onQueryChange，异步请求、取消、迟到结果、loading／error 由调用方负责，render 不回写查询。列定义是该模型的固定配置；应用需要另一组列时显式建立新模型。

selectedKeys、hiddenColumns、widths 分开保存，只通过相应显式动作更新。isSelected／setSelected 以稳定 key 工作；selectPage 与 pageSelection 只看当前呈现页中 selectable 的行，混合为 Indeterminate，空集合为 Unchecked 且禁用全选；跨页选择保留。隐藏列与调整宽度不改变排序／筛选，至少保留一个数据列。resizeColumn 以逻辑长度夹取列限制，resetColumnWidth 恢复声明宽度；表头分隔区复用 Drag，逻辑前后键改变 10，Home 恢复声明值，Escape／外层取消恢复本次开始值，期间外部改宽则保留外部结果。

`tableColumnResize(content, width) { ... }` 公开复用同一列宽手柄，供自绘表头使用。width 为 `Binding<Double?>`，None 恢复列的声明宽度；父布局负责按该值分配整列表头与正文的共享宽度。包装本身保持 content 的测量结果和子树身份，只在逻辑 End 的 8 个密度单位区域处理输入。builder 提供 size、enabled、theme、focus、semantics 和 key；size 默认 TableColumnSize，实际宽度仅来自 Accepted 布局，未就绪时不能调宽。密度、方向、取消、键盘、竖向 Separator 及数值范围沿用上述合同。绑定可拒绝更新，手柄立即读回应用值；被拒绝的拖动停止，不覆盖应用结果。

原生绝对数值必须位于已发布的 range 内，越界由 Window 返回 InvalidArgument 并保留应用值；拖动和方向键在 TableColumnSize 限制内夹取。不能把原生 setter 的返回当作业务值已经被采纳，调用方仍读取模型和下一次 Accepted 状态。

需要与其他编辑事务组合时，可提供 `onResizeStart: () -> Boolean`，仅在实际拖动开始时检查并允许该次操作；false 不改宽度，也不产生结束回调。可选 `onResizeEnd: ((TableColumnResizeEnd) -> Unit)?` 在该次拖动结束时调用一次，结果为 Completed 或 Cancelled(initialWidth)。None 使用内置取消恢复；提供回调时由调用方负责取消恢复，便于同时检查模型快照和应用状态，不能同时执行第二次默认恢复。键盘／原生数值操作仍只经过同一个宽度绑定，不伪造拖动会话。禁用、方向／密度改变、焦点离开和卸载结束现有拖动；取消回调使用开始时的处理器，不能把旧操作交给替换后的模型。关闭整个 UI 根同样完成取消和语义退休；若原生窗口仍开放，恢复默认光标，原生窗口已开始销毁时不再提交光标操作。卸载清理使用挂载时取得的窗口引用，不读取已经失效的组件 scope。

DataTable 提供选择列、排序按钮、列显隐菜单、页码／页大小控制和 toolbar／footer／empty 插槽；列菜单只列出 hideable 的列，无可切换列时禁用入口。筛选输入由应用的 TextEditorState 与 setFilter 组合，行操作直接使用 cell 中的实际按钮或菜单。默认 bodyHeight=320，itemExtent 为 Variable(48)，可配置准确 Fixed 或其他估计；行使用稳定来源 key 和 VirtualList 的活动项保留、焦点显露与 KeepVisible，不让页索引冒充身份。主题／fonts／enabled／滚动状态与句柄可显式传入，静止后停帧。验收覆盖稳定多列排序、重复标签、空页及末页删除、本页三态与禁用行、Provided 替换、列隐藏／共享宽度／RTL／横向滚动、实际拖动和虚拟行中的编辑／弹层。


TableColumn 另提供可选 `semanticText: ((Row) -> String)? = None`，从同一不可变行数据返回可读文字；它与用于显示的 cell 工厂分开，不能为无障碍查询构造 View。DataTable 的 ItemSemantics 按稳定 key 发布当前页的行位置与实际 selected；行名称按可见列顺序连接明确提供的“header: semanticText”，没有任何描述时为未知而非假造文字。隐藏列不进入该摘要，提供的空文字仍是已知值。元数据读取只取得所查询行及其已声明描述，不扫描整表。实际行的选择 Checkbox 与表头全选 Checkbox 有明确操作名称，仍分别调用原 setSelected／selectPage，行内其他操作由原 cell 的真实控件提供。普通 Table 的任意 View 与尚无 semanticText 的列继续保留其实际挂载语义，不猜测内容。

## 46. Chart

`chart(model) { ... }` 消费应用持有的 ChartModel。ChartData 保存有稳定 ChartDatumKey 的 datum 数组和有稳定 ChartSeriesKey 的系列数组；datum 有 label、可选数值 x 和供 Pie／Radial 扇区使用的可选颜色，系列有 label、逐 datum 的 `Double?`、可选颜色／图标和 Cartesian mark 覆盖。两种 key 是不同值类型，唯一性分别检查；系列长度必须匹配 datum，所有实际坐标有限，None 表示缺值。显示文字可以重复。ChartModel.replaceData 是普通应用动作；显隐状态独立于数据，持续存在的 key 保留显隐和配色槽，新的系列按声明次序取得五色 palette 槽，隐藏或重排不改变其他系列颜色。

ChartKind 覆盖 Area、Bar、Line、Pie、Radar、Radial；Pie 的 innerRadius 比例形成 Donut。Cartesian mark 可将同轴的 Bar／Line／Area 合成一张图，不建立多坐标系统。ChartCurve 提供 Linear／Step／Monotone，ChartStack 提供 None／Stacked／Normalized；堆叠只作用于 Bar／Area，正负值分别从零累加，归一化分别按正值和负值绝对总量归一，缺值不贡献总量且仍保留缺口。Line 缺值默认断开，connectMissing 是明确选择。单调插值采用 Steffen 的相邻斜率约束；不能形成单调 x 段的边使用直线，避免重复坐标产生无效控制点。

ChartAxis 提供 Category／Linear、Auto／Fixed domain、includeZero、nice、tickCount、可选 tick formatter 和显示开关。Category 按 datum 顺序分配，Linear 使用显式 x；普通数值轴按实际可见数据及堆叠端点取域，Bar／Area 的自动域包含零。手动域必须有限且递增，超域数据在 plot 内裁剪，不把域外值夹成伪造的边界样本。空域为 0～1，常量非零域向两侧扩张，常量零域为 0～1。nice tick 使用 D3 的 1／2／5 十进制步长规则，极端浮点步长无法表示时保留有限域端点。轴和标签使用真实字体测量；分类 tick 空间不足时按可见间隔选择，数据不自动丢点。Bar 支持横／纵、分组／堆叠、正负值、圆角和数值标签；Area 使用从系列颜色衰减的渐变填充。

Pie 按每个可见系列形成同心环，值非负，缺值和零值不占角度；总量为零时没有扇区和可命中项。startAngle／endAngle 为顺时针弧度，默认从顶部绘制一周；负跨度反向绘制，非零跨度的绝对值不超过一周。innerRadius 是 [0, 1) 内的外半径比例。扇区绘制与命中使用相同的内外半径和角度，活动扇区沿径向突出，命中也包含突出区域；可显示标签及普通 View 中心内容，中心内容只在内孔可容纳的正方形内布局。Radar 用 datum 分类作为等角极轴，可见系列共享数值域、网格和刻度；缺值断开相邻边。Radial 用同一数值域将各个 datum／可见系列的有效项分配到同心轨道，提供背景轨道和数值标签，负值从零点反向延展；零值保留轨道但没有可选择的数值条。极坐标图不使用 Cartesian mark／stack／orientation／xAxis，Radar 的分类标签来自 datum，Pie／Radial 的 datum 颜色覆盖系列颜色。

ChartTooltipPayload 使用同一 datum、系列名称／图标／颜色和原始数值，默认提示列出该 datum 的可见有效系列；formatter、隐藏标题／指示及 Dot／Line／Dashed 指示可配置，并允许返回普通 View 的自定义 tooltip。Touch／Pen 的成功短按以 Accepted 几何选取数据并保持提示；移动超过公共 Press 容差、第二触点或滚动接管后不产生选择。鼠标点击复用相同命中；Enter／Space 保持当前有效选择，无选择时选首个数据，方向键与语义集合动作继续可用。Legend 使用真实按钮切换系列，可配置图标及标签格式。Legend 和 Tooltip 不解析字段路径，不依赖 Any、WebView 或浏览器渲染器。

图表自身是一个焦点目标，active 可用外部 `Binding<ChartSelection?>` 控制；默认由控件持有。指针用最近点／条形／扇区的实际几何选择数据，移出后关闭鼠标提示。键盘逻辑前后键逐 datum 导航，上下键切换可见系列，Home／End 定位边界，Escape 清空提示；缺值和无图形项跳过，普通 Tab 继续离开图表。拒绝 setter 保留调用方状态，禁用和卸载撤销输入；业务选择、取数与异步取消归应用。

几何和命中共享完整不可变布局结果，仅在数据／尺寸／字体／轴或绘图参数／系列显隐变化时重建。pointer 移动只更新 active 和提示布局，静态数据图层复用有限 drawLayer 的 key／revision；Accepted 后才发布可输入几何，Discarded 和零尺寸不发布。默认数据更新直接呈现最终值，不制造持续动画；自定义内容沿已有 Surface 动画与可见性协议，静止、隐藏及卸载后没有图表自发帧需求。RTL 镜像 Cartesian 的横轴与逻辑导航，图例和提示使用逻辑布局；极坐标角度保持显式数值含义。

验收使用精确坐标／堆叠／角度／命中断言和六类真实数据图，覆盖空值、常量／负值／全零、受控 active、键盘与鼠标提示、图例显隐、稳定颜色、窗口缩放、明暗／RTL、零尺寸和停帧。D3 array／shape 的刻度、堆叠和单调曲线参考及衍生实现保留对应 ISC 许可证；其余绘制复用已有 graphics／graphics.text／math 公共接口。


## 47. MessageScroller

`messageScroller(source, state) { ... }` 组合原有 VirtualList、ScrollState 和 VirtualListHandle，不拥有会话协议、网络任务或第二份虚拟挂载树。TranscriptSource 是 ItemSource 的会话结构元数据扩展，提供按索引查找前一个回合锚点；锚点由应用明确声明。TranscriptList 用 TranscriptItem 的稳定显式 ViewKey、scrollAnchor 与按需 content 工厂建立普通 key／锚点索引；更新结构或条目输入时替换 source，流式正文也可由原 key 下的业务 State 更新。按 key 和回合查询不遍历全部历史或预建 View。

MessageScrollState 持有一个 ScrollState、一个 VirtualListHandle、当前阅读策略和最近 Accepted 结果，同一时刻只附着一个宿主。MessageScrollOptions 默认 autoScroll=false、initialPosition=End、edgeThreshold=8、scrollMargin=0、previousItemPeek=64、preserveOnPrepend=true；支持 Start／End／LastAnchor 初始位置。首个非空来源只执行一次初始定位；LastAnchor 在最后回合已完整可见或没有锚点时使用 End，否则定位该回合。初始定位尚未完成时呈现静态空白或占位内容，不先显示最老消息。空来源可保留一次显式定位，首个非空来源解析后结束，不无限重试不存在的 key。

Holding 使用既有 KeepVisible 保持当前 key／项内偏移。beginTurn(key) 接受应用的显式新回合请求，在下一次来源更新后解析一次，将回合放到 scrollMargin 加实际 previousItemPeek 的位置；它不从新增锚点自动推导发送行为。Anchoring 使用 endPadding=FillViewport，在当前实际布局中收敛为 `max(0, viewport - anchorInset - turnExtent)`，后续增高、缩短和窗口缩放沿同一阅读位置调整留白。Accepted 后记录实际留白，转入 Holding 时冻结该长度，避免继承自动填充策略。正文填满时，仅 autoScroll 开启才进入 Following 并定位实际末端；默认不制造滚动动画。Following 复用 VirtualList 的 FollowEnd，正常新增或流式更新保持末端。

User 滚动意图（包括边界无位移）、正文指针操作、键盘及选择开始立即进入 Holding，停止较旧定位；不消费正文输入。释放选择不会自动拉回。用户随后主动滚回 edgeThreshold 内且没有活动指针选择时，autoScroll 可重新跟随；显式 hold、搜索、restore 或正文操作之后的普通数据更新不恢复旧策略。外部 Programmatic 意图也进入 Holding；内部定位识别自己同步产生的意图，LayoutCorrection 不改变阅读策略。preserveOnPrepend=false 只对来源在前方插入时保留数值偏移，普通正文增高仍沿 KeepVisible。

同一次用户释放后的惯性仍可在后续 Accepted 帧实际进入末端阈值，不能在第一帧尚未到达末端时丢掉该意图。来源或正文／视口／留白范围变化结束这次自动恢复资格，不能把数据收缩造成的到达末端当作用户滚回。已经处于实际末端且没有回合留白时直接恢复 Following，不额外登记定位或取消回弹；仅接近末端或仍需清除回合留白时沿原 End 请求完成定位。

scrollToMessage(key, alignment)、scrollToStart、scrollToEnd、restore(VirtualReadingAnchor) 和 hold 是应用动作。未知非空来源中的显式目标返回 false，不改变位置或策略；beginTurn 允许同一动作先替换来源再请求新 key，随后一次解析失败即结束。scrollToEnd 清理回合留白，并在 autoScroll 开启时重新跟随；其他显式定位进入 Holding。较新动作、真实来源替换期间的 restore、reset、宿主替换和卸载结束旧请求。reset 可指定新的初始位置，清理旧阅读事实与意图；卸载后的迟到动作不重新挂载宿主或预约帧。

reading、visibleKeys、currentAnchor、atStart／atEnd 来自完整可见场景的 Accepted 结果；可见 key 排除 overscan 和末端留白，currentAnchor 由该位置对应的来源索引查询。隐藏的初始定位帧和 Discarded 不作为已读事实。持久化只保存 ViewKey／项内偏移等普通数据，不序列化 View、挂载实例或段落。调用方可独立观察 ScrollState 意图；作用域管理订阅、默认字体、焦点及帧完成资源。

MessageScrollerBuilder 提供 itemExtent（默认 Variable(160)）、spacing（默认 24）、overscan、width／height（默认高度 480）、scrollbar、enabled、focus、theme、controls 和 placeholder；所有长度随正文密度解析。正文按 source 按需构造，controls 位于独立的视口覆盖层，可使用 messageScrollButton 的 Start／End 动作或自定义 View。顶层函数和子项构建器均接受 `messageScrollButton(state, label, direction)`，其中 `label` 为按钮可见文字，默认方向为 End。省略 `label` 时继续按方向使用原有英文文案。自定义文案不改变跳转方向和可见条件。无可跳转内容时默认按钮不加入输入或 Tab；未呈现、禁用或零尺寸视口的整个正文作用域不接受焦点和输入，恢复可用尺寸后按原模型继续。文字选择、编辑器、链接及弹层继续使用原有组件。验收先用真实窗口覆盖短／长回合、流式增高、历史 prepend、阅读／选择中断、明确跳转／恢复、初始与空来源、变宽／变高、RTL、零尺寸、卸载和静止停帧，再扩展会话展示家族。

## 48. Bubble、Message 与 Marker

三者接收普通 View、String／StyledText 或显式的内容样式工厂，不解释消息角色或协议。BubbleVariant 为 Default／Secondary／Muted／Tinted／Outline／Ghost／Destructive；普通气泡按父级有限宽度的 80% 限宽，Ghost 默认 100%，无界约束使用自然宽度。MessageAlignment.Start／End 按布局方向定位，不镜像图像或文字内部坐标。局部 maxWidthFraction、style、字体、主题和焦点配置可覆盖默认值。气泡正文、反应区和附加动作保持各自稳定槽位，改变变体／方向／尺寸不重挂载正文。

Bubble 默认表面内边距 12／8、圆角 12；Ghost 无背景、圆角和正文内边距。Tinted 使用 primary 的 Oklab 色相与 40% 色度，明／暗亮度 0.93／0.30，悬停使用 50% 色度和 0.88／0.35 亮度。其余变体直接使用语义颜色对；自定义内容工厂取得最终文字／图标前景。可操作正文复用 Press 和原有表面 painter，未声明动作时没有额外 Tab 目标；动作增删保留正文实例，嵌套动作不会再触发外层动作。

BubbleReactions 指定 Top／Bottom 与 Start／End，默认 Bottom／End，以正文边缘为锚点外移其高度的 3/4。反应区本身使用 muted 胶囊和 card 分隔环；外伸及 focusOutset 纳入整个气泡的实际布局范围，窄宽时收缩到父级范围。反应动作与正文动作是独立兄弟目标；enabled=false 同时停用正文、反应区和附加动作的输入。bubbleGroup 与 messageGroup 以稳定 View key 组合连续内容，默认间距 8。

Message 组合 avatar、header、正文和 footer；头像对齐正文底边，footer 按实际高度排在正文下方，不能用固定负偏移模拟。起终侧翻转头像与正文的顺序；header／footer 默认 12 字号、500 字重、muted 前景和逻辑两侧 12 留白。正文可用接收 MessageAlignment 的工厂把对齐传给 Bubble 等子部件，普通不透明 View 不做递归属性注入；captionInset 可明确配合 Ghost 设为零。窄宽、可选区域增删与主题切换保留正文槽位和编辑模型。

MarkerVariant 为 Default／Border／Separator，文字默认 muted、图标 16、间距 8；Border 在底部留白后绘制边线，Separator 在居中文字两侧分配等长分隔线。loading 可组合 Spinner 和文字 shimmer，onClick 是显式动作，纯状态行不加入 Tab。shimmer 只使用现有作用域动画和成功帧可见性；停止、Reduced、透明、零尺寸、离屏、窗口隐藏和卸载结束其自发帧需求，不改变文字布局。

## 49. Attachment

AttachmentState 为 Idle／Uploading／Processing／Error／Done，默认 Done；AttachmentSize 为 Default／Sm／Xs，支持 Horizontal／Vertical。应用提供状态、标题／说明、普通正文、media 和 actions；Image 由调用方装载及持有，控件不会上传、下载、重试或关闭借用图片。media 可明确选择图标／图片；Uploading／Processing 默认运行指示和标题 shimmer，错误有独立颜色与文字，Idle 使用虚线边框，完成停止动画。

默认横向卡片的最小建议宽为 160，竖向为 120；有限父宽仍可收缩。图标媒体默认边长 40／32／28，竖向媒体按正文可用宽度取正方形；图标在媒体区域中居中，图片按实际方形区域紧约束测量并以 Cover 填满，图像裁剪仅发生在媒体区域。标题和说明在有限宽度截断，完整正文仍是普通 View。竖向动作位于媒体逻辑末端的上方覆盖层，横向动作单独测量，空间不足时移到下一行。整卡 onClick 与独立 actions 不双触发；撤销整卡动作保留正文和动作挂载，禁用后整个卡片不接受输入，表面与子动作焦点环均保留实际空间。

attachmentGroup 复用 Carousel 的唯一 keyed 子树、实际测量吸附和离屏输入管理，默认横向、Content 尺寸、12 间距、无前后按钮；支持真实拖动、横向滚轮和键盘，垂直滚轮继续交给外层。逻辑首尾存在隐藏内容时应用边缘透明渐变，静止不自发请求帧；减弱动态、零尺寸及卸载沿原有生命周期。分组不复制图片或为循环制造重复交互实例。

## 50. Trace

TraceStatus 为 Complete／Running／Error／Pending，默认 Complete。traceLine 是普通状态行，提供 title、description、icon、显式动作、主题与焦点；Complete 无默认运行标记，Running 有 Spinner／可停 shimmer，Error 使用 destructive，Pending 降低透明度。纯 line 不加入 Tab；链接、Dialog、Sheet 等由显式动作和普通 View 组合。Trace 不执行 agent／tool 任务或计算业务进度。

trace(title, content) 组合状态行和已有 Collapsible。未提供外部 open Binding 时，尚未被用户操作的行仅在 Running 默认展开；第一次明确打开／关闭后保留该选择，流式追加和状态变化不强行重开。提供 open Binding 时读取实际接受结果，拒绝 setter 不发成功变化通知。触发器先请求切换，再在仍挂载时调用 line.onClick；onOpenChange 只报告实际接受的展开变化。嵌套步骤独立持有展开选择，关闭保留策略使用 ContentRetention；KeepMounted 的正文不可见时退出输入与帧参与，恢复后保留原编辑状态。

展开正文使用逻辑起侧边线和内边距，标题与描述在窄宽下先限制描述宽度再截断标题；正文和触发器共享稳定槽位。焦点、IME、退出动画、Reduced、Accepted／Discarded、停帧与卸载继续使用既有协议。验收覆盖五个会话展示组件的全部变体、独立动作、内容保留、真实主题／RTL／窄宽、完整焦点环、运行态停帧、图片借用及嵌套 Trace 对 MessageScroller 阅读位置的影响。

## 51. Questionnaire

QuestionnaireState 由应用持有。QuestionKey 与 QuestionChoiceKey 是不同的值类型，题目和固定选项分别按 key 保持身份；QuestionKind 为 Single／Multiple／Freeform，选择题可额外声明一项 QuestionFreeform。每个 freeform 只有一个 TextEditorState，隐藏、前后导航和条件停用保留草稿及编辑历史；结果和持久化快照才读取 committedText。定义只保存题目、说明、required／enabled、选项和局部纯校验，不执行异步业务。

QuestionAnswer 为 Choice(key)／Text(value)，QuestionnaireAnswer 为 Unanswered／Skipped／Single(answer)／Multiple(answers)。未回答与明确 Skip 分开；选择题结果按定义顺序交付固定选项，已选 freeform 位于末尾，空白是否合法由 allowBlank 指定。Next 校验当前题；optional 也须回答或显式 Skip，required 不可 Skip。Previous 不校验当前题。Submit 校验全部 enabled 题，失败定位首个无效题，成功交付不可变的 keyed 结果；没有 enabled 题时为 0／0 和空结果。被停用的题目不参与导航、进度、校验和结果，但保留草稿。

replaceQuestions 按稳定 key 保留同题型答案和仍存在的 freeform 编辑器，移除已删除／停用固定选项的选择；题型变化重置该题答案，题目删除释放所属草稿。snapshot 同时保存未选 freeform 的文字、选择、Skip、题型与活动题。restore 先验证 key、题型、选择及 Skip，再一次性恢复，成为新的 reset 基线；省略题目恢复为空答案。reset 按当前定义恢复基线中仍匹配的题目，新题从空答案开始；两者清空错误、组合输入和编辑历史，不发送结果。普通重排和条件显隐不改变基线。setErrors 接入调用方的 keyed 错误，可定位首个 enabled 错误；编辑对应答案清除此题错误。

questionnaire(state, onSubmit) 的 busy／enabled 是显式应用输入。默认 Next／Submit 可激活以显示校验结果；busy 停用回答和导航，单次激活只交付一次，重入不重复调用。成功交付后的重复提交须等更新场景 Accepted，防止同一帧中的后续按键再次读取旧 busy；异步保存状态仍由调用方持有，完成后自行清除 busy 或设置错误。Dialog 关闭只取消展示，不 Skip、reset 或 submit。QuestionnaireStrings 提供按钮、进度、可选／跳过状态和错误文案；题目文字属于定义，组件不引入 locale 或网络服务。

默认选项卡片最小高度 44、内边距 12／10、圆角 8，选择标记 16、快捷键提示 20、卡片间距 8；标题 16／500、说明 14、进度 12／500，题目及导航间距 16。有限宽度下选项组与输入及导航占用同一可用宽度，正文自然换行，快捷键在提示框中居中。操作区保留逻辑起侧 Previous 与末侧 Skip／Next／Submit，必要时换行；所有长度随文字密度变化。表面和输入使用同一主题、Press、KeyNavigation 和 TextEditor，focusOutset 纳入外部布局，不能在选项或问卷边缘裁掉。QuestionnairePart 的 Item／Title／Description／Choice／Choices／Input／Error／Progress／Actions 可包装或替换默认 View，默认导航和进度具有稳定槽位。

固定选项按 enabled 顺序分配 1–9、a–z 快捷键，选择后不自动翻题；文本输入持有焦点或正在组合时暂停。Single 的箭头选择复用 Radio 的 roving 协议，Multiple 的选项可分别 Tab；ArrowLeft／Right 仅在焦点未处于回答控件时前后导航，不截获文本和 Radio 动作。Primary+Enter 校验并继续，末题提交；重复按键和组合输入同次提交不另触发问卷动作。成功导航和校验失败的焦点转移在新场景 Accepted 后执行；依赖实际尺寸的输入域启停同样在 Accepted 回调发布，避免构建场景时同步触发编辑器失焦。零尺寸、禁用、旧题及卸载不响应输入或保留待处理焦点。默认无持续动画，空闲不请求帧。

## 52. 原生桌面包装

原生菜单使用独立 NativeMenuContent 描述，nativeApplicationMenuBar／nativeWindowMenuBar、nativeMenuButton／nativeContextMenu 及标准编辑角色桥接见[原生菜单组件规范](SCOOP-UI-NATIVE-MENUS-SPEC.md)。应用附属项复用 ApplicationElement，不占窗口布局槽；窗口菜单只透传正文。原生状态更新沿逻辑队列，锚点与窗框区域沿 Accepted 几何。

windowChrome、windowDragRegion、windowResizeRegion、windowControls 的能力协商、原生区域、实际系统几何及关闭请求见[窗框组件规范](SCOOP-UI-WINDOW-CHROME-SPEC.md)。窗口／应用 scope 的工具窗口、类型化模态与文件面板控制器，以及打开／保存按钮见[原生窗口组件规范](SCOOP-UI-NATIVE-WINDOWS-SPEC.md)。控制器只销毁自己创建的窗口，借用和实际原生退休继续遵守 Window／UI 合同。

nativeTrayIcon 在独立 scoop.ui.component.tray Cone 中实现相同的应用挂载协议，菜单复用上述公共描述；普通组件不依赖托盘或 Linux DBusMenu。独立 API、NativeMenuUseId 归属与资源收尾见[托盘组件规范](SCOOP-UI-TRAY-SPEC.md)。同一组功能最终由综合 desktop demo 展示，实施与三平台验证状态见[桌面能力实施记录](../desktop-ui/PROGRESS.md)。

组合输入的 InputProps／InputBuilder 可带 TextFieldExpansion(expanded, setExpanded)，用于实际候选弹层的状态和请求入口；Combobox 自动提供该值，查询不会展开或转移焦点。Select、DropdownMenu 和 Combobox 触发器发布实际 expanded 与 controls 关系，辅助技术的展开／折叠请求沿原 open Binding 和关闭 veto，返回实际采纳结果。SelectProps／SelectBuilder 与 SelectItem／SelectItemBuilder 提供 ComponentSemantics，分别控制触发器和选项的命名及关系。

## 53. 组合控件的默认语义

所有默认语义来自控件当前数据和已接受布局，不通过重放鼠标事件实现动作。ComponentSemantics 可覆盖名称、描述、错误、关系和公告策略，不能覆盖真实 enabled、readOnly、selected、expanded 或编辑资格；自定义内容保留原交互后代。业务 Binding 拒绝改变或关闭回调否决请求时，语义动作也返回 Rejected。

RadioGroup、Tabs、Calendar 等静态选择容器显式发布 Single／Multiple 和 required，不由原生 role 推测。ConversationActionBuilder 及对应 Bubble／Marker／Attachment 等 Props 接受 ComponentSemantics；可点击卡片使用实际 PressControl 的语义动作和焦点，失去动作时保留内容挂载、退休旧动作身份。Questionnaire 的 choice 卡片发布真实勾选或单选状态，正文、错误和提交按钮沿同一模型。MessageScroller 接受 ItemSemantics，未提供的离屏内容保持未知，查询不得调用 TranscriptItem.content。

InputOtpProps／InputOtpBuilder 提供 semantics，整个 OTP 对应一个 TextField，复用同一 TextEditHost、字段标签／required／错误和选区，不为每个视觉槽创建独立文本输入。受保护内容、长度过滤、撤销、替换及拖放均沿原编辑策略。

CalendarProps／CalendarBuilder 提供 semantics 和 daySemantics(CalendarDay)。月份对应有限 Table，每个视觉行对应 Row，星期标题、周号和日期携实际行列位置；日期默认使用完整 ISO 日期命名，可由 daySemantics 本地化，发布实际 selected、enabled 和 required。单选／多选的 setSelected 沿原选择约束，范围选择沿同一两次激活流程；未完成的预览不能冒充已选中范围。翻页按钮有明确名称，查询不翻页、不移动焦点。

DatePickerProps／DatePickerBuilder 提供 semantics、popupSemantics。输入或触发按钮发布展开状态、当前文本／解析错误及 controls；日期弹层和 NavigationMenu 面板复用原 open、关闭请求及 veto，不建立第二套开关状态。图标触发器必须有可读名称。

ToastProps／ToastBuilder 提供 semantics，默认 live=Polite，可明确改为 Assertive 或 Off；ToastAction 也可设置 semantics。每条通知具有独立 Group，标题和描述来自可读取内容，关闭动作沿原 ToastState，关闭按钮有明确名称。首次实际显示后只公告一次，内容后续变化使用同一节点的 live 更新；Loading 使用 busy 暂缓公告，关闭或模态域外节点不发迟到公告。叠放且内容未放置的通知不暴露不可操作的子按钮。

ImageView、PathView、Spinner 和 Separator 的 Props／builder 提供 `semantics: ComponentSemantics? = None`，默认用于装饰。显式提供时分别发布 Image、无数值的 ProgressBar 和带方向的 Separator；应用提供有意义的名称，库不从像素或资源路径猜测替代文字。Avatar 默认 Image，名称沿 fallback 或显式 semantics，在图片加载成功后保留；交互 badge 后代仍独立存在。Breadcrumb 的链接发布 Link、当前项发布 selected；Pagination 的页项发布实际选中状态，图标形式的上一页／下一页仍使用配置文字命名。

可调整宽度的表头为实际拖动区域发布带数值范围的竖向 Separator，名称包含列标题，步进与键盘保持一致；未接受布局时不声称已知当前宽度。最大宽度未设时使用有限 Double 的上限，不将当前窗口宽度当作列宽限制。语义调整经过同一列宽 Binding 并检查采纳结果。Sidebar rail 发布实际展开状态，WindowControls 的最小化／最大化／还原／关闭按钮可通过 semantics 回调命名；Badge、Item 和其他可点击卡片的语义动作复用原 PressControl。

WindowControls 的默认命名函数 `windowControlSemantics(button, maximized)` 为公共函数，应用覆盖个别按钮时可继续调用它处理其余按钮。它只返回 ComponentSemantics，不创建窗口资源或执行窗口操作。

## 54. Tree 数据与状态

Tree 的完整呈现、交互与交付范围见 [Tree 设计](../ui/tree/DESIGN.md)，实际交付见[实施记录](../ui/tree/PROGRESS.md)。本节首先规定模型合同；组件、异步和原生语义随对应实现批次补齐，不将尚未实现的入口视作可用 API。

### 54.1 不可变数据与展开行

`TreeNode<T>(key, value, label, children = Leaf, enabled = true, selectable = true, checkable = true, checkboxEnabled = true, draggable = true)` 保存类型化业务值和显式 ViewKey。`TreeChildren<T>` 为 Leaf、Known(Array<TreeNode<T>>) 或 Deferred；Known 空数组是已加载的空分支，Deferred 才是未加载。节点不保存标题 View。enabled=false 停用该节点的用户动作，不隐式禁用后代；细分资格可表达可展开但不能选择／勾选／拖动的节点。

`TreeData<T>(roots)` 在新快照边界迭代建立 O(N) 的 key、父项、深度、同级位置和子树范围索引，拒绝 Position、重复 key、循环或共享挂入；同名节点合法。不会递归使用与深度成正比的调用栈。`node(key)`、`indexOfKey(key)` 和 `pathTo(key)` 只访问已知数据，未知项返回 None。`withChildren(key, children)` 返回新的完整快照，仅重建目标及祖先节点，保留其余节点引用；未知父 key 或重复新 key 报参数错误，原快照不变。

`TreeState<T>` 持有数据、展开、选择、勾选、查询和列状态。`replaceData` 明确替换数据，不按隐藏或删除结果擅自清空应用的展开／选择／勾选值；未知 key 可保留作待加载恢复值，但不产生可见行。所有明确动作先检查 owner 线程及 State 的可写阶段，render／measure／scene／原生只读查询不得调用它们。

展开、选择、级联勾选分别可接收 key 数组 Binding；独立勾选使用完整 TreeCheckValue 的 Binding；查询和列状态也可整体绑定。无 Binding 时仅初始化一次本地 State；有 Binding 时其值是唯一真相。写入后读回采纳值，只有实际变化才通知。动作返回是否达到请求状态，被拒绝的值不先显示成功；单项用户动作拒绝未知或相应资格禁用的节点。整体恢复值允许包含未知、禁用节点，不把它们转化为用户动作。回调使用 TreeChangeOrigin 的 Programmatic／Pointer／Keyboard／Accessibility 和类型化节点，不参与第二条写入路径。

`initialExpandAll` 只展开初始已知的非空／Deferred 分支；`initialExpandParent` 默认 true，只扩充初始 keys 的祖先。`setExpanded(keys, expandAncestors = false)` 可在本次动作显式扩充祖先，后续手动折叠不因残留的后代 key 再次打开。Leaf／Known 空分支没有可展开行；数据接入不会重放初始化开关。

`TreeProjection<T>` 是只读展开行快照，包含节点、父行索引、深度、同级位置、有效展开状态及可见子树的排除末端。data／展开／查询／排序变化才构建 O(V) 的当前 V 行投影；滚动、选择、勾选、列调宽及显隐复用原投影。连接线与吸顶沿父行索引查询，不为每行复制完整祖先数组。按 key 的行查找不扫描挂载 View。

### 54.2 查询与列

`TreeQuery<T>` 含 text、Highlight／Filter 模式、expandMatches 及可选类型化 matches。默认匹配对节点 label 和查询做 Unicode casefold 后执行包含判断。Highlight 只标记命中，expandMatches 可临时展开祖先；Filter 保留命中及祖先并临时展开通路。清空查询恢复存储的展开状态，不写回展开 Binding；只搜索已加载数据，不构建单元格或触发加载。查询结果只在数据或查询快照变化时重算。

`TreeColumns<T>(columns, treeColumn)` 是非空、列 id 唯一、包含指定树列的不可变定义。`TreeColumn<T>` 包含稳定 String id、header 文字兼默认无障碍名称、cell(TreeNode<T>)、可选 headerView、semanticText、TableColumnSize、alignment、hideable、resizable 与可选业务值 compare(T,T)。只有树列负责层级控件，其他列保持原始单元格；树列不限于物理第一列。

`TreeColumnState<T>` 将列定义、hiddenColumns、widths 和单列 TableSort 合为一个可整体绑定的不可变值，构造时检查列引用、重复状态、宽度范围及排序能力。TreeState 的 replaceColumns、setColumnVisible、resizeColumn、resetColumnWidth、setSort／toggleSort 通过该值一次写入并读回，绑定拒绝时保留实际采纳值。树列不可隐藏，非 hideable／resizable 列拒绝对应用户操作。更换定义保留仍有效的同 ID 状态，按新范围收敛宽度，移除失效的隐藏／宽度／排序项；整个更新也可以被绑定拒绝。显式列模式只剩一列时仍保留定义和表头语义。

排序对每组直接子项分别稳定执行，根节点也是一组；相等时保持来源顺序，降序不翻转相等项。先排序同级，再展开和过滤，不能排序整个展开数组。比较只读取业务数据；数据、排序或列定义变化才更新同级顺序。宽度／显隐状态变化不会重跑比较或搜索；隐藏排序列不取消已生效排序。

### 54.3 选择与勾选

TreeSelectionMode 为 None／Single／Multiple，Single 的恢复值最多一个 key。明确的 setSelected 恢复值独立于焦点；单项 select 支持 Replace／Toggle／Range／AddRange。Range 在当前投影中取锚点到目标，跳过不可选择项。连续范围动作复用开始时的基线；反向缩短不累加旧范围。锚点离开投影后取实际焦点 key 或目标作为新锚点。折叠及过滤不主动裁掉已存的隐藏选择。

`TreeChecking.Off` 不提供用户勾选动作；`Cascade(initialKeys = [], binding = None)` 只接收 checked keys；`Independent(initial = TreeCheckValue(), binding = None)` 接收 checked／halfChecked，二者不得重叠。TreeState 的 checkState 返回既有 CheckState 三态，setChecked(key, value) 沿配置操作；完整恢复用 setCheckedKeys 或 setChecks，错误策略调用报状态错误。

级联向下传播勾选意图、向上汇总：enabled=false、checkable=false、checkboxEnabled=false 均为传播边界，排除该分支且不穿透其后代；边界自身的外部值照常显示。没有可参与子项时保留自身意图，不从空集自动选中。取消子项须同时移除祖先的全选 key，后续读取不能从旧父 key 重新选回。用户操作只更新相关子树和祖先的勾选结果，序列输出允许按结果数量物化；外部完整值或数据变化允许 O(N) 重算。过滤不改变基础树的勾选范围。

Deferred 父项的 checked key 保存分支意图，不发起加载；后续以 withChildren／replaceData 接入的可传播子项继承最新意图，再汇总三态。独立模式只改目标 key，Mixed 的用户激活转为 Checked。变化通知携实际 resolved checked／halfChecked 值；被拒绝的勾选不改缓存结果或通知成功。


### 54.4 Tree 视图、共享轨道与交互

`tree(state) { ... }` 和 `directoryTree(state) { ... }` 使用同一 Tree／TreeProps／TreeBuilder。目录入口默认单击展开、目录／文件图标、整行命中和祖先吸顶；普通入口默认仅展开器展开，其他预设可覆盖。选择、勾选和展开动作仍只写入 TreeState。`TreeExpandAction` 的 Switcher／Click／DoubleClick 决定标题激活是否展开；展开器总能独立操作，点 Checkbox 不选择行。

width／height 指组件外部尺寸。virtualize 默认 true，需要有限的 height 或父约束；关闭虚拟化可使用自然高度，此时没有独立纵向溢出就不吸顶。固定行高裁剪到相同行高，可变行高取全部可见列内容的最大高度。ItemExtent 的数值、indent 和行留白按主题文字密度缩放。显式列模式使用同一 TableTracks 解析的列宽，不按每行内容重新计算；Auto 仅使用列标题、samples 和树列槽位等明确的自然宽度输入。隐式单列可显式指定 contentWidth；显式列不能同时指定 contentWidth。

树列内的层级缩进和展开器、复选框、图标槽不参与 Row 的主轴压缩。长标题或窄列只缩小标题的可用宽度，不能压窄展开按钮、勾选区域或改变层级缩进；各槽仍按同一主题文字密度缩放。

启用 showLines 时，连接线按实际行高在树列内绘制。竖线从展开节点下方接到首个可见子项。有后续可见同级节点时，竖线贯穿该分支的后代行，并在最后一个可见同级节点的横线处收束。正文和吸顶行使用相同的连接线几何，并沿各自的可见区域裁剪。

表头保持在纵向正文之外，showHeader=false 隐藏视觉表头但保留列名称与操作。排序和调宽分别调用 TreeState 的同级排序与宽度 Binding。表头、正文、吸顶行共享横向 ScrollState；纵向滚动条始终位于物理视口边缘。RTL 只改变逻辑列和树缩进的方向，不改变上下导航。隐藏列不构建单元格，列 id 与节点 key 保持独立身份。

Tree 默认一个正文 Tab 入口。上下、Home／End 和 PageUp／PageDown 导航当前展开行，左右按阅读方向展开／进入子项、折叠／返回父项；导航跳过不可用行。Space 优先勾选，否则切换选择；Enter 激活节点。Primary／Shift 选择沿当前投影执行，多选目录的普通激活替换选择，Primary 切换，Shift 扩展连续范围。输入仅在行主焦点目标处理，行内编辑器可消费自己的按键。Typeahead 读取已加载的展开标签，不构造或加载候选。

F2 进入当前行已有的首个交互子目标；Escape 从未消费该键的行内控件返回主行。行内 Tab 沿可见列及实际子目标继续，越过该行后返回外部 Tab 顺序。隐藏正在聚焦的列、折叠或删除当前行，在正常更新／Accepted 收尾中回到同一行、存活祖先或邻近行；render／measure／scene 不修改焦点。

### 54.5 祖先吸顶与阅读位置

`TreeSticky(enabled = false, maxRows = 7, maxHeightRatio = 0.4)` 描述吸顶策略。父项自然位置滚出对应顶部槽位且当前展开子树仍占据阅读位置时，沿外层到内层保留能容纳的完整行；高度上限以扣除表头后的正文视口计算，不足一行不吸顶。接近子树末端时该祖先被边界向上推离，其可见区域不会覆盖其他已固定祖先。

同一行只有一份挂载、状态、焦点、菜单、单元格和语义身份。Lazy 布局为普通行、吸顶祖先和活动项各放置一次；场景通过 `SceneContext.item(key)` 分区呈现，每个已放置项只呈现一次。吸顶不增加内容高度或滚动范围，也不写入 ScrollPadding.top。正文的 clip 和 `withScrollReveal` 扣除实际被祖先遮挡的区域，吸顶行使用自己的可见槽位。

普通行使用靠近当前视口的共同局部原点，滚动位移由正文整组平移应用。当前普通行及其顺序一致时复用逐项呈现所用的 key，稳定子场景沿 UI 的场景缓存合同复用并以本轮变换与裁剪重放。正文、吸顶槽位、命中和语义几何仍在同一 Accepted 帧提交。

KeepVisible 默认保留吸顶区下方第一实际阅读行的 key 和项内偏移。节点插入、行高或列宽变化时结合新吸顶高度重新求阅读位置；用户的新滚动／定位意图优先。目标消失时沿存活祖先或邻近位置回退。Discarded 帧不发布阅读快照、吸顶几何或成功定位状态。

`TreeHandle` 绑定一个实际挂载，提供按 key 的 scrollToItem／focusItem、按节点与列 id 的单元格显露／聚焦，以及最近 Accepted 的阅读快照。可显式 expandAncestors；拒绝的受控展开、未知节点、隐藏列不会伪造成功。焦点请求先准备目标行，再使用真实焦点资源；静态内容可以显露，不产生虚构的输入目标。

### 54.6 Tree 的逻辑语义

单列与多列都用 Tree 集合；后者附带原 SemanticGrid、真实表头和单元格坐标。describe 只读同一投影与 TreeState，发布 parentKey、hierarchyLevel、siblings、expanded、selected、checked 和 busy。未知／隐藏的选择 key 不进入当前集合快照，叶节点不公布展开动作。离屏展开、选择和勾选沿原模型，查询不调用标题或 cell 工厂。

隐式单列自定义标题可声明 `titleFocusable = true`，显式 TreeColumn 可声明 `focusable = true`，表示该列数据项具有真实交互目标，供离屏语义使用；原生 Focus 仍须准备和解析实际目标，不能以声明代替成功聚焦。吸顶只更新原行及单元格的 Accepted 几何，保持原父子关系与逻辑阅读次序。

### 54.7 按需加载与任务寿命

`TreeLoader<T>(scope: CoroutineScope, load: suspend (TreeNode<T>) -> Array<TreeNode<T>>)` 借用应用的 UI owner 作用域。`TreeState` 接受 loader、onLoad、onLoadError，提供 setLoader、loadStatus、loadingKeys、loadedKeys、loadChildren、retryLoad、cancelLoad 和 close。组件不持有调度器或网络客户端；加载与模型发布必须回到模型的创建线程；该 UI owner 作用域的关闭／取消也在同一线程执行。Leaf 与 Known 为已知状态，loadedKeys 仅枚举 Known 分支，不维护独立的“已完成”真相。

采纳后的显式展开启动 Deferred 请求；初始／外部 Binding 的展开在普通更新边界同步。纯查询、勾选、render、测量和语义枚举不启动加载，查询临时打开的路径不改写展开状态。交互视图接入 Deferred 数据时必须提供 loader，纯模型允许尚未接入 loader。当前 key 的请求去重；失败保留 Throwable，并由 retryLoad 显式重试。取消恢复 Idle；关闭后不再启动任务。

折叠保留在途请求，成功后发布 Known 子项并保持实际展开状态。替换数据保留引用未变节点的任务，取消已删除或被替换节点的任务与错误；替换 loader 或关闭取消全部任务。完成时同时核对节点引用和当前任务身份，旧结果不能覆盖新数据。成功发布后才通知 onLoad，失败不变成 Known；子项接入复用当前排序、勾选与投影。某个视图卸载不关闭外部 TreeState。

勾选的逻辑状态和辅助技术动作归属原 TreeItem，行内可视 Checkbox 不重复发布第二份勾选语义。父行显示加载指示，并发布 busy；错误状态提供明确的重试动作及描述。空 Known 分支保留目录图标而没有展开动作。自定义 loadingIcon 复用同一父行位置，不产生伪业务子项。

### 54.8 树拖放

`TreeDrag<T>` 由 onDrop、allowDrop、enabled、expandDelay 和可选 content／onStart／onEnter／onOver／onLeave／onEnd 配置，经 TreeProps／TreeBuilder.drag 接入。默认传递节点文字及同模型的类型化 localData，拖动一节点及整棵子树；独立行内控件沿原输入消费规则处理。

可拖动行使用 [触摸长按拖出](SCOOP-UI-DRAG-DROP-SPEC.md#31-touchpen-来源)。轻触按普通行规则选择，滑动交给视口滚动。手指在同一行保持 500 ms、移动不超过 8 个逻辑像素后，再相对长按位置移动至少 4 个逻辑像素才拖动节点。长按后直接松手不选择或移动节点。长按识别前移出、第二触点、取消、禁用或卸载均撤销候选。普通行和吸顶行使用相同规则。鼠标和笔保留原来的拖动方式。

`TreeState.dropTarget(source, target, position)` 返回当前合法的 `TreeDrop<T>`，其中 position 为 Before／Inside／After，parent 和 before 使用稳定 key；before=None 表示追加。After 位于目标整个子树后的同级位置。拒绝自身／后代环、失效 key、禁用节点、不可拖动来源、叶节点 Inside 及无变化移动；排序期间拒绝 Before／After。Inside Deferred 只表达业务追加意图，不伪造数值索引。

组件使用真实行高解析上下间隙和中部，按当前数据再次判断落点。多列不把非树列的 x 坐标解释为层级缩进。吸顶行保持相同来源、目标和业务回调。悬停 Inside 经一次性 deadline 展开，并沿普通加载路径取子项；正文上下边缘复用原 ScrollState 自动滚动，吸顶遮挡区不是上边缘热区。离开、失效、隐藏窗口或卸载撤销反馈与定时任务。

只有 onDrop 的业务回调提交数据，组件不预先移动内部副本。`TreeData.moved(source, target, position)` 是已加载数据的纯更新便利方法，成功时保留未变化节点引用及来源子树；不合法或未知目的子项返回 None。业务可以将它与 replaceData 组合，也可以执行自己的 IO。

### 54.9 外观与动效

祖先背景不透明，正文与祖先在同一轨道和裁剪范围内绘制；吸顶区提供边界分隔。选择背景沿 Table 使用主题的 muted 表面，保持默认及自定义单元格正文色可读。主题的密度、RTL、减少动画与默认文字样式共同生效。静态标题、错误描述和自定义内容保留原可访问性身份。

展开箭头、选择和 hover 使用现有 Animatable；结构变更只对新出现或重排的实际挂载行过渡，折叠行立即退出输入与语义，不保留可点击的旧行副本。滚动新挂载行和吸顶位置不做追赶动画，减少动画立即收束；静止时不持续提交动画帧。

## 55. NumberBox

`NumberBoxState(value: Binding<Double?>, options: NumberBoxOptions = NumberBoxOptions())` 持有原数值绑定和唯一的 TextEditorState editor；error 是可观察的显式提交错误。数值为有限 Double；integers=true 要求没有小数部分，不承诺全部 Long 精度。options 提供 minimum／maximum=None、step=1、largeStep=10、required=false、integers=false，以及明确的 parse／format 函数。边界有限有序，步长有限且为正；整数模式的边界和步长为整数。

`numberBox(state, configure: NumberBoxBuilder.() -> Unit = {}): View` 与 ChildrenBuilder 同名成员共用构造实现。NumberBoxProps／builder 提供 label／placeholder／description、enabled=true、readOnly=false、invalid=false、spinButtons=true、commitOnBlur=true、fonts／theme=None、inputStyle／buttonStyle、focus、labelTarget、semantics、onValueChange 和 key。输入正文与步进按钮组成同一 InputGroup，保留一份输入宿主、撤销和 IME 连接；默认按钮在逻辑 End。

commit 解析完整已提交草稿，空文本按 required 判断；非法、越界或 Binding 拒绝均保留草稿和原值。reset 用原绑定重新格式化，composition 时拒绝。外部有限值变化仅在非编辑且非 composition 期间同步草稿，不自行夹取或改写外部值。解析器只在提交／步进执行，不能在 render／measure／scene 中运行。

stepBy(direction: Int, large: Boolean=false) 接受 -1／1，读取当前草稿并计算一次候选，再夹到边界并一次提交；空值以 0 为起点。数值溢出局部饱和到实际边界或有限 Double 极值。所有提交回读 Binding，只有实际采纳的变化才通知 onValueChange。Up／Down 使用小步长，PageUp／PageDown 使用大步长；composition、系统修饰键、禁用、只读不调整。按住按钮使用一个原生 deadline，释放、取消、移出、第二触点、失活、禁用和卸载收尾，不补触发迟到动作。

## 56. TimePicker

`TimePickerState(value: Binding<LocalTime?>, options: TimePickerOptions = TimePickerOptions())` 保存原绑定和唯一 editor；commit、reset 和可观察 error 区分草稿、解析失败及已接受值。options 提供 clock=Hour24（另有 Hour12）、minuteIncrement=1、secondIncrement=1、showSeconds=false、required=false、am="AM"／pm="PM"，以及可选 parse／format；步长为 1–59，两个时段标签非空且不同。默认解析 ISO 小时／分钟／可选秒，12 小时格式明确区分 AM／PM，12 AM 为 0 点，12 PM 为 12 点。时间使用 LocalTime，不查询时钟或推测时区。

`timePicker(state, configure: TimePickerBuilder.() -> Unit = {}): View` 和 ChildrenBuilder 同名成员使用同一构造实现。Props／builder 提供 label、editable=false、enabled=true、readOnly=false、commitOnBlur=false、open=None、width=None、fonts／theme、inputStyle／buttonStyle、focus、labelTarget、semantics、onValueChange、onOpenChange、onCloseRequest、onClosed 和 key。非编辑入口以独立的小时／分钟／可选秒／时段单元及竖向分隔线显示时间；自定义 formatter 使用缓存的完整显示。width 默认按字体密度采用 242，四段采用 322，显式值为有限非负逻辑尺寸；标题和错误在控件边框之外。编辑入口借用同一 editor；两者打开相同的非模态选择弹层。

弹层保留独立的待确认 LocalTime，小时、分钟、可选秒和时段以并排的滚动选择列呈现；默认每行 40、九行视口，中心行显示待选值，选中带使用主题小圆角和外侧留白，列之间以细线分隔。选择列隐藏滚动条，仍支持滚轮、触摸与键盘滚动。在接受帧的全部状态发布完成后读取 ScrollState 并更新中心项，不用上一帧的位置覆盖点击或键盘选择；停止后贴合整行，点击和键盘选择把目标放入中心。打开后把真实焦点交给小时列的当前项，方向键调整待确认值，Enter 确认。确认／取消位于列下方，只确认后一次写入绑定，取消不写入。选择列复用原 ListView／VirtualList 和 ScrollState，不创建嵌套下拉菜单。选项保留打开时不在步进序列上的值，不暗中舍入；未显示的秒和纳秒在弹层编辑其他部分时保留。非法输入、required 空值或 Binding 拒绝均保留错误和草稿。外部变化不覆盖聚焦、composition 或打开弹层中的草稿；idle 更新及 reset 同步原值。解析／格式化在明确动作或同步时执行，render 不调用解析器。输入、选择和关闭均使用最新 Props，只有实际接受的变化才通知；禁用、只读、IME、关闭 veto、焦点恢复、卸载与主题继承沿原 UI 合同。

选择列的居中请求在目标位置被接受前保留待选值；键盘选择随后产生的惰性焦点显露请求不能把待选值改回旧中心。先完成实际项焦点，再完成该项居中；用户滚动可以打断尚未完成的居中请求。两者复用 ScrollState 的请求版本与原焦点合同，不增加第二个滚动所有者。

小时、分钟与秒列循环显示有效候选，边界的上下邻行仍有可选择的值，点击、键盘与滚动可以跨过首尾。使用同一候选序列的有限重复段与原 VirtualList；停止滚动后把外侧重复段平移回中央段，相同值的九行画面不变。只有该列已有实际焦点时同时迁移焦点，再完成居中，不抢走其他列的焦点。AM／PM 保持两个非循环候选，边缘空行不可选择。

退出与卸载期间的输入活动、关闭和延迟提交先检查所属挂载；不从已退休的 Props 读取状态或触发通知。关闭整个 UI 根不提交时间草稿，也不改写借用的业务绑定。

## 57. ColorPicker

`ColorPickerState(value: Binding<Color>, options: ColorPickerOptions = ColorPickerOptions())` 保存原 sRGB Color 绑定、唯一 hexEditor、RGB／HSV／透明度的 NumberBoxState 及 error。options 提供 alphaEnabled=false、showHex=true、showChannels=true；分量须有限且在 0–1 范围。hue 为 0–360 度，saturation／brightness／opacity 为 0–100；灰色保留已选择的 hue，黑色同时保留 saturation，使调整亮度能恢复用户选择。模型的 setHsv／setRgb／setAlpha／commitHex／reset 是明确动作，不在 render 中写状态。

`colorPicker(state, configure: ColorPickerBuilder.() -> Unit = {}): View` 与 ChildrenBuilder 同名成员共用实现。Props／builder 提供 label、enabled=true、readOnly=false、width=320、spectrumHeight=180、fonts／theme、focus、semantics、onValueChange、onValueCommit、onValueCancel 和 key。正文包含二维饱和度／亮度色谱、hue 滑块、可选透明度滑块、棋盘预览、Hex 输入以及 RGB／HSV 通道切换。非透明度编辑保留原 alpha；alphaEnabled=false 隐藏透明度控件并拒绝含 alpha 的 Hex 输入，不静默丢失业务透明度。

Hex 使用 #RRGGBB 或启用 alpha 后的 #AARRGGBB，六位形式保留当前 alpha。只在 Enter／明确 commitHex 解析，非法和 Binding 拒绝保留草稿与错误。RGB 通道为 0–255 整数；HSV 通道按显示单位编辑且不预先量化原色彩。accepted 写入均回读 Binding，回调只报告实际采纳的变化，idle 外部更新同步各编辑文档。

色谱复用 Drag 的鼠标／触摸捕获和取消合同，只有被接受帧的几何参与命中；拖动、方向键和辅助技术操作使用当前 Props。左右改变饱和度，上下改变亮度；Escape 撤销当前拖动，仅在绑定仍为本次拖动最后一次接受值时恢复起始色彩，外部更新不被旧拖动覆盖。释放通知 commit，失焦、禁用、失活和卸载收尾；HSV 数字编辑为不能使用二维指针的用户提供相同功能。色谱和预览呈现实际色彩，主题负责边框、文字、焦点和禁用外观。

ColorPicker 的色彩滑块使用本组件的中性采样标记：普通／按压取主题正文前景，悬停采用前景与画布的轻微混色，高对比度采用强调色，禁用取滑块轨道的禁用填充。默认外径 20，沿主题中性外环保持 10 内径，不继承普通 Slider 的强调色中心或悬停／按压内径变化；普通 Slider 的默认外观保持其原合同。

## 58. CommandBar

`CommandAction(key, label, onInvoke, icon=None, enabled=true, checked=None, priority=0, alwaysOverflow=false)` 描述一个可调用或可切换的命令。`CommandBarEntry.Action(action)` 与 Separator(key) 组成有序 primary／secondary；所有 key 显式、唯一，Position 不能作为命令身份。checked 使用原 Boolean Binding，切换回读实际采纳值后才调用 onInvoke。界面及溢出菜单始终按 key 查找当前动作，不调用已删除或禁用的旧回调。

`commandBar(primary, configure: CommandBarBuilder.() -> Unit = {}): View` 与 ChildrenBuilder 同名成员共用实现。Props／builder 提供 secondary=[]、content=None、open=None、enabled=true、showLabels=false、spacing=4、padding=Insets.all(8)、width=None、overflowWidth=256、fonts／theme、style、semantics、onOpenChange、onOverflowChange、onCloseRequest、onClosed 和 key。图标存在时默认使用紧凑按钮，showLabels 显示图标旁文字；没有图标时保留文字。content 是独立的逻辑 Start 内容，不随命令重排改变父节点。width 包含 padding，受父约束限制；onOverflowChange 按菜单中的动作顺序报告 key，不包括分隔符。

宽度不足时按 priority 从低到高、同优先级从逻辑 End 起把 primary 动作放入溢出菜单；保留动作的原顺序，alwaysOverflow 和 secondary 始终进菜单。首尾及连续分隔符不会单独保留。布局先测量内容及命令的自然尺寸；独立 content 只占自己的自然宽度，空间不足时先为 More 预留可用宽度再限制 content。随后按剩余空间分配命令及溢出按钮，输入框不能独占整栏并遮住命令入口。隐藏动作退出该帧的绘制、输入与可访问性，菜单使用同一业务动作而没有第二份状态。只有接受帧才发布 onOverflowChange；测量不执行业务回调或写响应式模型。

命令栏是一个 Toolbar 导航组，方向键、Home／End 和 Tab 沿现有 KeyNavigation 跳过隐藏及禁用动作；溢出使用原非模态菜单、关闭 veto 和焦点恢复。宽度变化使当前命令隐藏时，接受帧把焦点移到溢出入口。嵌套 content 的输入保留自己的焦点与键盘处理。主题、文字密度、RTL、减少动画和卸载沿既有 Button／Toggle／Menu／Overlay 合同。

栏内普通命令、切换命令与 More 入口共享局部交互外观：悬停采用主题 accent.background，按压在该层上混入 8% background.foreground，覆盖通用 Ghost／Toggle 的 muted 悬停底色。Fluent Light／Dark 的预设中性悬停层分别为黑 18／255 与白 15／255；普通、选中与禁用状态继续沿原 Button／Toggle 合同。减少透明度先合成到根底色，高对比度保留原配对前景与填充。显示或隐藏标签不改变这些状态颜色。

命令组与内容槽内部不按子项的紧凑高度再次裁剪绘制；完整焦点外框可以占用工具栏既有的外侧 padding。显式容器裁剪应用于带 padding 的外框；溢出命令由布局跳过，不能以裁掉其焦点外框代替隐藏。焦点装饰不扩展按钮的输入区域，窄宽度、隐藏标签与 RTL 使用相同边界。

## 59. DocumentTabs

`DocumentTab(key, title, content, icon=None, enabled=true, closable=true, dirty=false)` 是一个带持久正文的文档。`DocumentTabsValue(tabs, selected=None)` 是有序文档和选中 key 的一次快照；key 显式唯一，selected 为 None 或当前文档 key，tab(key)／indexOf(key) 复用构造时的索引。`DocumentTabsState(initial, binding=None)` 提供 value: Binding<DocumentTabsValue>、select(key)、close(key)、move(key, before: ViewKey?)、insert(tab, before=None, select=true) 与 replace(value)，返回是否发生被采纳的变化。所有操作构造一次完整值并回读原绑定；拒绝不会只删除正文或单独改选中值。close 选中项时优先选择其后的可用文档，再选择其前的可用文档，最后为 None。move 的 None 表示移至末尾；insert 仅自动选择可用的新文档。

`documentTabs(state, configure: DocumentTabsBuilder.() -> Unit = {}): View` 与 ChildrenBuilder 同名成员共用实现。Props／builder 提供 enabled=true、reorderable=true、tabWidth=160、headerHeight=40、retention=KeepMounted、fonts／theme、style、semantics、onAdd: (() -> Unit)?=None、onCloseRequest: (DocumentTab) -> Boolean={true}、onClosed: (ViewKey) -> Unit、onReordered: (ViewKey, Long) -> Unit、onValueChange: (DocumentTabsValue) -> Unit 和 key。默认标题高度含 WinUI 3 的 8 高顶部余量和至少 32 高标题，关闭／添加按钮为 24×24，极小边界按实际空间限制；不让关闭按钮扩展占用标题。标题条在有限宽度下填满视口并按逻辑起始边排列，超出可用宽度时横向滚动；LTR／RTL 沿同一布局。没有 onAdd 时不显示加号或提供添加动作。dirty 只呈现未保存标记，是否允许关闭由 onCloseRequest 决定；业务可在回调中呈现自己的确认流程。

标题、关闭及加号是独立的真实输入动作；关闭按钮不会先选择该文档。点击标题和自动方向键导航选择文档，Ctrl+Tab／Ctrl+Shift+Tab 切换，Ctrl+F4／Ctrl+W 请求关闭，Ctrl+T 请求添加；已消费事件及系统修饰键不越过正文输入。标题列使用横向滚动，关闭及添加后把实际选中项带入视口。只有绑定实际采纳后才通知变化及关闭；外部变化使用当前快照。

标题与正文以原 key 作为稳定父节点，重排和切换不替换同一文档的挂载实例；KeepMounted 保留非活动正文，原 DisclosureBody 负责暂停绘制、输入、语义和动画，Dispose 在不活动时释放。关闭只卸载实际关闭的文档。Tab／TabGroup 的 selected、controls 和 labelledBy 关联保持一致，关闭按钮明确命名，dirty 不重复导出正文。

重排复用原 DragSource／DropTarget。只有同一 DocumentTabsState 的实际文档能作为来源和目标；接受帧记录标题几何，按阅读方向判断 Before／After，当前快照再次验证落点。drop 一次调用 move，不维护平行文档副本，不支持隐式跨窗口移动。禁用、删除、关闭或拖放取消撤销反馈；键盘和辅助技术仍使用同一文档模型。

默认正文与选中标题共享实体页体色，优先使用主题 documentTabs.page／strip 及独立 header 状态色；缺少描述时由主题 card 色覆盖 root 底色取得，不重复叠加半透明填充，标签栏与页体相同时使用实体 muted 底色区分。未选中标题之间绘制主题 border 色的 1×16 分隔线，选中相邻边及悬停／按压的标题隐藏自身分隔线；LTR／RTL 沿逻辑 End 放置。未选中标签的悬停与按压分别取当前 header 状态，不把按压色固定为悬停色的比例；选中标签各指针状态保持 page。高对比度下选中标题补充主题轮廓。显式根 style 的背景覆盖同时用于选中标题和正文，保持两者衔接。

DocumentTabs 标题的选中及悬停前景为主题正文色，普通未选中为次要文字色，按压优先使用主题 tertiaryText；缺少描述时使用更弱的次要前景。高对比度下未选中标签的悬停／按压使用强调背景的配对文字色；减少透明度保持有效的实体文字色，禁用使用主题禁用文字色。标题与图标读取同一个实际 Press 状态，不复制交互状态或创建第二个输入目标。

## 60. ListView 与集合选择

`CollectionItem<T>(key, label, value, enabled=true)` 使用显式唯一 key；Position 不作为数据身份。`CollectionData<T>(items)` 在不可变数据边界建立 key 索引，提供 count、item(key) 与 indexOf(key)，不在每帧重新建立全量索引。`CollectionValue<T>(data, selected=[], mode=Single)` 把数据、选中 key 与选择模式合成一次快照；选中 key 必须唯一且存在，None 模式为空，Single 最多一个。已选中项变为禁用时可以保留展示，用户操作不新增禁用项。

`CollectionSelectionMode` 为 None／Single／Multiple／Extended。`CollectionState<T>(initial, binding=None)` 提供 value: Binding<CollectionValue<T>>、select(key, control=false, shift=false)、setSelected(key, selected)、clear()、selectAll()、configure(mode)、replaceData(data) 与 replace(value)。普通 Single 点击选中一个，Control 可取消当前项；Multiple 普通点击切换单项；Extended 普通点击替换，Control 切换，Shift 从最后接受的锚点连续选择，Control+Shift 合并范围。范围跳过禁用项，锚点随实际 key 保留；被拒绝的写入不改变锚点。模式调整和数据替换一次发布完整值，并保留仍存在的选中 key；不改变的操作不写 Binding。返回值表示请求产生了被采纳的变化。

`listView(state, configure: ListViewBuilder<T>.() -> Unit = {}): View` 与 ChildrenBuilder 同名成员共用实现。默认行高 40、视口高 320，提供宽高、overscan、ScrollState、VirtualListHandle、scrollbars=ScrollbarVisibility.Auto、字体／主题、禁用、局部 itemStyle／selectedStyle／InteractionStyles、itemFocus: OutlineStyle?=None、自定义 itemContent、选择指示和调用回调。itemFocus 默认沿主题取颜色与线宽，外扩为 0，使边缘项的完整外框留在项边界内；显式描述只覆盖项的焦点轮廓，不取消实际焦点或键盘资格；GridView 提供相同覆盖。默认内容使用 label，自定义内容收到当前 item 与 selected。复用 VirtualList 与原 ItemSource／ItemSemantics，仅构建视口、overscan 和输入会话需要的项；替换数据、选择、主题和布局方向保留原 key 的实例。

方向键、Home／End、PageUp／PageDown、Space、Control+A 沿当前数据和模式处理；Control 方向键只移动焦点，Shift 可扩展范围。点击可用行／卡片获取真实指针焦点，随后键盘继续操作该项；实际焦点沿原 VirtualListHandle 显露并准备目标，隐藏／禁用项不成为键盘目标。装饰性选择标记不提供第二个焦点环。Enter／双击调用当前可用项；可选 itemClickEnabled 允许单击调用。onSelectionChange 只报告实际采纳的选中 key，onItemInvoked 收到当前项。List／ListItem 的名称、选择模式、选中、禁用及未实现项的准备／显露沿现有集合语义。

自定义 itemContent 的按钮、编辑器和可选择文字保留原有输入处理；已经消费的事件不会再次触发行／卡片的选择或调用。用于选择项目的纯展示标题和说明使用 label，或 typography 的 selectable=false，使点击文字和点击留白都能选择同一个项目。Gallery 卡片按此配置，局部计数按钮继续独立操作，不先改变项目选择。

集合项的默认悬停、按压和选择填充沿主题 accent 的浅层色；较浅层采用其三分之二透明度。ListView 的悬停／选中用浅层、按压／选中悬停用较浅层、选中按压用浅层；GridView 的悬停用浅层、按压／选中／选中悬停用较浅层、选中按压用浅层。选中且禁用时使用浅层填充。网格选择边框为 2，悬停和按压分别采用主题 primary 的 90% 和 80% 透明度，禁用使用主题禁用色；列表的单选指示为 3×16 的圆头短条。高对比度与减少透明度保留主题提供的不透明状态色。局部 itemStyle、selectedStyle 和 InteractionStyles 按原顺序覆盖这些默认值。

禁用的选中网格边框和列表短条采用主题强调表面的禁用填充，不使用禁用文字色；局部选择样式仍可覆盖。颜色沿既有主题表面数据与有效偏好解析，保持高对比度与减少透明度的实体外观。

## 61. GridView 虚拟卡片网格

`gridView(state, configure: GridViewBuilder<T>.() -> Unit = {}): View` 复用 §60 的同一集合与选择模型，提供默认 160×128 项尺寸、8 间距、320 视口高度、宽高、overscan、ScrollState、字体／主题、局部样式、自定义内容和相同选择／调用回调。`GridViewHandle` 提供稳定的实际集合引用、focusItem(key) 和 scrollToItem(key)，未挂载或 key 不存在时返回 false。

网格按有限视口宽度计算至少一列，极窄边界限制实际项宽；RTL 镜像列位置。通过现有 LazyElement 直接按原 item key 准备卡片，只实现可见、overscan、活动输入及待聚焦项；不把卡片包进会随列数变化的行 key。宽度改变和重排仍保留同一个被实现的卡片实例，集合大小不决定一帧的实际构建数量。

左右／上下按当前列数导航，Home／End、PageUp／PageDown、Space、Control+A 与范围选择沿 §60；焦点和选择是两个明确动作。布局、显露、命中和语义使用同一份接受帧的网格坐标，未实现项沿原集合准备及 LazyFocus 显露。使用 List 集合及对应的行列描述，局部卡片样式在主题外观之后应用；测量和绘制不写业务选择或执行调用回调。
