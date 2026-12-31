# 表单、颜色、状态与设置行

这些入口都在 `scoop.ui.component`。以下示例使用 `scoop.ui.*`、`scoop.ui.component.*`、`scoop.ui.text.*`、`scoop.datetime.*`、`scoop.graphics.*`。在组件或页面模型中保留编辑器和绑定，在 `render()` 中读取状态并创建视图。把这些视图加入布局时可用 `this.add(...)`。完整的可交互示例见 [Gallery 的七个页面](../../src/scoop.ui.component/examples/shadcn/src/extra_fields.scoop)。

## 表单与搜索

```scoop
internal class SearchExample {
    val query = TextEditorState()
    val latest = state("")
    val focus = FocusHandle()
    val target = FieldTarget()
    val model = FormState([
        FormField(
            "q",
            validate = {
                if (query.committedText.byteLength == 0L) Some("请输入关键字")
                else None
            },
            reset = { query.replaceAll(""); latest.value = "" },
            focus = Some(focus)
        )
    ], { form ->
        if (query.committedText == "reserved") form.setErrors([FormError("q", "此名称已保留")])
        else latest.value = query.committedText
    })
}

internal fun searchForm(page: SearchExample): View {
    val editor = searchField(page.query, "清空查询") {
        this.placeholder = "搜索项目"
        this.focus = FocusOptions(Some(page.focus))
        this.labelTarget = Some(page.target)
        this.invalid = page.model.error("q") != None
        this.onEdited = { _ -> page.model.edited("q") }
        this.onSubmit = { _ -> page.model.submit(); Unit }
    }
    val field = formField(page.model, "q", editor) {
        this.label("查询", page.target)
        this.required = true
    }
    return form(page.model, field, Some("搜索"), Some("重置"), "项目搜索")
}
```

- `FormField` 的名字必须非空且唯一。字段仍然由应用持有。重置时按注册顺序执行各字段的 `reset`。
- `model.validate()` 验证所有字段并尝试聚焦第一个有错误的可用控件。传入 `false` 可关闭自动聚焦。通过 `model.errors` 读取注册顺序下每个字段的首条错误。
- `model.setErrors(issues)` 替换服务端错误。未知字段名会抛出异常。优先显示本地校验错误。再次提交会保留未改动字段的服务端错误，调用 `model.edited(name)` 可单独清除。表单不发送网络请求。
- `submit()` 会拒绝重入及本地或服务端校验失败的提交。异步等待期间由应用设置 `model.busy = true`，完成后恢复。繁忙时禁止提交、重置和表单自带按钮，字段的编辑权限可由应用控制。需要自定义操作栏时，将 `submitLabel` 和 `resetLabel` 设为 `None`。
- `searchField` 沿用 `InputBuilder` 和编辑策略，默认使用搜索键盘。清空动作支持撤销，已禁用、只读或输入法合成中不能清空。回车调用 `onSubmit`，由应用决定提交或更新搜索结果。
- `closeButton({ visible.value = false }) { this.semantics = ComponentSemantics(name = Some("关闭预览")) }` 使用普通按钮的键盘与焦点行为，应用决定关闭对象。

## 多选与可移除标签

```scoop
internal class TrackExample {
    val choices = [
        Choice(ViewKey.Text("voice"), "voice", "人声"),
        Choice(ViewKey.Text("drums"), "drums", "鼓组"),
        Choice(ViewKey.Text("bass"), "bass", "贝斯", false)
    ]
    val selected = state<Array<String>>(["voice"])
    val tags = state(choices)
}

internal fun tracks(page: TrackExample): View = column {
    this.spacing = 12.0
    this.add(checkboxGroup(page.selected.binding(), page.choices) {
        this.label = "轨道"
        this.required = true
        this.requiredMessage = "请至少选择一条轨道"
    })
    this.add(checkboxButtonGroup(page.selected.binding(), page.choices))
    this.add(tagGroup(page.selected.binding(), page.tags.value) {
        this.onRemove = Some { value ->
            val next = ArrayList<Choice<String>>()
            for (item in page.tags.value) if (item.value != value) next.add(item)
            page.tags.value = next.toArray()
            true
        }
    })
}
```

三种入口共享 `MultiChoiceBuilder<T>`。每项都需要唯一的值和显式的稳定键。复选框默认纵向，按钮与标签默认横向并按可用宽度换行。设置 `enabled`、`axis`、`spacing`、`label` 和 `semantics` 可调整整组。仅当绑定接受选择变更后才调用 `onChange`。未出现在当前列表的旧值仍会保留，但不计入必填校验。应用可通过 `error` 覆盖必填提示。

