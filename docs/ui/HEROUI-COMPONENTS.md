# HeroUI 与 Scoop UI 组件差异清单

## 0.2.2 的新增入口

以 [HeroUI React 免费版](https://heroui.com/en/docs/react/components)和 [HeroUI Pro](https://heroui.pro/docs/react/components) 的公开目录和示例为参照，按用途补充 18 项免费版和 46 项 Pro 对应能力。Scoop 控件沿用现有主题、事件和状态接口。各平台独有能力、外部服务和数据由宿主接入。这里按组件用途对照，未承诺同名 API、每个变体和像素逐一相同。

[UI Gallery](https://registry.scoop-lang.org/artifacts/ui-gallery/index.html) 新增 21 个页面。搜索原组件名也能找到对应页面。Native 独有项留待后续。

| 分组 | 新增或独立公开的入口 | 例子 |
| --- | --- | --- |
| 表单和选择 | `form`、`searchField`、`closeButton`、`checkboxGroup`、`checkboxButtonGroup`、`tagGroup`、`dateField`、`timeField` | [表单和字段](EXTRA-FIELDS.md) |
| 颜色、状态和表面 | `colorArea`、`colorField`、`colorSlider`、`colorSwatch`、`colorSwatchPicker`、`meter`、`progressCircle`、`scrollShadow`、`surface`、`badgeAnchor`、`link` | [控件示例](../../src/scoop.ui.component/examples/shadcn/src/extra_fields.scoop) |
| 设置行与行内选择 | `cellColorPicker`、`cellSelect`、`cellSlider`、`cellSwitch`、`inlineSelect` | [设置控件](EXTRA-FIELDS.md) |
| 数据与导航 | `numberValue`、`trendChip`、`kpi`、`kpiGroup`、`widget`、`stepper`、`timeline`、`rating`、`agenda`、`kanban`、`geoMap`、`dataGrid`、`appLayout`、`navbar`、`actionBar`、`floatingToc` | [数据组件](EXTRA-DATA.md) |
| 反馈和表情 | `holoCard`、`pressableFeedback`、`emojiPicker`、`emojiReactionButton` | [交互示例](../../src/scoop.ui.component/examples/shadcn/src/extra_data.scoop) |
| 文件和浏览器 | `dropZone`、`nativeSelect` | [文件选择](EXTRA-CONVERSATION.md#文件选择) |
| 会话、任务和代码 | `chatListView`、`chatLoader`、`chatMessageActions`、`chatSource`、`chatTool`、`codeBlock`、`agentProgress`、`approvalCard`、`promptInput`、`promptSuggestion`、`modelSelector`、`reasoning`、`textShimmer` | [会话示例](../../src/scoop.ui.component/examples/shadcn/src/extra_chat.scoop) |
| 语音 | `audioPlayer`、`waveform`、`micSelector`、`speechInput`、`voiceVisualizer` | [录音与回放](EXTRA-CONVERSATION.md#语音与播放) |

`geoMap` 的底图由调用方提供。`nativeSelect` 的原生 HTML 选择框仅在 Web 启用。`speechInput` 提供录音及识别任务的交互状态，识别服务由应用选择。桌面和 Web Gallery 使用 `scoop.audio` 0.2.1 录制和回放本地 PCM。

## 0.2.1 基线

以下表格保留实现前的调研结果，供追溯原有缺口与可复用的实现。表中的“缺少”和“部分覆盖”均指 0.2.1。

| 对照范围 | 缺少 | 部分覆盖 | 已覆盖 | 合计 |
| --- | ---: | ---: | ---: | ---: |
| React 免费版 | 7 | 11 | 55 | 73 |
| React Pro | 16 | 30 | 29 | 75 |
| Native 免费版独有名称 | 0 | 2 | 5 | 7 |
| Native Pro 独有名称 | 14 | 4 | 2 | 20 |

依据 [HeroUI React v3.2.9 组件目录](https://heroui.com/en/docs/react/components)和 [HeroUI Native 组件目录](https://heroui.com/en/docs/native/components)，对照本仓库 `4ab69ab` 的 [scoop.ui.component 0.2.1](../../src/scoop.ui.component/README.md)、[组件规范](../specs/SCOOP-UI-COMPONENT-SPEC.md)、[UI 基础层](../../src/scoop.ui/README.md)和 [Markdown 控件](../../src/scoop.ui.markdown/README.md)。按主要用途判断，每个目录条目计一项。此次只核对文档和源码，未逐项运行交互测试。点击缺少或部分覆盖的组件名可查看官方说明。

- **缺少**表示没有可直接承担主要用途的控件。例如有底层拖放事件，仍缺少可筛选和预览文件的上传区。
- **部分覆盖**表示相关交互已内置在其他控件中，或可用现成控件组合，仍缺独立入口或关键行为。
- **已覆盖**表示公开接口可以承担主要用途。不同名称、外观变体及多个用途共用一个入口均可计入。

## 0.2.1 的 React 免费版对照

### 缺少的 7 项

| HeroUI | 用途 | Scoop UI 现状 |
| --- | --- | --- |
| [CheckboxGroup](https://heroui.com/en/docs/react/components/checkbox-group) | 复选框组 | [checkbox](../../src/scoop.ui.component/src/checkbox.scoop) 支持三态，[fieldSet](../../src/scoop.ui.component/src/field/group.scoop) 支持分组。缺少统一管理选中值集合、整组禁用和必填校验的复选框组。 |
| [Form](https://heroui.com/en/docs/react/components/form) | 表单提交与校验 | [field](../../src/scoop.ui.component/src/field/component.scoop) 能显示错误，提交、重置和按字段分发服务端错误由应用处理。[questionnaire](../../src/scoop.ui.component/src/questionnaire/state.scoop) 的校验只覆盖问卷。 |
| [TagGroup](https://heroui.com/en/docs/react/components/tag-group) | 可选择、删除的标签组 | [多选 combobox](../../src/scoop.ui.component/src/combobox/input.scoop) 能移除已选项。缺少可脱离输入框使用、支持逐项聚焦、选择和删除的标签集合。 |
| [Meter](https://heroui.com/en/docs/react/components/meter) | 有界数值计量，如存储占用 | [progress](../../src/scoop.ui.component/src/content/progress.scoop) 可画比例条，向辅助技术声明的是任务进度。缺少独立的计量语义。 |
| [ProgressCircle](https://heroui.com/en/docs/react/components/progress-circle) | 圆环进度 | [progress](../../src/scoop.ui.component/src/content/progress_ink.scoop) 画直线进度条，[spinner](../../src/scoop.ui.component/src/actions/spinner.scoop) 显示忙碌状态。缺少能按具体数值填充的进度环。 |
| [ColorSwatchPicker](https://heroui.com/en/docs/react/components/color-swatch-picker) | 预设色板单选 | [colorPicker](../../src/scoop.ui.component/src/color_picker/component.scoop) 支持自由调色，缺少可在一组预设色块间移动焦点并选择的控件。 |
| [ScrollShadow](https://heroui.com/en/docs/react/components/scroll-shadow) | 用边缘渐隐提示仍有内容可滚动 | [ScrollState](../../src/scoop.ui/src/scroll/state.scoop) 能提供偏移量和滚动上限。现有[悬停阴影](../../src/scoop.ui.component/src/scroll/behavior.scoop)只作用于滚动条，内容边缘没有自动提示。 |

### 部分覆盖的 11 项

| HeroUI | 可复用的实现 | 还缺什么 |
| --- | --- | --- |
| [CloseButton](https://heroui.com/en/docs/react/components/close-button) | [弹层的关闭按钮](../../src/scoop.ui.component/src/overlays/modal.scoop)、[Toast](../../src/scoop.ui.component/src/toast/content.scoop) | 可在任意位置复用的关闭按钮。 |
| [SearchField](https://heroui.com/en/docs/react/components/search-field) | [inputGroup 搜索示例](../../src/scoop.ui.component/examples/shadcn/src/input_group.scoop) | 统一提供搜索图标、清空、提交行为的搜索框。 |
| [DateField](https://heroui.com/en/docs/react/components/date-field)、[TimeField](https://heroui.com/en/docs/react/components/time-field) | [datePicker 的文本草稿](../../src/scoop.ui.component/src/date_picker/values.scoop)、[可编辑的 timePicker](../../src/scoop.ui.component/src/time_picker/component.scoop) | 独立的分段输入框，支持分别聚焦、编辑年月日或时分秒。 |
| [Link](https://heroui.com/en/docs/react/components/link) | [navigationMenuLink](../../src/scoop.ui.component/src/navigation_menu/link.scoop) 有链接语义，`ButtonVariant.Link` 有链接外观 | 通用超链接入口。现有导航目标由回调处理。 |
| [Surface](https://heroui.com/en/docs/react/components/surface) | [frame](../../src/scoop.ui.component/src/layout/frame.scoop)、[主题表面样式](../../src/scoop.ui.style/src/theme/surface_builders.scoop) | 可为子内容提供统一表面层级和样式上下文的容器。 |
| [Badge](https://heroui.com/en/docs/react/components/badge) | [avatar 的角标](../../src/scoop.ui.component/src/content/avatar.scoop)、[badge](../../src/scoop.ui.component/src/actions/badge.scoop) | 可锚定任意元素的数字或圆点角标。现有独立 `badge` 更接近 HeroUI 的 `Chip`。 |
| [ColorArea](https://heroui.com/en/docs/react/components/color-area)、[ColorField](https://heroui.com/en/docs/react/components/color-field)、[ColorSlider](https://heroui.com/en/docs/react/components/color-slider)、[ColorSwatch](https://heroui.com/en/docs/react/components/color-swatch) | [colorPicker 内部实现](../../src/scoop.ui.component/src/color_picker/component.scoop)已有二维色谱、Hex 输入、色相与透明度滑块及颜色预览 | 可单独使用的二维选色区、颜色输入框、通道滑块和色块。 |

## 0.2.1 的 React Pro 对照

### 缺少的 16 项

| HeroUI | 缺少的主要功能 | 本仓库可复用的部分 |
| --- | --- | --- |
| [DropZone](https://heroui.pro/docs/react/components/drop-zone) | 文件拖入、类型和大小限制、文件预览 | [dropTarget](../../src/scoop.ui/src/interaction/native_drop.scoop) 接收拖放，[attachmentGroup](../../src/scoop.ui.component/src/conversation/attachment_group.scoop) 展示附件。 |
| [NativeSelect](https://heroui.pro/docs/react/components/native-select) | 封装浏览器原生 HTML 选择框 | Web 专属差异。Scoop 的 [select](../../src/scoop.ui.component/src/select/component.scoop) 在画布内自绘。 |
| [Stepper](https://heroui.pro/docs/react/components/stepper) | 横向或纵向展示有序步骤、当前步骤与完成状态 | [questionnaire](../../src/scoop.ui.component/src/questionnaire/questionnaire.scoop) 只显示问卷进度。数值加减由 `numberBox` 提供。 |
| [EmojiPicker](https://heroui.pro/docs/react/components/emoji-picker) | 表情搜索、分类、肤色及最近使用记录 | [gridView](../../src/scoop.ui.component/src/grid_view) 可承载候选项。 |
| [NumberValue](https://heroui.pro/docs/react/components/number-value) | 按地区格式化货币、百分比和缩写数值的展示控件 | [numberBox](../../src/scoop.ui.component/src/number_box) 面向数值编辑。 |
| [Rating](https://heroui.pro/docs/react/components/rating) | 交互式星级评分和只读小数评分 | 可复用图标和按钮。 |
| [Agenda](https://heroui.pro/docs/react/components/agenda) | 日、周、月日程视图和事件拖动 | [calendar](../../src/scoop.ui.component/src/calendar) 支持日期选择和自定义日期内容。 |
| [HoloCard](https://heroui.pro/docs/react/components/holo-card) | 跟随指针倾斜并改变反光纹理的卡片 | [card](../../src/scoop.ui.component/src/content/card.scoop) 提供内容布局。 |
| [Kanban](https://heroui.pro/docs/react/components/kanban) | 看板分列、卡片跨列移动和键盘操作 | [拖放接口](../specs/SCOOP-UI-DRAG-DROP-SPEC.md)提供底层交互。 |
| [Map](https://heroui.pro/docs/react/components/map) | 交互地图、标记、路线、聚合与弹窗 | 本仓库未找到地图控件。 |
| [Timeline](https://heroui.pro/docs/react/components/timeline) | 带时间节点和连线的事件记录、里程碑 | [trace](../../src/scoop.ui.component/src/conversation/trace.scoop) 面向过程状态和展开详情。 |
| [AudioPlayer](https://heroui.pro/docs/react/components/audio-player)、[Waveform](https://heroui.pro/docs/react/components/waveform) | 语音播放、实时或录制波形、拖动定位 | [slider](../../src/scoop.ui.component/src/slider) 可用于进度控制，缺少波形与播放联动。 |
| [MicSelector](https://heroui.pro/docs/react/components/mic-selector)、[SpeechInput](https://heroui.pro/docs/react/components/speech-input)、[VoiceVisualizer](https://heroui.pro/docs/react/components/voice-visualizer) | 麦克风选择与电平、听写录音与转写回调、语音会话状态可视化 | 本仓库未找到对应的语音控件。 |

### 部分覆盖的 30 项

| 场景 | HeroUI | 已有能力与缺口 |
| --- | --- | --- |
| 设置项 | [CellColorPicker](https://heroui.pro/docs/react/components/cell-color-picker)、[CellSelect](https://heroui.pro/docs/react/components/cell-select)、[CellSlider](https://heroui.pro/docs/react/components/cell-slider)、[CellSwitch](https://heroui.pro/docs/react/components/cell-switch) | [field](../../src/scoop.ui.component/src/field/component.scoop) 或 `item` 可搭配调色、选择、滑块和开关。缺少成套设置行，颜色行另缺预设色板。 |
| 选择 | [CheckboxButtonGroup](https://heroui.pro/docs/react/components/checkbox-button-group)、[InlineSelect](https://heroui.pro/docs/react/components/inline-select) | [toggleGroup](../../src/scoop.ui.component/src/builders/choice_groups.scoop) 有多选，`select` 可用 [inlineView](../../src/scoop.ui/src/text/inline_builder.scoop) 嵌入。卡片式勾选和行内紧凑样式需另配。 |
| 导航与布局 | [AppLayout](https://heroui.pro/docs/react/components/app-layout)、[Navbar](https://heroui.pro/docs/react/components/navbar)、[ActionBar](https://heroui.pro/docs/react/components/action-bar) | [sidebar](../../src/scoop.ui.component/src/sidebar)、`navigationMenu` 和 [commandBar](../../src/scoop.ui.component/src/command_bar) 可组合。缺少整页布局、随滚动隐藏的顶栏和按选择状态浮出的操作栏。 |
| 按压反馈 | [PressableFeedback](https://heroui.pro/docs/react/components/pressable-feedback) | [press](../../src/scoop.ui/src/interaction/press.scoop) 和 [longPress](../../src/scoop.ui/src/interaction/long_press.scoop) 可识别手势。缺少统一提供涟漪、长按确认和进度的容器。 |
| 表格 | [DataGrid](https://heroui.pro/docs/react/components/data-grid) | [dataTable](../../src/scoop.ui.component/src/table/data_builder.scoop) 有排序、选择、调宽和虚拟滚动。未见内置冻结列和行拖动重排。[DataGrid 设计](data-grid/DESIGN.md)指向独立仓库 `scoop-grid`，不计作本仓库实现。 |
| 目录 | [FloatingTOC](https://heroui.pro/docs/react/components/floating-toc) | [markdownOutline](../../src/scoop.ui.markdown/src/navigation/outline.scoop) 可按标题导航，缺少适配任意页面、跟随滚动的浮动目录。 |
| 仪表板 | [TrendChip](https://heroui.pro/docs/react/components/trend-chip)、[KPI](https://heroui.pro/docs/react/components/kpi)、[KPIGroup](https://heroui.pro/docs/react/components/kpi-group)、[Widget](https://heroui.pro/docs/react/components/widget) | `badge`、`card`、[chart](../../src/scoop.ui.component/src/chart) 和布局控件可组合。缺少趋势标记、指标卡、指标组和仪表板面板的现成样式。 |
| 会话列表 | [ChatListView](https://heroui.pro/docs/react/components/chat-list-view)、[ChatLoader](https://heroui.pro/docs/react/components/chat-loader) | [listView](../../src/scoop.ui.component/src/list_view) 和 `skeleton` 提供列表、加载占位。缺少会话摘要行与聊天加载模板。 |
| 消息操作 | [EmojiReactionButton](https://heroui.pro/docs/react/components/emoji-reaction-button)、[ChatMessageActions](https://heroui.pro/docs/react/components/chat-message-actions)、[PromptSuggestion](https://heroui.pro/docs/react/components/prompt-suggestion) | [bubble](../../src/scoop.ui.component/src/conversation/bubble.scoop) 提供反应和动作插槽。表情计数、复制与重试操作组、推荐提问需自行组合。 |
| 引用与工具 | [ChatSource](https://heroui.pro/docs/react/components/chat-source)、[ChatTool](https://heroui.pro/docs/react/components/chat-tool)、[CodeBlock](https://heroui.pro/docs/react/components/code-block) | [trace](../../src/scoop.ui.component/src/conversation/trace.scoop) 支持链接及展开详情，[Markdown](../../src/scoop.ui.markdown/src/code) 支持代码高亮。缺少成组引用、工具输入输出卡、带语言标记和复制按钮的独立代码块。 |
| 任务与审批 | [AgentProgress](https://heroui.pro/docs/react/components/agent-progress)、[ApprovalCard](https://heroui.pro/docs/react/components/approval-card) | `traceGroup` 可列出任务，[questionnaire](../../src/scoop.ui.component/src/questionnaire/state.scoop) 支持逐题回答。任务操作、完成收起、审批与拒绝流程需应用接入。 |
| 消息输入 | [ModelSelector](https://heroui.pro/docs/react/components/model-selector)、[PromptInput](https://heroui.pro/docs/react/components/prompt-input) | [会话示例](../../src/scoop.ui.component/examples/shadcn/src/app_conversation.scoop)用 `textarea` 加发送按钮。缺少带模型配置的选择器，以及统一管理附件、发送状态和排队的输入区。 |
| 流式状态 | [Reasoning](https://heroui.pro/docs/react/components/reasoning)、[TextShimmer](https://heroui.pro/docs/react/components/text-shimmer) | `trace` 可折叠并显示运行状态，[文字扫光动画](../../src/scoop.ui.component/src/conversation/shimmer.scoop)仅在内部使用。缺少能显示耗时、完成后自动收起的推理区和独立的扫光文字组件。 |

## Native 补充

[Native 目录](https://heroui.com/en/docs/native/components)共 110 项，其中 83 个名称在 React 目录也有。这里只列其余 27 项，保留 Native 目录的免费版和 Pro 标记。同名组件的平台差异未另行计数。

| 判断 | HeroUI Native | 说明 |
| --- | --- | --- |
| 免费 · 部分覆盖 | [ControlField](https://heroui.com/en/docs/native/components/control-field)、[SkeletonGroup](https://heroui.com/en/docs/native/components/skeleton-group) | `field` 可关联标签与控件，整行点击需另配。`skeleton` 可共享加载状态，缺少协调多个占位动画的组。 |
| 免费 · 已覆盖 | LinkButton、ListGroup、BottomSheet、Dialog、Menu | 分别对应 `ButtonVariant.Link`、`itemGroup`、底部 [drawer](../../src/scoop.ui.component/src/drawer)、`dialog` 和 `menu`。只比较交互用途，不保证与系统模态窗口的叠放顺序一致。 |
| Pro · 缺少 | [FAB](https://heroui.pro/docs/native/components/fab)、[MorphButton](https://heroui.pro/docs/native/components/morph-button)、[ProgressButton](https://heroui.pro/docs/native/components/progress-button)、[SlideButton](https://heroui.pro/docs/native/components/slide-button) | 展开操作项的悬浮按钮、尺寸形变按钮、长按填满确认、滑动确认。 |
| Pro · 缺少 | [NumberPad](https://heroui.pro/docs/native/components/number-pad)、[PhoneNumberField](https://heroui.pro/docs/native/components/phone-number-field) | 应用内数字键盘、带国家选择和格式校验的国际电话号码输入框。 |
| Pro · 缺少 | [DateTimePicker](https://heroui.pro/docs/native/components/date-time-picker)、[WheelDateTimePicker](https://heroui.pro/docs/native/components/wheel-date-time-picker) | 日期与时间联动的选择框及独立日期时间滚轮。现有 `datePicker` 和 `timePicker` 分开管理。 |
| Pro · 缺少 | [MorphTabs](https://heroui.pro/docs/native/components/morph-tabs)、[SwipeableTabs](https://heroui.pro/docs/native/components/swipeable-tabs)、[FlipCard](https://heroui.pro/docs/native/components/flip-card)、[SwipeableRow](https://heroui.pro/docs/native/components/swipeable-row) | 标签随滑动展开、跟手翻页、双面翻转卡片和侧滑操作行。已有 [swipeGesture](../../src/scoop.ui/src/interaction/swipe.scoop) 可识别手势。 |
| Pro · 缺少 | [LiveChart](https://heroui.pro/docs/native/components/live-chart)、[StackedMeter](https://heroui.pro/docs/native/components/stacked-meter) | 自动平移时间窗口的实时图、按占比划分多个色段的计量条。现有图表可更新数据和堆叠系列。 |
| Pro · 部分覆盖 | [SocialAuthButton](https://heroui.pro/docs/native/components/social-auth-button)、[WheelPicker](https://heroui.pro/docs/native/components/wheel-picker)、[WheelPickerGroup](https://heroui.pro/docs/native/components/wheel-picker-group)、[WheelTimePicker](https://heroui.pro/docs/native/components/wheel-time-picker) | 图标按钮可组合登录入口。[时间滚轮](../../src/scoop.ui.component/src/time_picker/wheel.scoop)仅在内部使用，缺少独立时间滚轮、通用滚轮和多列联动接口。 |
| Pro · 已覆盖 | TimePicker、SplitView | [timePicker](../../src/scoop.ui.component/src/time_picker/component.scoop) 已含滚轮弹层，[resizable](../../src/scoop.ui.component/src/resizable/builder.scoop) 支持上下分栏拖动。 |

## 0.2.1 已覆盖项速查

以下按主要用途映射。多项共用同一个 Scoop 入口时，只需复用现有组件。

### 免费版 55 项

| HeroUI | Scoop UI |
| --- | --- |
| Button、ButtonGroup、ToggleButton、ToggleButtonGroup | `button`、`buttonGroup`、`toggle`、`toggleGroup` |
| Checkbox、RadioGroup、Slider、Switch | `checkbox`、`radioGroup`、`slider`、`switchControl` |
| Label、Description、Fieldset、ErrorMessage、FieldError | 前三项对应 `fieldLabel`、`fieldDescription` 和 `fieldSet`。两种错误提示均由 [fieldError](../../src/scoop.ui.component/src/field/error.scoop) 展示，是否出错由调用方传入。 |
| Input、InputGroup、InputOTP、NumberField、TextArea、TextField | `input`、`inputGroup`、`inputOtp`、`numberBox`、`textarea`、`field` 配合 `input` |
| Calendar、RangeCalendar、DatePicker、DateRangePicker | `calendar`、[calendarRange](../../src/scoop.ui.component/src/calendar/builder.scoop)、`datePicker`、`dateRangePicker` |
| Accordion、Disclosure、DisclosureGroup | [accordion](../../src/scoop.ui.component/src/builders/accordion.scoop) 管理单项或多项展开，`collapsible` 处理独立折叠 |
| Breadcrumbs、Pagination、Tabs、Toolbar | `breadcrumb`、`pagination`、`tabs`、`commandBar` |
| AlertDialog、Modal、Popover、Toast、Tooltip | `alertDialog`、`dialog`、`popover`、`ToastState` 配合 `toaster`、`tooltip` |
| Drawer、Sheet | 侧边面板可用 `sheet`。HeroUI 的可拖动 Sheet 可用带吸附点的 [drawer](../../src/scoop.ui.component/src/drawer/values.scoop)。 |
| Dropdown、ListBox、Select | `dropdownMenu`、可选择的 `listView`、`select` |
| Autocomplete、ComboBox | [combobox](../../src/scoop.ui.component/src/combobox/values.scoop) 的 `Popup` 模式在弹层搜索，`Inline` 模式直接编辑输入框。 |
| Alert、ProgressBar、Skeleton、Spinner | `alert`、`progress`、`skeleton`、`spinner` |
| Card、Separator、Avatar、AvatarGroup | `card`、`separator`、`avatar`、`avatarGroup` |
| Kbd、Typography、Chip、Table、ColorPicker | `kbd`、`typography`、`badge`、`table` 或 `dataTable`、`colorPicker` |

### Pro 29 项

| HeroUI | Scoop UI |
| --- | --- |
| NumberStepper、RadioButtonGroup、Segment | `numberBox` 自带步进按钮，[radioGroup](../../src/scoop.ui.component/examples/shadcn/src/choice_groups.scoop) 可用卡片选项，`toggleGroup` 支持相邻按钮连成一组并单选。 |
| Command、ContextMenu、Sidebar、Resizable、Carousel、HoverCard | `command`、`contextMenu`、`sidebar`、`resizable`、`carousel`、`hoverCard` |
| EmptyState、FileTree、ItemCard、ItemCardGroup、ListView | `emptyState`、[directoryTree](../../src/scoop.ui.component/src/tree/view_values.scoop)、`item`、`itemGroup`、`listView` |
| AreaChart、BarChart、LineChart、PieChart、RadarChart、RadialChart | [ChartKind](../../src/scoop.ui.component/src/chart/data.scoop) 为同一个 `chart` 提供六种图形。 |
| ChartTooltip、ComposedChart | [ChartTooltipOptions](../../src/scoop.ui.component/src/chart/options.scoop) 配置提示框，[ChartSeries.mark](../../src/scoop.ui.component/src/chart/data.scoop) 可为每个系列指定柱、线或面积，实现[混合绘制](../../src/scoop.ui.component/src/chart/prepare.scoop)。 |
| ChatAttachment、ChatConversation、ChatMessage | `attachment` 和 `attachmentGroup` 展示附件，[messageScroller](../../src/scoop.ui.component/src/conversation/scroller.scoop) 管理消息视口，`message` 和 `bubble` 排版消息。 |
| ChainOfThought、Loader | `traceGroup` 和 `traceLine` 展示带状态的步骤，`spinner` 可作通用加载指示器。 |
| Markdown、RichTextEditor | [markdownPreview](../../src/scoop.ui.markdown/src/preview/view.scoop) 和 [markdownRichEditor](../../src/scoop.ui.markdown/src/rich/view.scoop)。富文本编辑以 Markdown 为文档模型，不提供 Tiptap JSON 兼容接口。 |
