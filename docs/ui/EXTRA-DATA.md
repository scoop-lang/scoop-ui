# 数据展示与交互组件

以下示例使用 `scoop.ui.component`。每个工厂都返回 `View`，可由 `column`、`row` 等容器的 `this.add(...)` 安装。将会变化的状态放在页面模型上，在 `render()` 中调用工厂。模型可参照 [Gallery 的九个示例](../../src/scoop.ui.component/examples/shadcn/src/extra_data.scoop)。

```scoop
import scoop.datetime.LocalDate
import scoop.graphics.*
import scoop.time.Duration
import scoop.ui.*
import scoop.ui.component.*
```

## 指标与仪表盘

```scoop
val money = NumberFormat(style = NumberStyle.Currency("¥"),digits = 0L)
val cards = [
    kpi("销售额",12600.0,money,change = Some(0.081)),
    kpi("退款率",0.014,NumberFormat(style = NumberStyle.Percent),change = Some(-0.02))
]
val panel = widget("本月",kpiGroup(cards),footer = Some(trendChip(0.081,"同比")))
val amount = numberValue(12600.0,money)
```

- `numberValue` 支持有限的 Double。`NumberFormat.format` 可以单独得到文本。`digits` 可取 0 到 20，默认保留两位小数，按 HalfUp 舍入。`compact = true` 启用缩略单位。内置 `NumberLocale.English`、`German`、`French` 和 `Chinese`，使用各自的分隔符和单位规则。货币符号由调用方传入。
- `trendChip` 和 `kpi` 的变化量为比例，0.081 表示 8.1%。对于成本等越低越好的指标，可给 `trendChip` 传入 `reverseColors = true`。
- `kpi` 的 `history = Some(chartModel)` 接收现有 `ChartModel` 绘制迷你面积图。`kpiGroup` 默认水平等宽排列，`orientation = Orientation.Vertical` 可纵向堆叠。`widget` 有 `action` 和 `footer` 两个可选插槽。

## 进度、历史和评分

```scoop
val current = state("review")
val score = state(4.0)
val flow = stepper([StepperItem("write","起草"),StepperItem("review","校对")],current.binding())
val history = timeline([TimelineEvent(ViewKey.Text("draft"),"10:25","已保存初稿",Some(label("版本 1")))])
val stars = rating(score.binding())
```

步骤和历史事件都需要唯一标识。步骤通过 `current` 双向绑定，支持 `enabled = false` 禁用单步，`orientation = Orientation.Vertical` 改变方向。时间线按传入顺序显示。评分上限 `maximum` 可取 1 到 100，交互选择整数星，`readOnly = true` 保留小数填充。

## 表情与回应

```scoop
val picker = EmojiPickerState()
val chosen = state("👏")
val reacted = state(false)
val emojis = emojiPicker(picker,{ symbol -> chosen.value = symbol })
val reaction = emojiReactionButton(chosen.value,7L,reacted.binding())
```

`emojiPicker` 是可放入页面或弹层的内容区。内置常用符号和中英文关键词，可向 `EmojiPickerState(entries = ...)` 传入自己的 `Array<EmojiEntry>`。组合序列可通过 `toneOffset` 指定肤色修饰符的 Unicode 字符插入位置。最近使用记录保留在模型内，`clearRecent()` 清空。字形覆盖范围取决于平台字体。回应数量不含当前用户，切换时根据绑定值加一。

## 日程与看板

```scoop
val date = LocalDate(2026,6,3)
val calendar = AgendaState(date,[AgendaEvent("sync","周会",date,570,45)])
val schedule = agenda(calendar)
val board = KanbanState([
    KanbanColumn("todo","待做",[KanbanCard("mix","混音",Some(badge("录音室")))]),
    KanbanColumn("done","完成")
])
val tasks = kanban(board)
```

- `AgendaMode.Day`、`Week`、`Month` 共用 `calendar.date` 和 `calendar.events`。日期基于本地日历，周一为周首。开始时间和时长以分钟表示，单个事件不能跨午夜。日、周视图按小时落位，保留分钟和时长。月视图移动日期，点击日期进入日视图。`calendar.move("sync",date,600)` 用于程序化调整。
- `board.move("mix","done")` 追加到目标列，传入 `anchor = Some(id)` 可指定锚点，`after = true` 插在锚点之后。拖到其他卡片的上半部或下半部可在同一列内重排。卡片 id 在整个看板中唯一。
- 两个组件均可用 Alt 配合方向键移动焦点项。传入 `readOnly = true` 关闭移动。应用可以通过 `replace(...)` 整体更新数据，持久化由应用负责。看板和日程只接受本组件内的拖放。