使用方向键移动焦点，空格切换选择。按钮和标签还可用 `content = Some { item, checked -> ... }` 创建自定义内容。提供 `onRemove` 后，标签有关闭按钮，也能通过 Delete 或 Backspace 移除。回调返回 `false` 表示拒绝。接受移除时应用更新选项列表，组件请求清除被移除项的选中状态，并尝试聚焦相邻项。禁用项不会触发移除。

## 日期、时间分段

```scoop
internal class ScheduleExample {
    val day = state(LocalDate(2028, 2, 29))
    val clock = state(LocalTime(9, 30, 45))
}

internal fun schedule(page: ScheduleExample): View = column {
    this.spacing = 12.0
    this.add(dateField(page.day.binding()) {
        this.label = "发布日期"
        this.order = DateFieldOrder.YearMonthDay
        this.yearLabel = "年"
        this.monthLabel = "月"
        this.dayLabel = "日"
    })
    this.add(timeField(page.clock.binding()) {
        this.label = "发布时间"
        this.showSeconds = false
        this.hourLabel = "时"
        this.minuteLabel = "分"
    })
}
```

每段都能单独聚焦。Tab 切换段，回车或失焦提交，上下键逐步调整，Page Up 与 Page Down 每次调整十个单位，Escape 恢复绑定值。支持 `enabled`、`readOnly`、`invalid` 及 `onValueChange`。外部 `focus` 指向显示顺序中的首段。

日期使用公历，支持 `YearMonthDay`、`MonthDayYear`、`DayMonthYear`。改年或月时会将超出的日期调整到目标月末，显式输入无效日则保留错误草稿。时间按 24 小时显示，隐藏秒后仍保留原秒数，编辑时始终保留纳秒。两类字段都需要非空值，时区转换由应用处理。

## 颜色

```scoop
internal class PaletteExample {
    val colors = [Color(0.0, 0.45, 0.8), Color(0.15, 0.60, 0.42)]
    val current = state(colors[0L])
    val picker = ColorPickerState(current.binding(), ColorPickerOptions(alphaEnabled = true))
}

internal fun palette(page: PaletteExample): View = column {
    this.spacing = 10.0
    this.add(colorArea(page.picker) { this.width = 240.0; this.spectrumHeight = 144.0 })
    this.add(colorSlider(page.picker, ColorSliderChannel.Hue) { this.width = 240.0 })
    this.add(colorSlider(page.picker, ColorSliderChannel.Alpha) { this.width = 240.0 })
    this.add(colorField(page.picker) { this.width = 240.0 })
    this.add(colorSwatch(page.current.value, 28.0, Some("当前颜色")))
    this.add(colorSwatchPicker(page.current.binding(), page.colors) {
        this.semantics = ComponentSemantics(name = Some("预设颜色"))
    })
}
```

- `colorArea` 编辑 HSV 饱和度与明度。与 `colorSlider`、`colorField` 共用 `ColorPickerBuilder`，支持读写权限、宽度、焦点和变更、提交、取消回调。
- `ColorSliderChannel` 可选 `Red`、`Green`、`Blue`、`Hue`、`Saturation`、`Brightness`、`Alpha`。RGB 使用 0 到 255，色相使用 0 到 360，饱和度、明度和不透明度使用 0 到 100。Alpha 滑块要求开启 `alphaEnabled`。
- 十六进制编辑器用 Enter 提交 `#RRGGBB`。开启透明度后还接受 `#AARRGGBB`。一个 `ColorPickerState` 只有一个十六进制编辑文档，同时挂载的完整色彩选择器与独立输入框应使用不同的编辑状态。它们可以绑定同一颜色。
- `colorSwatch` 用棋盘格显示透明度。预设色板使用单选组，支持方向键切换、焦点高亮和换行。颜色须互不重复，sRGB 各分量在 0 到 1 之间。当前颜色不在色板中时没有选中项。用 `name` 自定义每项的读屏名称，用 `onValueChange` 处理接受的更改。

## 数值、进度与滚动

```scoop
fun status(content: View): View = column {
    this.spacing = 12.0
    this.add(meter(32.0) {
        this.maximum = 64.0
        this.label("存储空间")
        this.valueLabel("已用 32 GB，共 64 GB")
    })
    this.add(progressCircle(50.0, 48.0) { this.showValue = true })
    this.add(progressCircle(None, 28.0))
    this.add(scrollShadow(content, ScrollShadowOptions(size = 20.0, offset = 2.0)) {
        this.height = Some(144.0)
        this.axes = ScrollAxes.Vertical
    })
}
```

