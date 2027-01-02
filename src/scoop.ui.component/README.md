# scoop.ui.component

标准自绘组件库，建立在 scoop.ui 的状态、布局与生命周期上。提供基础布局、表单、导航、弹层、集合、数据展示和会话内容；所有组件通过 scoop.ui.style 的公共主题协议绘制，可在配套桌面与移动 GUI 目标上使用。

本页介绍组件的选择与组合，并展示真实 Gallery 外观。完整参数、类型和重载由生成的 package 与声明页提供。

0.2.6 让消息、标记、附件、执行步骤、代码块和问卷跟随当前主题的圆角、边框、排版与间距。问卷按主题的单选和复选标记尺寸绘制，选项与操作按钮共用对齐边缘。

0.2.5 统一了消息、标记、附件、执行步骤和问卷的间距与对齐。应用可通过 `codeBlock` 的 `renderCode` 接入自己的只读编辑器。[查看组合示例](#会话内容)。

0.2.4 修复了在 `cellSelect` 中切换选项时窗口可能停止响应的问题。更新字段的无障碍标签和说明时，按钮不会再引用已关闭的弹层。

0.2.3 在发布清单中显式声明 WebAssembly GC 目标。浏览器项目请从此版本开始使用新增的网页文件和选择器接口。

## 0.2.2 新增组件

在 [UI Gallery](https://registry.scoop-lang.org/artifacts/ui-gallery/index.html) 中可以按组件名搜索。新增 21 个示例页面，覆盖[表单、颜色和设置行](../../docs/ui/EXTRA-FIELDS.md)、[数据、导航与交互](../../docs/ui/EXTRA-DATA.md)以及[文件、会话和语音](../../docs/ui/EXTRA-CONVERSATION.md)。[HeroUI 对照表](../../docs/ui/HEROUI-COMPONENTS.md)列出对应入口和分工。

## 依赖与入门

以下示例创建一个原生窗口，向同一个 UI 根提供主题与字体，并用 State 驱动按钮计数。将以下配置写入 `Cone.toml`。

```toml
schema = 1

[cone]
group = "demo"
name = "component-counter"
version = "0.1.0"
kind = "executable"

[dependencies]
"scoop:scoop.graphics.text" = "0.2.0"
"scoop:scoop.window" = "0.2.0"
"scoop:scoop.ui" = "0.2.0"
"scoop:scoop.ui.style" = "0.2.0"
"scoop:scoop.ui.style.shadcn" = "0.2.0"
"scoop:scoop.ui.component" = "0.2.6"
```

在 `src/main.scoop` 中创建计数器组件。

```scoop
package demo

import scoop.graphics.text.FontCollection
import scoop.ui.*
import scoop.ui.component.*
import scoop.ui.style.*
import scoop.ui.style.shadcn.shadcnTheme
import scoop.window.*

class Counter(scope: ComponentScope) : Component(scope) {
    private val count = state(0)
    public override fun render(): View = button(f"Clicked ${count.value}", { count.value += 1 })
}

fun main() {
    FontCollection()
        .use { fonts ->
            val source = ThemeSource(shadcnTheme())
            handle(Context(source)) {
                UiHost { host, active, event ->
                    when (event) {
                        case Resumed -> {
                            val window = active.createWindow(windowAttributes { title = "Counter" })
                            host
                                .attach(
                                    window,
                                    { mount -> Counter(scope = mount) },
                                    fonts = Some(fonts)
                                )
                        }

                        case Window(_, WindowEvent.CloseRequested) -> active.requestExit()
                        else -> {}
                    }
                }
                    .use { host -> Application().run(host) }
            }
        }
}
```

## 状态、主题与生命周期

组件工厂同步构造 View 描述，configure 使用公开属性和真实成员 DSL。应用持有业务 State 和文字模型，Binding 连接实际值；setter 可以拒绝更新，组件不额外保存镜像。事件动作在执行时读取当前值，render 用于描述界面。

稳定 key 决定列表、标签、菜单和可选正文的连续身份。TextEditorState 保留草稿、选区和 IME，异步工作归应用 Job／scope 所有；图片、字体、painter 和原生借用在所属 scope 卸载时收尾。

ThemeSource 可整体切换 shadcn、macOS、Material、Fluent 或 Liquid Glass。风格与配色独立，RTL、文字比例、高对比度、减少透明度和减少动态沿根偏好解析，局部样式在相应层级覆盖。

弹层共用 Portal、焦点和输入边界。NonModal、FocusContained、Modal 的背景输入策略不同；关闭请求、veto、绑定更新和退出完成分别处理。实际系统菜单、窗框、文件面板、Taskbar／Dock 和托盘通过窗口库及独立桌面适配 Cone 接入。

## 组件索引

| 使用场景 | 组件 |
| --- | --- |
| 操作与状态 | Button、Badge、Spinner、Progress、Skeleton、Checkbox、Switch、Toggle、Radio Group、Toggle Group |
| 表单与编辑 | Input、Textarea、NumberBox、TimePicker、ColorPicker、Input OTP、Input Group、Label、Field、Slider、Calendar、Date Picker、Questionnaire |
| 内容与布局 | Card、Alert、Empty、Separator、Aspect Ratio、Avatar、Typography、Kbd、Button Group、Item、GIF / Sprite、Direction、Scroll Area、Collapsible、Accordion、Resizable、Carousel |
| 导航与工作区 | Tabs、DocumentTabs、Breadcrumb、Pagination、Navigation Menu、Sidebar、CommandBar、Command、Combobox、Select |
| 弹层与菜单 | Popover、Tooltip、Hover Card、Dialog、Alert Dialog、Sheet、Drawer、Dropdown Menu、Context Menu、Menubar、Toast |
| 集合与数据 | ListView、GridView、Table、Data Table、Tree、Chart |
| 会话内容 | Message Scroller、Bubble、Message、Marker、Attachment、Trace |

基础容器还包括 row、column、flex、wrap、grid、absolute、frame 等；可与下列组件自由组合。imageView、svgView、icon 与帧序列内容使用同一资源和布局合同。大集合可使用 VirtualList／VirtualGrid，按稳定 key 实现可见项、保留阅读锚点并按需聚焦。

## 外观与选项

以下截图来自 macOS 上实际运行的组件 Gallery，使用固定示例数据。默认展示 shadcn、明亮模式、LTR 和正常文字比例；常规图片裁去目录与窗口装饰；弹层图片保留窗口上下文，以展示锚点、遮罩与停靠边。额外图片注明改变的选项。静态截图表示某个呈现时刻，动画和完整交互可在 Gallery 中运行。

### 操作与状态

#### Button

入口：`button`。普通、Outline、Secondary、Ghost、Destructive 和 Link 动作。文字、图标和自定义正文共用 Press；正常、invalid、disabled 和焦点提示分别配置。

![Button 的实际外观](docs/images/button.png)

同一组按钮在五套主题中的外观，按名称标明风格。

![Button 选项：同一组按钮在五套主题中的外观，按名称标明风格。](docs/images/theme-comparison.png)

深色模式保留相同的语义变体和交互状态。

![Button 选项：深色模式保留相同的语义变体和交互状态。](docs/images/button-dark.png)

#### Badge

入口：`badge`。状态标记及可选的独立动作，支持语义变体和自定义正文；装饰性标记与动作标记按实际用途选择。

![Badge 的实际外观](docs/images/badge.png)

#### Spinner

入口：`spinner`。加载指示器，支持尺寸、颜色和动态偏好。离屏、隐藏或卸载时停止无用帧需求。

![Spinner 的实际外观](docs/images/spinner.png)

#### Progress

入口：`progress`。确定值和未知进度，支持自定义范围及文字。未知值的动画与减少动态配置共同处理。

![Progress 的实际外观](docs/images/progress.png)

确定进度为 60%；未知进度使用不同的呈现方式。

![Progress 选项：确定进度为 60%；未知进度使用不同的呈现方式。](docs/images/progress-determinate.png)

#### Skeleton

入口：`skeleton`。等待内容的占位骨架。显示真实内容时可保留其局部状态，动画按可见性与动态偏好运行。

![Skeleton 的实际外观](docs/images/skeleton.png)

关闭 loading 后显示真实 Card，局部状态继续保留。

![Skeleton 选项：关闭 loading 后显示真实 Card，局部状态继续保留。](docs/images/skeleton-loaded.png)

#### Checkbox

入口：`checkbox`。Boolean 或 Checked／Unchecked／Mixed 绑定。半选激活后变为 Checked；可通过派生 Binding 组合三态全选框。

![Checkbox 的实际外观](docs/images/checkbox.png)

#### Switch

入口：`switchControl`。两种尺寸的 Boolean 开关。标签、指针和 Space 读写同一绑定，RTL 反转滑块的逻辑方向。

![Switch 的实际外观](docs/images/switch.png)

#### Toggle

入口：`toggle`。文字或图标切换动作，支持 Default／Outline 和多种尺寸。临时按压与已选 pressed 状态分别呈现。

![Toggle 的实际外观](docs/images/toggle.png)

#### Radio Group

入口：`radioGroup`。类型化单选，可空值、禁用项、横纵排列和自定义选项卡片。方向键与 Space／Enter 按组导航和选择。

![Radio Group 的实际外观](docs/images/radio-group.png)

#### Toggle Group

入口：`toggleGroup`。可清空单选或多选，支持连边／间距、尺寸、横纵与 keyed 重排。方向键移动焦点，激活才提交值。

![Toggle Group 的实际外观](docs/images/toggle-group.png)

### 表单与编辑

#### Input

入口：`input`。单行编辑、密码显隐、只读、disabled、invalid 和显式编辑策略。TextEditorState 保存草稿、选区、撤销及输入法组合。

![Input 的实际外观](docs/images/input.png)

#### Textarea

入口：`textarea`。多行文本，支持换行策略、横纵滚动、Tab 插入或导航、提交快捷键和只读复制。

![Textarea 的实际外观](docs/images/textarea.png)

#### NumberBox

入口：`numberBox`。数字草稿与业务数值分开处理，Enter 提交，方向键及 spin button 按步长修改。支持可空值、边界、只读和拒绝 setter。

![NumberBox 的实际外观](docs/images/number-box.png)

#### TimePicker

入口：`timePicker`。民用时间选择，支持 12／24 小时、秒、分钟步长及可编辑草稿。确认提交一次，取消保留原值。

![TimePicker 的实际外观](docs/images/time-picker.png)

#### ColorPicker

入口：`colorPicker`。色谱、色相、透明度和 RGB／HSV／Hex 编辑。透明度棋盘与实际颜色一起显示，拖动和确认沿同一绑定。

![ColorPicker 的实际外观](docs/images/color-picker.png)

#### Input OTP

入口：`inputOtp`。把同一文字模型中的 grapheme 放入显式分组槽。支持数字、字母数字、自定义策略、只读和单槽错误。

![Input OTP 的实际外观](docs/images/input-otp.png)

#### Input Group

入口：`inputGroup`。输入与 addon 的共享外框，支持四个位置、文字、图标、Kbd、Spinner、按钮及多行内容。

![Input Group 的实际外观](docs/images/input-group.png)

#### Label

入口：`fieldLabel`。标签关联到真实编辑器或选择控件，点击聚焦或激活同一个目标，不另建一份输入状态。

![Label 的实际外观](docs/images/label.png)

#### Field

入口：`field`、`fieldSet`、`fieldGroup`。组合标签、说明、错误和输入目标，支持横向、纵向及响应式布局。业务校验和 Save 行为由应用提供。

![Field 的实际外观](docs/images/field.png)

#### Slider

入口：`slider`、`RangeSpec`。单个或多个有序 thumb，连续或离散范围、minimumGap、横纵、RTL 和反向。提交与取消有独立回调。

![Slider 的实际外观](docs/images/slider.png)

reversed 改变数值增大的方向，多个 thumb 与范围规则保持一致。

![Slider 选项：reversed 改变数值增大的方向，多个 thumb 与范围规则保持一致。](docs/images/slider-reversed.png)

#### Calendar

入口：`calendar`。单选、多选和范围，支持 locale、禁用日期、多月、周号及自定义 CalendarPageSource。参考日期由应用明确提供。

![Calendar 的实际外观](docs/images/calendar.png)

#### Date Picker

入口：`datePicker`、`dateRangePicker`。日历与日期草稿组合，支持严格 ISO、自定义 parser、范围预设和独立时间输入。解析错误保留原文。

![Date Picker 的实际外观](docs/images/date-picker.png)

范围选择组合双月日历和 7／30 日预设，接受第二个端点后提交范围。

![Date Picker 选项示例](docs/images/date-picker-range.png)

#### Questionnaire

入口：`questionnaire`、`QuestionnaireState`。单选、多选、文字、条件题、显式 Skip、校验回跳及快照恢复。应用持有草稿并负责异步提交。

![Questionnaire 的实际外观](docs/images/questionnaire.png)

### 内容与布局

#### Card

入口：`card`。可选 header、description、content、action 和 footer，支持默认／紧凑尺寸。宽度与可选区域更新保留内部编辑状态。

![Card 的实际外观](docs/images/card.png)

紧凑尺寸使用较小的内边距和文字层级。

![Card 选项：紧凑尺寸使用较小的内边距和文字层级。](docs/images/card-compact.png)

窄宽布局重排 header、正文与操作，保留原内容状态。

![Card 选项：窄宽布局重排 header、正文与操作，保留原内容状态。](docs/images/card-narrow.png)

#### Alert

入口：`alert`。带语义状态的消息块，包含图标、正文和独立动作；错误外观不替应用决定业务错误处理。

![Alert 的实际外观](docs/images/alert.png)

#### Empty

入口：`emptyState`。空状态内容，组合标题、说明、媒体和实际操作。支持自然媒体与图标底板。

![Empty 的实际外观](docs/images/empty.png)

#### Separator

入口：`separator`。横向或纵向分隔线，可跟随容器尺寸并参与逻辑方向的组合。

![Separator 的实际外观](docs/images/separator.png)

#### Aspect Ratio

入口：`aspectRatio`。固定内容比例，配合图像 Cover／Contain 选择裁切或留白。截图使用同一图像展示两种行为。

![Aspect Ratio 的实际外观](docs/images/aspect-ratio.png)

#### Avatar

入口：`avatar`、`avatarGroup`。头像、fallback、加载／失败状态、角标、分组和数量，支持多种尺寸。

![Avatar 的实际外观](docs/images/avatar.png)

#### Typography

入口：`typography`、`styledText`。文字角色、列表、表格、中英混排和行内 code；可选正文及行内动作沿文字模型处理。

![Typography 的实际外观](docs/images/typography.png)

#### Kbd

入口：`kbd`、`kbdGroup`。平台风格的按键帽和按键组。显示提示与实际 ShortcutScope 注册分别由调用方组合。

![Kbd 的实际外观](docs/images/kbd.png)

#### Button Group

入口：`buttonGroup`。横纵按钮组、split action、文本前缀与 Input、嵌套组。接缝沿逻辑方向更新。

![Button Group 的实际外观](docs/images/button-group.png)

#### Item

入口：`item`、`itemGroup`、`itemSeparator`。灵活的内容行，支持图标／头像／图像、header／footer、内部动作与整行动作。宽度变化时操作可换行。

![Item 的实际外观](docs/images/item.png)

#### GIF / Sprite

入口：`animatedImageView`、`FrameSequence`。基础 UI 的帧序列视图播放 GIF 与精灵帧，支持暂停、单帧观察和图集。每个视图独立计时，离屏或卸载时收尾。

![GIF / Sprite 的实际外观](docs/images/gif-sprite.png)

#### Direction

入口：`direction`。为子树设置 LTR／RTL，逻辑边框、排列和键盘导航继承方向。代码输入等内容可局部覆盖。

![Direction 的实际外观](docs/images/direction.png)

根 RTL 反转逻辑排列和 Start 边框，局部代码输入继续为 LTR。

![Direction 选项：根 RTL 反转逻辑排列和 Start 边框，局部代码输入继续为 LTR。](docs/images/direction-rtl.png)

#### Scroll Area

入口：`scrollArea`。垂直、水平、双轴及嵌套视口，支持滚动条策略、键盘翻页和显露目标。残量交给父容器或明确截断。

![Scroll Area 的实际外观](docs/images/scroll-area.png)

#### Collapsible

入口：`collapsible`。受控展开，Dispose 或 KeepMounted 决定隐藏正文的生命周期；可保留局部草稿、计数和实例。

![Collapsible 的实际外观](docs/images/collapsible.png)

#### Accordion

入口：`accordion`。单项或多项展开，支持禁止全关、Default／Card、禁用与 keyed 重排。

![Accordion 的实际外观](docs/images/accordion.png)

#### Resizable

入口：`resizable`、`ResizableSize`。比例与折叠状态受控的相邻面板，支持最小／最大尺寸、键盘／拖动把手、横纵和嵌套。

![Resizable 的实际外观](docs/images/resizable.png)

#### Carousel

入口：`carousel`。横纵轮播、单项／多项、loop 与自动播放。悬浮、焦点、拖动、触点及窗口不可呈现时暂停计时。

![Carousel 的实际外观](docs/images/carousel.png)

### 导航与工作区

#### Tabs

入口：`tabs`。Default／Line 标签页，Auto 或 Manual 激活、横纵与正文保留策略。稳定 key 和外部编辑状态支持重排。

![Tabs 的实际外观](docs/images/tabs.png)

竖向标签沿主轴排列，正文与稳定 key 保留。

![Tabs 选项：竖向标签沿主轴排列，正文与稳定 key 保留。](docs/images/tabs-vertical.png)

#### DocumentTabs

入口：`documentTabs`。可新增、关闭和拖动排序的文档标签，保留各文档内容与草稿，支持 disabled 和拒绝更新。

![DocumentTabs 的实际外观](docs/images/document-tabs.png)

#### Breadcrumb

入口：`breadcrumb`。路径链接、当前项、省略号、分隔符和窄宽换行。实际导航动作由应用提供。

![Breadcrumb 的实际外观](docs/images/breadcrumb.png)

#### Pagination

入口：`pagination`、`paginationItems`。以 Long 页码驱动业务内容，支持自动范围、显式页码、compact 和本地化文字。

![Pagination 的实际外观](docs/images/pagination.png)

#### Navigation Menu

入口：`navigationMenu`。一级链接与普通内容面板，支持入口或列表锚点、横纵、延迟悬浮、跨间隙移动和 RTL。

![Navigation Menu 的实际外观](docs/images/navigation-menu.png)

#### Sidebar

入口：`sidebar`。Sidebar／Floating／Inset、Offcanvas／Icon／None、逻辑侧、rail 与作用域快捷键。窄布局使用 Drawer。

![Sidebar 的实际外观](docs/images/sidebar.png)

#### CommandBar

入口：`commandBar`。自适应工具栏，命令保留顺序和自身状态，不足宽度时移动到 More 菜单。

![CommandBar 的实际外观](docs/images/command-bar.png)

#### Command

入口：`command`、`CommandSource`。真实编辑器驱动的命令搜索，支持模糊评分、调用方结果、自定义评分、分组和虚拟候选。

![Command 的实际外观](docs/images/command.png)

#### Combobox

入口：`combobox`、`ChoiceSource`。单选或多选、搜索、分组、chips、自定义项与外部结果。选择与 query 独立，IME preedit 不参加筛选。

![Combobox 的实际外观](docs/images/combobox.png)

#### Select

入口：`select`。类型化候选选择，支持分组、placeholder、未知值、尺寸、长列表与自定义正文。

![Select 的实际外观](docs/images/select.png)

### 弹层与菜单

#### Popover

入口：`popover`。锚点弹层，支持 NonModal／FocusContained／Modal、位置与对齐、箭头、嵌套、关闭 veto 和绑定拒绝。

![Popover 的实际外观](docs/images/popover.png)

启用箭头后，弹层表面明确指向锚点，位置仍遵循翻转与对齐规则。

![Popover 选项示例](docs/images/popover-arrow.png)

#### Tooltip

入口：`tooltip`。保留原控件动作的提示，支持延迟、禁用控件提示、四向箭头和长文换行。

![Tooltip 的实际外观](docs/images/tooltip.png)

#### Hover Card

入口：`hoverCard`。悬浮预览可包含可选文字、真实动作和嵌套 Popover，跨入口与面板移动沿同一生命周期处理。

![Hover Card 的实际外观](docs/images/hover-card.png)

#### Dialog

入口：`dialog`。模态编辑对话框，支持固定操作区、滚动正文、嵌套焦点恢复、可选关闭按钮和业务 veto。

![Dialog 的实际外观](docs/images/dialog.png)

#### Alert Dialog

入口：`alertDialog`。确认对话框，默认聚焦取消，支持媒体和小尺寸。确认动作由应用决定何时关闭或显示等待。

![Alert Dialog 的实际外观](docs/images/alert-dialog.png)

#### Sheet

入口：`sheet`。四边侧板，逻辑 Start／End 随 RTL 变化，支持滚动正文、固定 header／footer 和可调主轴尺寸。

![Sheet 的实际外观](docs/images/sheet.png)

`SheetSide.Start` 在 LTR 中从左侧展开；逻辑侧随 RTL 改变。

![Sheet 选项示例](docs/images/sheet-start.png)

#### Drawer

入口：`drawer`。可拖动的四边抽屉，支持垂直吸附、只拖把手、嵌套、模态策略和取消回弹。

![Drawer 的实际外观](docs/images/drawer.png)

启用 snap points 后可通过把手或 Height 按钮切换吸附高度。

![Drawer 选项示例](docs/images/drawer-snaps.png)

#### Dropdown Menu

入口：`dropdownMenu`、`menu`。动作、勾选、类型化单选和子菜单，支持外部锚点、长菜单滚动及关闭策略。

![Dropdown Menu 的实际外观](docs/images/dropdown-menu.png)

#### Context Menu

入口：`contextMenu`。包装原内容，右键、Shift+F10 或 Touch／Pen 长按进入菜单，正文的普通动作保持独立。

![Context Menu 的实际外观](docs/images/context-menu.png)

#### Menubar

入口：`menubar`。横向菜单入口，支持 hover／方向键切换、子菜单导航、Tab 退出和共享业务勾选。

![Menubar 的实际外观](docs/images/menubar.png)

#### Toast

入口：`ToastState`、`toaster`。窗口内通知，支持语义类型、位置、队列、堆叠、动作和原位更新。异步 Job 由应用管理。

![Toast 的实际外观](docs/images/toast.png)

### 集合与数据

#### ListView

入口：`listView`。可选择列表，支持键盘导航、范围与全选、过滤、外部选择和稳定项状态。

![ListView 的实际外观](docs/images/list-view.png)

#### GridView

入口：`gridView`。按可用宽度排布的卡片集合，沿稳定 key 保留选择和独立项动作。

![GridView 的实际外观](docs/images/grid-view.png)

#### Table

入口：`table`。有限数据的表格，共享列宽、header／footer 和独立单元格动作。

![Table 的实际外观](docs/images/table.png)

#### Data Table

入口：`dataTable`。排序、筛选、分页、选择、列显隐／拖宽和虚拟滚动。调用方结果页与行模型显式提供。

![Data Table 的实际外观](docs/images/data-table.png)

#### Tree

入口：`tree`、`TreeState`。单列／多列树，支持祖先吸顶、级联勾选、过滤、高亮、连接线、可变行高、异步加载和移动。

![Tree 的实际外观](docs/images/tree.png)

#### Chart

入口：`chart`。折线、面积、柱、圆饼／环、雷达与径向图，支持图例、坐标、tooltip 和实际数据更新。

![Chart 的实际外观](docs/images/chart.png)

### 会话内容

打开 [UI Gallery](https://registry.scoop-lang.org/artifacts/ui-gallery/index.html) 的 **Conversation app**，可以展开文件读取记录、复制示例代码、回答问卷和发送消息。组件组合与代码渲染接口见[会话指南](../../docs/ui/EXTRA-CONVERSATION.md#组合一轮对话)。

![同一轮对话中的消息、执行步骤、Markdown 回复、代码和附件](docs/images/conversation.png)

选择 **Fluent**，再点 **Answer questions**，即可比较问卷卡片、选项、按钮和输入框的外观。切换主题会保留已选答案。

![Fluent 主题下的问卷和输入框](docs/images/conversation-fluent.png)

#### Message Scroller

入口：`messageScroller`。保留阅读锚点的消息视口，支持历史插入、流式更新、延迟图片和保存／恢复位置；末端跟随由策略控制。

从 0.2.1 起可以给跳转按钮指定本地化文字。按钮沿用视口的显示条件，到达目标后自动隐藏。省略文字时使用原有英文文案。

```scoop
messageScroller(source, reading) {
    controls = Some(row {
        messageScrollButton(reading, "回到开头", MessageScrollDirection.Start)
        messageScrollButton(reading, "回到最新")
    })
}
```

![Message Scroller 的实际外观](docs/images/message-scroller.png)

#### Bubble

入口：`bubble`。会话气泡的语义变体与自定义正文，支持对齐、宽度及反应区。

![Bubble 的实际外观](docs/images/bubble.png)

#### Message

入口：`message`。头像、正文、附件、动作和页脚的消息组合，可保留独立文字草稿。

![Message 的实际外观](docs/images/message.png)

#### Marker

入口：`marker`。会话分界与状态说明，支持文本、图标和自定义内容。

![Marker 的实际外观](docs/images/marker.png)

#### Attachment

入口：`attachment`、`attachmentGroup`。文件和媒体附件的状态、尺寸、方向与可滚动组，动作和失败重试由应用提供。

![Attachment 的实际外观](docs/images/attachment.png)

#### Trace

入口：`trace`。过程与来源条目，支持嵌套、受控展开、等待／失败、链接和独立正文操作。

![Trace 的实际外观](docs/images/trace.png)

## 可运行示例

在配套工具链中，从仓库根目录启动全部组件 Gallery：

```sh
scoop run src/scoop.ui.component --example shadcn --release
```

Gallery 可切换 Style、Light／Dark、RTL 和动态偏好。每页包含真实编辑、选择、动作与相应选项；组合应用展示多个组件如何共享业务状态。桌面、iOS 和 HMOS 的完整运行方式见示例说明。

| 示例 | 说明 |
| --- | --- |
| [组件 Gallery](examples/shadcn/README.md) | 所有组件、五套主题以及 Settings／Workspace／Data／Conversation 应用 |
| [主题展示](examples/themes/README.md) | 公共绘图部件、配色、控件和效果的组合 |
| [状态组合](examples/state/README.md) | 外部业务 State、局部状态与事件 |
| [无障碍](examples/accessibility/README.md) | 文本、焦点与语义内容 |
| [直接触摸](examples/touch-input/README.md) | Touch／Pen、拖动、滚动和取消 |
| [玻璃效果](examples/glass/README.md) | 背景模糊、材质与折射 |
| [下载与后台工作](examples/download/README.md) | UI owner、异步 HTTP、线程进度和退出收尾 |
| [原生桌面](examples/native-desktop/README.md) | 原生菜单、Taskbar／Dock、通知与托盘 |

## 规范与相关 Cone

- [组件规范](../../docs/specs/SCOOP-UI-COMPONENT-SPEC.md)
- [主题规范](../../docs/specs/SCOOP-UI-THEME-SPEC.md)
- [UI 基础层](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui/README.md)
- [公共主题与样式](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.style/README.md)
- [原生桌面适配](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.component.desktop/README.md)
- [原生托盘组件](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.component.tray/README.md)