## 地图

```scoop
val a = MapPoint(121.48,31.24)
val b = MapPoint(121.50,31.22)
val viewport = MapState(MapCamera(a,12.0))
val mapView = geoMap(viewport,
    markers = [MapMarker("a",a,"起点"),MapMarker("b",b,"终点",Some(label("步行到达")))],
    routes = [MapRoute([a,b])])
```

坐标先经度、后纬度。使用 Web Mercator 投影，纬度投影截到约 ±85.05 度，缩放级别 0 至 22。拖动或方向键平移，加减按钮或 PageUp、PageDown 缩放。点击聚合点放大，点击标记显示详情。设置 `clusterRadius = 0.0` 可关闭按屏幕距离进行的聚合。

默认底图显示图块分界。应用可传 `layer = Some { paint,projection -> ... }` 绘制自己的图层或缓存图块。`projection.tiles()` 枚举可见 XYZ 图块和目标矩形，`project`、`unproject` 在地理坐标和本地坐标间转换。绘制回调同步执行，请在外部加载资源并按图源要求展示署名。组件不请求地图服务，也不做路线规划。

## 页面导航

```scoop
val open = state(false)
val scroll = ScrollState()
val commands = [CommandBarEntry.Action(CommandAction(ViewKey.Text("menu"),"菜单",{ open.value = !open.value }))]
val header = navbar(label("录音室"),commands,Some(scroll))
val reader = scrollArea(label("正文")) { this.state = Some(scroll); this.height = Some(280.0) }
val contents = floatingToc(reader,scroll,[TocSection("start","开始",0.0)])
val body = actionBar(contents,true,commands)
val shell = appLayout(header,body,label("导航"),open.binding())
```

`appLayout` 复用自适应侧栏，可通过 `aside` 增加辅助面板。请给外层提供有界宽高。`navbar` 传入同一 `ScrollState` 后随向下滚动隐藏，反向滚动时恢复。`floatingToc` 的章节偏移由应用按滚动内容局部坐标提供，必须非递减。`actionBar` 在底部覆盖正文，显示时由调用方为末尾操作预留空间。

## 触感反馈

```scoop
val enabled = state(false)
val pass = holoCard(card(label("会员卡")))
val confirm = pressableFeedback(label("按住激活"),{ enabled.value = true },Duration.seconds(1L))
```

`holoCard` 使用二维仿射变换模拟倾斜，并绘制随指针移动的反光层，可用 `texture` 自定义纹理。开启减少动态效果时停用倾斜和涟漪。`pressableFeedback` 用于非交互内容，默认单击触发。设置正数 `hold` 时用指针或空格键按住，进度满后松开确认。提前松开或取消不会触发。辅助功能调用先启动计时，到时后五秒内再次调用确认。

## 数据网格

```scoop
val rows = TableRows([TableRecord(ViewKey.Text("a"),"Alpha"),TableRecord(ViewKey.Text("b"),"Beta")])
val columns = [TableColumn<String>("name","名称",{ item -> label(item) })]
val model = DataTableState(TableData.Local(rows),columns)
val grid = dataGrid(model) {
    this.frozenStart = 1L
    this.reorderRows = true
}
```

`dataGrid` 继承 `dataTable` 的配置、排序、筛选、选择、调宽和虚拟列表。按当前可见数据列数设置 `frozenStart`、`frozenEnd`。冻结起始列时选择框一起固定。窄屏会依次释放放不下的冻结列。左右布局随界面书写方向镜像。

`reorderRows = true` 打开行拖动和 Alt 加上下键。排序生效时暂停移动。对本地数据，`model.moveRow(source,target,after)` 按稳定键重建本地记录，保留查询和选择。外部分页数据需要传入 `onMove = Some { source,target,after -> ... }` 处理重排并用 `replaceData` 回写。可拖到当前已呈现的目标行，不支持跨页拖动。