`meter` 需要具体数值，`progressCircle` 接受数值或 `None`，后者表示总量未知。两者使用 `ProgressBuilder`，默认范围为 0 到 100，最大值必须大于最小值。当前窗口层没有专用计量角色，计量条使用读屏文本和数值说明，建议提供带单位的 `valueLabel`。进度环使用进度角色，遵循减少动态效果的偏好。

`scrollShadow` 使用现有滚动区域和滚动条设置，按实际隐藏内容量绘制渐隐边缘。设置有限的视口尺寸才会产生溢出。每侧渐隐最长为对应视口尺寸的一半。默认使用主题背景，嵌入不同底色的面板时可传入 `ScrollShadowOptions(color = Some(...))`。

## 表面、角标与链接

```scoop
fun inbox(onNavigate: (String) -> Unit !{Throw<Throwable>}): View = surface({ layer ->
    val target = link("收件箱", "/inbox", onNavigate)
    val marked = badgeAnchor(target, badge("3"), BadgeCorner.TopEnd, 4.0)
    surface(marked, layer.childLevel)
})
```

`surface(content, level)` 可接受视图，或接收 `SurfaceContext` 的内容函数。后者能读取主题、当前色对 `colors` 和建议的嵌套层级 `childLevel`。支持 `Background`、`Card`、`Muted`、`Popover`，默认 `Card`。用 `FrameBuilder` 调整内边距、宽高和局部样式。

`badgeAnchor` 的角标可以是数字、自定义视图或 `badgeDot(color)`。四个逻辑角遵循文字方向。角标不改变锚点占用尺寸，父容器裁剪时应预留空间或增大 `inset`。圆点传达的状态还应写入目标的无障碍名称。`link` 提供链接角色和可访问的目标地址。应用通过 `onNavigate` 决定路由或打开方式。

## 设置行和行内选择

```scoop
internal class PlaybackExample {
    val loop = state(false)
    val volume = state(60.0)
    val quality = state<String?>(Some("high"))
    val choices = [
        Choice(ViewKey.Text("normal"), "normal", "标准"),
        Choice(ViewKey.Text("high"), "high", "高")
    ]
    val colors = [Color(0.0, 0.45, 0.8), Color(0.15, 0.60, 0.42)]
    val color = ColorPickerState(state(colors[0L]).binding())
}

internal fun settings(page: PlaybackExample): View = column {
    this.add(cellSwitch("循环", page.loop.binding(), "重复播放当前轨道"))
    this.add(cellSlider("音量", page.volume.binding(), RangeSpec(0.0, 100.0, Some(1.0))))
    this.add(cellSelect("质量", page.quality.binding(), page.choices))
    this.add(cellColorPicker("轨道颜色", page.color, page.colors))
    this.add(inlineSelect(page.quality.binding(), page.choices) {
        this.semantics = ComponentSemantics(name = Some("播放质量"))
    })
}
```

设置行根据可用宽度调整标题、说明和控件的位置，末尾配置块沿用 `SwitchBuilder`、`SliderBuilder`、`SelectBuilder` 或 `ColorPickerBuilder`。单值滑块接受 `Binding<Double>`，底层提交回调沿用单元素数组。颜色行从预览按钮打开弹层，在同一处选择预设色或编辑自定义色。`inlineSelect` 返回紧凑的 `View`，用于 `TypographyTextBuilder.inline` 时需提供唯一键和替代文本。额外传入首个参数 `InlineKey` 的重载直接返回 `InlineView`。


## 对照资料

日期和时间沿用同框分段输入的交互方式，色板支持键盘移动和窄屏换行。[HeroUI DateField](https://heroui.com/en/docs/react/components/date-field)、[TimeField](https://heroui.com/en/docs/react/components/time-field)、[ColorSwatchPicker](https://heroui.com/en/docs/react/components/color-swatch-picker)

表单使用显式状态和绑定，设置行保留当前 Scoop 主题的控件与字号。[HeroUI Form](https://heroui.com/en/docs/react/components/form)、[CellSelect](https://heroui.pro/docs/react/components/cell-select)、[CheckboxButtonGroup](https://heroui.pro/docs/react/components/checkbox-button-group)
