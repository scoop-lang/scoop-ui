# Gallery 内置组件的 CPU 与缓存调研（2026-12-05）

默认 shadcn 主题下，77 个页面在预热后的重绘中都命中了根布局缓存。每个呈现帧仍要遍历已选布局、回放子场景、登记输入与无障碍几何，并向 Metal 提交绘制。四种交互的 CPU 采样中，场景回放占 23%～28%。局部状态变化也会让父容器重新试排，连带测量原本没有变化的内容。段落多缓存一个宽度，在 Slider 和 Tree 上省去了九成以上的新排版，整页 CPU 的改善却很小。

## 同机交互

Apple M4 Pro，macOS 27.2.1，实际内容区 1120 × 673 逻辑点、2× 缩放。使用已安装的 release 工具链 `1b53927a7`，与工作区 `abd6cd29f` 的编译器、runtime 和 UI 源码相同。测试窗口直接挂载仓库 Gallery。输入通过 AppKit 送到原生视图，先用窗口的无障碍节点找到真实目标。Chrome 158 使用独立配置和前台窗口，通过 DevTools 输入接口驱动本地 HTML，对照页有相同数量的导航项、计数读数、滑块值、悬停颜色过渡，以及带三行吸顶、五列和 180 个文件项的滚动区。

在这台机器上，高刷新交互可达到约 144 帧/秒。每段约 4.1 秒，共 240 个约 17 ms 的时间步。点击 30 次，滑块从 35% 拖至最高 84% 后往返，Tree 在 0～480 逻辑点之间往返。快速悬停每 12 步在 Add 和 Copy 间往返一次，慢速悬停每 60 步往返一次。同项移动只在 Add 内横移 8 点。两个程序分别顺序运行三轮场景，第二轮反序，取中位数。进程 CPU 是用户态加内核态时间除以墙钟时间，100% 对应一个逻辑核。Chrome 合计该独立实例的浏览器、渲染器、GPU 进程和服务进程 CPU，两侧均排除 WindowServer 与外部驱动进程。

| 交互 | Gallery CPU | Chrome CPU | Gallery 呈现帧/秒 | Gallery 托管 MB/呈现帧 | Gallery Metal pass/呈现帧 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Button 点击 | 45.8% | 41.5% | 143.1 | 0.89 | 4.0 |
| Slider 拖动 | 35.3% | 33.3% | 62.4 | 1.15 | 4.0 |
| Tree 内部滚动 | 72.4% | 26.8% | 143.8 | 1.78 | 20.9 |
| CommandBar 快速跨命令 | 45.2% | 51.8% | 143.7 | 0.65 | 4.0 |
| CommandBar 慢速跨命令 | 23.6% | 28.1% | 58.8 | 0.71 | 4.0 |
| CommandBar 同一命令内移动 | 8.9% | 12.7% | 5.4 | — | 4.0 |

在同一个命令上移动 240 次，只呈现约 22 帧。按帧统计分配会把大量输入事件的工作归到这几帧，所以这一格留空。四个原生交互在收尾后各观察 700 ms，均为 0 帧、0 次 Metal 提交。一次输入的成本和每秒实际呈现的帧数，都会影响活动监视器里的百分比。

Chrome 对照中的按钮只更新计数字段，拖动时更新原生 range 和文本，树使用 CSS overflow 与 sticky，保留全部 DOM 行。它没有实现 Scoop Tree 的完整选择、编辑、拖放和无障碍集合协议。输入注入途径和主题绘制细节也不同。Chrome 确认收到 30 次点击和 238 次滑块 input，树滚到 480 点。DevTools 记录的布局次数分别是 30、239 和 0，快速跨命令同样是 0。快速颜色过渡仍能消耗较多 CPU。这组数据适合判断哪些阶段可以跳过，不能直接预测两个完整应用的性能倍数。

另用 Metal System Trace 各录一次 Tree 滚动。筛选目标进程的 GPU Active 区间，对 Vertex、Fragment 和 Compute 的重叠时间取并集，两端各裁掉 100 ms。Chrome 检查已启用硬件合成和光栅化，ANGLE 使用 Apple M4 Pro 的 Metal 后端，另一次截图复核了 480 点滚动后的画面变化。

| Tree 滚动 | 采集区间 | 归属于应用进程的 GPU 活跃时间 | 同期 WindowServer GPU 活跃时间 |
| --- | ---: | ---: | ---: |
| Gallery | 3.96 s | 1,696 ms（42.86%） | 379 ms（9.58%） |
| Chrome 对照页 | 3.88 s | 0.11 ms（低于 0.01%） | 310 ms（7.98%） |

WindowServer 同时服务整张桌面，无法把该列全部归给某个窗口。Chrome 行体现这段预热后滚动中，可归给浏览器进程的 GPU 执行很少。最终的屏幕合成还使用 WindowServer。Gallery 的三轮普通回放也显示，Tree 每个呈现帧平均约 21 个 Metal pass、2.91 ms 命令缓冲区 GPU 时间，Button 和快速 CommandBar 均为 4 个 pass、约 1.3 ms。命令缓冲区时间按缓冲区累加，与上表的区间并集是两种计量。

## 每帧还在做什么

单独构建带计数的 UI 库，统计一轮完整输入中真正执行的操作。新段落排版是公共 UI `ParagraphCache` 在自然宽或指定宽度下创建 `TextLayout` 的次数。它覆盖整页的文字，底层字体塑形缓存的命中情况另计。时间和分配数据来自另一组使用发行库的进程。[段落布局入口](../../src/scoop.graphics.text/src/paragraph.scoop#L31)

| 输入 | 呈现帧 | Gallery 根 render | 新建 NodeLayout | 公共段落新排版 | 控件内部的实际调用 |
| --- | ---: | ---: | ---: | ---: | --- |
| Button 点击 30 次 | 586 | 30 | 23,550 | 1,637 | ActionInk.measure 4,230 次，包括目录和页面内的其他操作控件 |
| Slider 持续拖动 | 254 | 0 | 25,680 | 3,125 | 滑轨 measure 240 次，拇指 measure 0 次，全页 ActionInk.measure 3,120 次 |
| Tree 往返滚动 | 599 | 0 | 97,183 | 14,417 | TreeLayout 344 次，整行实际 measure 293 次，单元格 1,465 次，完整树投影重建 0 次 |
| CommandBar 快速跨项 | 589 | 0 | 9,072 | 973 | 工具栏外层 measure 81 次，命令条宽度和溢出计划计算 243 次 |
| CommandBar 同项内移动 | 23 | 0 | 112 | 13 | 工具栏外层 measure 1 次，溢出计划计算 3 次，包括初次进入 |
| Button 页固定请求 120 帧 | 120 | 0 | 0 | 0 | 每帧选中布局遍历 510 个节点，159 次场景缓存命中，缓存命令中仍有 101 次输入放置与 132 次语义几何登记 |

布局请求先匹配版本、方向、约束和实际读取的布局环境。同一轮允许保留多种试测结果，跨轮保留最终选中的完整结果。根命中后，`finishMeasurement` 仍沿子结果递归。`LayoutStore.finish` 随后扫描保留结果、更新节点的布局依赖。Gallery 根视图已经包在 `cachedScene` 中，命中后仍会回放子项、绘图、输入放置和语义几何。在现有场景外再包一层相同的缓存，仍然会走这条回放路径。[Gallery 根场景](../../src/scoop.ui.component/examples/shadcn/src/gallery.scoop#L104) · [根帧](../../src/scoop.ui/src/host/root.scoop#L160) · [布局查找](../../src/scoop.ui/src/layout/measure.scoop#L139) · [选中布局遍历](../../src/scoop.ui/src/layout/finish.scoop#L4) · [结果保留](../../src/scoop.ui/src/layout/result.scoop#L93) · [场景回放](../../src/scoop.ui/src/layout/scene_cache.scoop#L51)

Instruments Time Profiler 另录四次，限 Gallery PID 的 Running 样本，各去掉输入区间首尾约 100 ms。下表各列均包含子调用，允许重叠。GC 统计标记工作线程及收集入口，GPU 提交列为 CPU 端的 MetalFrame.submit。

| 交互 | 样本数 | UiRoot.paint | 场景命令回放 | 布局选择及收尾 | 语义发布或帧收尾 | GC | Metal 提交 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Button 点击 | 1,242 | 42.2% | 26.7% | 4.9% | 1.5% | 10.5% | 7.5% |
| Slider 拖动 | 794 | 39.4% | 23.0% | 3.1% | 5.0% | 8.6% | 5.0% |
| Tree 内部滚动 | 3,366 | 34.4% | 25.2% | 6.7% | 8.8% | 8.3% | 7.1% |
| CommandBar 快速跨命令 | 1,256 | 40.6% | 27.9% | 5.0% | 2.2% | 10.9% | 7.3% |

调用栈包含段落布局创建入口的样本，Button 占 2.8%、Slider 占 5.4%、Tree 占 4.0%、CommandBar 占 0.2%。这些占比解释了为何后面的原型能消除大量排版调用，而进程 CPU 只发生小幅变化。

## 四个热点的区别

- **Button**。Continue 的回调只增加计数，但计数文本是在 Gallery 根的 render 中读取的。每次点击都会重新创建目录和详情描述，包括目录项的闭包，再协调已经挂载的组件。按钮本身已经缓存表面尺寸，单纯外观变化可以只请求场景更新。[计数读取](../../src/scoop.ui.component/examples/shadcn/src/gallery_demo.scoop#L172) · [目录构造](../../src/scoop.ui.component/examples/shadcn/src/gallery.scoop#L275) · [按钮尺寸复用](../../src/scoop.ui.component/src/actions/ink.scoop#L98)
- **Slider**。数值读数已经独立订阅。滑轨确实需要移动拇指、更新填充和命中几何。拇指尺寸在实测中完整复用，额外工作出现在父布局和其他文本。Flex 会试测自然尺寸，分配主轴尺寸，必要时按交叉轴拉伸再测。节点跨帧只留选中结果，段落也只保存最近一次宽度及对应行内几何。下面的双宽度原型直接验证了相同文本反复使用两个宽度的开销。[读数订阅](../../src/scoop.ui.component/examples/shadcn/src/slider.scoop#L33) · [滑轨测量和放置](../../src/scoop.ui.component/src/slider/component.scoop#L73) · [Flex 试测](../../src/scoop.ui.component/src/layout/flex.scoop#L63) · [段落缓存](../../src/scoop.ui/src/text/cache.scoop#L22)
- **Tree**。默认的 36 点固定行高、可见区及预留行、吸顶祖先、行高索引及按 key 取行的机制都在工作。344 次树布局共向框架请求测量 5,108 行次，平均每轮约 15 行，其中只有 293 次实际执行行元素的 measure。页面总成本还包括五列行内容、裁剪与合成、滚动引起的输入和可访问性几何变化。优先复用窗口内继续可见的稳定行，保留新进视口、吸顶边界和编辑焦点真正需要更新的部分。[可见区与按行去重](../../src/scoop.ui.component/src/tree/layout.scoop#L124) · [行高索引](../../src/scoop.ui.component/src/virtual/measurements.scoop#L19) · [正文与吸顶的呈现](../../src/scoop.ui.component/src/tree/ink.scoop#L218)
- **CommandBar**。悬停在命令之间切换时，按钮的内容描述会组合图标和标签。外观变化能够沿父链触发布局。命令条先取得自然宽，再测量限宽下的主命令与 More。窗口与命令内容不变时，243 次溢出计算有明确的优化空间。可以让按钮颜色与悬停动画只使场景失效，命令文字、字体、图标尺寸、间距或可用宽度变化时再更新宽度和溢出计划。[命令按钮内容](../../src/scoop.ui.component/src/command_bar/component.scoop#L268) · [宽度试测](../../src/scoop.ui.component/src/command_bar/layout.scoop#L106) · [溢出计划](../../src/scoop.ui.component/src/command_bar/plan.scoop#L61)

三个对照分别改变一项输入或页面结构。

1. 保留全部 77 个目录项和相同外观，只把 Button 的计数读数移到一个小组件。三组交替对照中，两边都收到 30 次点击，根 render 从 30 次降到 0 次，托管分配中位数从 0.889 降到 0.596 MB/帧（−33%）。进程 CPU 中位数从 45.2% 到 44.5%，三组配对的变化方向不一致。修复订阅范围有确定的分配收益，高频反馈帧还有独立成本。
2. 用原有搜索缩短目录，Button 留 2 项，其余三个页面各留 1 项。两轮中位数中，Button 分配从完整目录的 0.89 降到 0.38 MB/帧，Slider 从 1.15 降到 0.85，Tree 从 1.78 降到 1.45，快速 CommandBar 从 0.65 降到 0.35。Tree 仍有 66.3% CPU 和约 21 个 pass/帧。另用页面开关保留同一树和滚动范围，切到单列后 CPU 为 65.1%、分配 1.43 MB/帧，Metal pass 增至约 25 个。减少列内容并未同步减少渲染遍数。
3. 保持往返距离、滑块值域和悬停轨迹，把每段输入从 240 步加密到 480 步。实际约 109～114 次输入/秒，Slider、Tree 和快速 CommandBar 的 CPU 中位数分别为 41.8%、76.0% 和 47.5%。这些是数秒窗口内的平均占用，用户观察的瞬时峰值仍可能更高。

## 多保留一个段落宽度能省多少

用同一个仓库外原型程序对照。一个模式保留最近一次宽度，另一个模式保留最近两种宽度。两者都检查相同的文本、字体版本、段落样式和行内对象几何。每种交互交替运行三对，除缓存开关外条件相同。下表各格为三轮中位数，排版次数按整个活动窗口计。

| 交互 | 新段落排版，1 宽度 → 2 宽度 | 第二个宽度复用次数 | 进程 CPU，1 宽度 → 2 宽度 | 托管 MB/帧，1 宽度 → 2 宽度 |
| --- | ---: | ---: | ---: | ---: |
| Button 点击 | 1,620 → 600 | 1,037 | 46.3% → 43.9% | 0.889 → 0.886 |
| Slider 拖动 | 3,125 → 240 | 2,885 | 34.3% → 34.7% | 1.145 → 1.129 |
| Tree 滚动 | 14,417 → 1,340 | 13,077 | 72.3% → 71.3% | 1.784 → 1.749 |
| CommandBar 快速跨项 | 973 → 0 | 973 | 45.6% → 45.6% | 0.649 → 0.647 |

保留两个宽度避免了 Slider 约 92%、Tree 约 91% 的新段落排版。Tree 三对 CPU 都下降，中位数差约 1.0 个百分点，其余三项的配对 CPU 变化方向不一致。原型可能为每个活跃段落多保留一个原生布局对象，本轮未测其常驻内存峰值。这个缓存适合处理已确认的宽度反复切换。降低整页 CPU 还需要减少场景回放、几何登记和绘制。

## 浏览器如何滚动，以及 Scoop 的优化顺序

Chromium 的滚动偏移保存在属性树中。满足合成条件时，滚动或部分视觉动画可以跳过布局、预绘制和绘制，合成线程移动已有内容。新显露或失效的瓦片仍需光栅化。WebKit 的 macOS 溢出滚动节点同样有专门的滚动树和图层位置更新路径。修改文字、几何、遮挡、透明效果时，相应的工作仍须执行。本次 Chrome 的 Tree 滚动零布局，以及有计数文本的 Button 每次点击一次布局，直接体现了这种差别。[Chromium 渲染流水线](https://developer.chrome.com/docs/chromium/renderingng-architecture) · [Chromium 合成器和瓦片](https://chromium.googlesource.com/chromium/src/+/HEAD/cc/README.md) · [WebKit macOS 溢出滚动节点](https://github.com/WebKit/WebKit/blob/main/Source/WebCore/page/scrolling/mac/ScrollingTreeOverflowScrollingNodeMac.mm)

按这次采样，建议依次验证三处改动。

1. **公共帧路径。** 对仍然有效的布局子树，跳过重复选择和依赖登记。位置、裁剪、层叠顺序和交互内容都稳定时，复用已提交的绘制、命中与无障碍几何。先用固定重绘的 Button 页面验证，目标是减少每帧 510 次节点遍历和 233 次缓存几何回放，再复跑 77 页。[选中布局遍历](../../src/scoop.ui/src/layout/finish.scoop#L4) · [输入与语义回放](../../src/scoop.ui/src/layout/scene_cache.scoop#L91)
2. **Tree 和可滚动容器。** 将视口平移和稳定行内容分开。只更新新露出的行和发生状态变化的吸顶项，命中、键盘焦点和无障碍边界随当前视口移动。Scoop 已有记录 Drawing 和可选的瓦片缓存，可以先在 Tree 正文试用，比较约 21 个 Metal pass、每帧 GPU 时间和像素缓存内存，再决定缓存粒度。[现有 Drawing 与瓦片绘制](../../src/scoop.ui/src/paint/layer.scoop#L34)
3. **组件的局部失效。** 隔离 Button 示例的计数订阅，悬停配色复用 CommandBar 的宽度与溢出计划，Slider 的数值读数和滑轨仅更新受变化影响的部分。优先把第二个段落宽度留给实测反复试宽的文本，并比较原生常驻内存。

复测时把 CPU 毫秒/呈现帧、帧率、托管 MB/帧与 GPU 时间放在一起，并复查未变文字的排版次数、同一滑块值和树滚动位置。单项优化应同时保持缩放、字体和主题切换后的尺寸、输入命中、吸顶以及键盘和无障碍操作正确。

## 内置组件覆盖

源码盘点覆盖 `scoop.ui.component` 的 114 个公开组件类，其中 109 个直接继承 Component，4 个继承 Element，1 个继承 ApplicationElement。函数组合和私有绘制元素归入其所属控件。另核对了样式库的 Styled、托盘库的 NativeTrayIcon 和桌面伴生库的应用与窗口入口。原生菜单、文件对话框和托盘的操作由系统承接，下面的 Gallery 帧数据仅对应实际挂载的页面。

| 类别 | 公开组件类 | 优先检查的工作 |
| --- | --- | --- |
| 容器、滚动和材质（14） | Absolute、AspectRatio、Column、Flex、FlexGrid、Frame、GlassEffectContainer、Grid、Row、ScrollArea、Stack、VirtualList、Wrap、Resizable | 已有节点布局和视口缓存，优先减少有效子树的收尾遍历和滚动回放。 |
| 文字、图形和内容（23） | Alert、Attachment、AttachmentGroup、Avatar、Badge、Bubble、Card、EmptyState、Icon、ImageView、Item、ItemGroup、ItemSeparator、Kbd、Label、Marker、Message、PathView、SelectableStyledText、Separator、SvgView、Trace、Typography | 复用段落、样式和绘图记录。Avatar 的 pass 数适合单独捕获。 |
| 操作、选择、输入及字段（23） | Button、ButtonGroup、Checkbox、ColorPicker、DatePicker、Field、FieldError、FieldLabel、FieldSeparator、FieldSet、FieldStack、FieldText、Input、InputGroup、InputOtp、NumberBox、RadioGroup、Slider、Switch、Textarea、TimePicker、Toggle、ToggleGroup | 区分外观、数值、字体与尺寸失效，保留真实命中几何。 |
| 命令、菜单与弹层（18） | AlertDialog、Combobox、Command、CommandBar、ContextMenu、Dialog、DialogFooter、Drawer、DropdownMenu、HoverCard、Menubar、NavigationMenu、NavigationMenuLink、Popover、Select、Sheet、Toaster、Tooltip | 优先验证稳定命令宽度。弹层开关、位置和焦点分别需要定向输入。 |
| 导航、披露及动效（19） | Accordion、Breadcrumb、Carousel、Collapsible、DocumentTabs、Pagination、Progress、Sidebar、SidebarBadge、SidebarGroup、SidebarInput、SidebarMenu、SidebarMenuAction、SidebarSkeleton、SidebarSubmenu、SidebarTrigger、Skeleton、Spinner、Tabs | 几何动画与颜色、透明度动画分开计数。页签正文的保留策略会影响挂载量。 |
| 数据、集合与业务组合（10） | Calendar、Chart、DataTable、GridView、ListView、MessageScroller、Questionnaire、Table、TableColumnResize、Tree | 复用行、列轨道与数据投影，复查可见窗口和提示文字的开销。 |
| 桌面原生入口（7） | NativeApplicationMenuBar、NativeContextMenu、NativeFileButton、NativeMenuButton、NativeWindowMenuBar、WindowChrome、WindowControls | 以原生菜单、窗口事件及更新回调为边界，未做独立性能回放。 |

77 个页面包括 72 个组件页、1 个材质页及 4 个应用组合。首个页面预热约 1.1 秒，随后每次切页等待 500 ms，再请求至少 12 个呈现帧。初次挂载、页面切换不计入。发行库共记录 924 帧。另一次带计数的扫描中 Skeleton 自带的动画多呈现 1 帧，共 925 帧。每页新建布局和公共段落排版均为 0，仍会遍历 398～970 个已选布局节点/帧。发行库每帧消耗 2.06～7.86 ms 进程 CPU 时间，77 页的中位数为 4.26 ms。主动请求重绘用于比较每帧成本，平时静止 CPU 需要另测。下表是一次短扫描，适合选择后续定向交互，未逐项回放每个控件的全部手势和主题。

<details>
<summary>77 个页面的固定重绘基线</summary>

| 页面 | CPU ms/呈现帧 | 托管 MB/呈现帧 | Metal pass/呈现帧 | 每帧遍历的选中布局节点 |
| --- | ---: | ---: | ---: | ---: |
| Settings app | 4.14 | 0.80 | 2 | 733 |
| Workspace app | 5.15 | 0.69 | 5 | 588 |
| Data app | 4.40 | 0.81 | 6 | 661 |
| Conversation app | 4.89 | 0.75 | 12 | 716 |
| Liquid Glass | 4.30 | 0.84 | 16 | 688 |
| Button | 2.66 | 0.57 | 4 | 510 |
| NumberBox | 3.85 | 0.59 | 2 | 499 |
| TimePicker | 3.76 | 0.53 | 2 | 485 |
| ColorPicker | 4.44 | 0.94 | 2 | 593 |
| CommandBar | 4.32 | 0.52 | 4 | 484 |
| DocumentTabs | 3.16 | 0.62 | 4 | 518 |
| ListView | 3.30 | 0.70 | 2 | 484 |
| GridView | 4.30 | 0.82 | 2 | 752 |
| Input | 4.32 | 0.73 | 4 | 497 |
| Checkbox | 4.66 | 0.57 | 3 | 489 |
| Badge | 3.14 | 0.46 | 4 | 450 |
| Spinner | 3.31 | 0.45 | 2 | 409 |
| Card | 3.08 | 0.49 | 2 | 456 |
| Separator | 3.71 | 0.42 | 2 | 398 |
| Aspect Ratio | 2.65 | 0.43 | 2 | 405 |
| Alert | 4.22 | 0.46 | 2 | 455 |
| Empty | 4.28 | 0.47 | 2 | 454 |
| Avatar | 7.86 | 0.81 | 56 | 683 |
| Skeleton | 2.36 | 0.46 | 2 | 445 |
| Progress | 2.36 | 0.48 | 2 | 439 |
| Typography | 3.91 | 0.76 | 2 | 585 |
| Kbd | 4.42 | 0.51 | 2 | 477 |
| Label | 4.22 | 0.49 | 2 | 434 |
| Button Group | 4.64 | 0.52 | 2 | 476 |
| Item | 4.34 | 0.64 | 6 | 606 |
| Switch | 3.33 | 0.56 | 10 | 452 |
| Toggle | 3.59 | 0.48 | 4 | 455 |
| Input OTP | 4.57 | 0.67 | 4 | 449 |
| Radio Group | 4.98 | 0.53 | 4 | 487 |
| Toggle Group | 5.58 | 0.58 | 8 | 527 |
| Slider | 4.37 | 0.74 | 4 | 497 |
| Textarea | 3.27 | 0.59 | 4 | 432 |
| Input Group | 4.12 | 0.63 | 2 | 530 |
| Field | 4.61 | 0.79 | 2 | 762 |
| Direction | 3.39 | 0.53 | 2 | 457 |
| Scroll Area | 4.29 | 0.77 | 2 | 665 |
| Collapsible | 4.38 | 0.53 | 2 | 473 |
| Accordion | 5.12 | 0.58 | 4 | 516 |
| Tabs | 3.82 | 0.57 | 4 | 517 |
| Breadcrumb | 3.54 | 0.52 | 2 | 499 |
| Pagination | 3.92 | 0.61 | 2 | 561 |
| Popover | 3.89 | 0.48 | 2 | 450 |
| Tooltip | 3.93 | 0.56 | 4 | 485 |
| Hover Card | 4.26 | 0.47 | 2 | 404 |
| Dialog | 4.57 | 0.49 | 2 | 422 |
| Alert Dialog | 3.19 | 0.47 | 2 | 401 |
| Sheet | 3.70 | 0.50 | 2 | 439 |
| Dropdown Menu | 3.82 | 0.53 | 2 | 488 |
| Context Menu | 5.04 | 0.49 | 2 | 425 |
| Menubar | 4.98 | 0.50 | 4 | 456 |
| Select | 3.67 | 0.55 | 4 | 526 |
| Command | 4.27 | 0.71 | 4 | 654 |
| Combobox | 4.62 | 0.66 | 2 | 531 |
| Navigation Menu | 4.79 | 0.49 | 4 | 460 |
| Resizable | 5.12 | 0.62 | 2 | 471 |
| Carousel | 4.46 | 0.53 | 4 | 499 |
| Drawer | 3.98 | 0.48 | 2 | 424 |
| Sidebar | 5.05 | 0.76 | 7 | 675 |
| Toast | 3.48 | 0.50 | 2 | 485 |
| Calendar | 4.34 | 0.67 | 2 | 691 |
| Date Picker | 4.73 | 0.62 | 2 | 541 |
| Table | 4.99 | 0.62 | 2 | 554 |
| Data Table | 4.85 | 0.88 | 5 | 725 |
| Tree | 5.41 | 0.95 | 20 | 970 |
| Chart | 3.52 | 0.56 | 3 | 497 |
| Message Scroller | 4.33 | 0.65 | 6 | 543 |
| Bubble | 4.56 | 0.55 | 2 | 530 |
| Message | 4.12 | 0.57 | 6 | 541 |
| Marker | 3.74 | 0.50 | 2 | 471 |
| Attachment | 2.06 | 0.65 | 4 | 642 |
| Trace | 3.70 | 0.56 | 3 | 545 |
| Questionnaire | 3.85 | 0.56 | 6 | 539 |

</details>

Avatar 在这个窗口里每帧有 56 个 Metal pass，Tree 有 20 个，Liquid Glass 有 16 个。三页测量时均复用了布局。Avatar 的裁剪与图层、Tree 的行内容以及玻璃的背板效果应分别用 GPU 捕获定位。Chart 已按几何版本保留基础绘图，轴标签或空数据文本的重新排版应在数据或提示变化时单独计数。Calendar 已按锚点及选项复用页，DataTable 已保留查询排序和列轨道结果，ListView、GridView 等使用按需条目。优先在这些既有边界上验证失效条件。[Avatar 实现](../../src/scoop.ui.component/src/content/avatar_ink.scoop) · [Chart 图层](../../src/scoop.ui.component/src/chart/ink.scoop#L329) · [Calendar 页缓存](../../src/scoop.ui.component/src/calendar/control.scoop#L62) · [表格轨道](../../src/scoop.ui.component/src/table/tracks.scoop#L20)

可复测的探针、Chrome 对照页和实验补丁打包在仓库同级的 `scoop-work/ui-component-cpu-20261205.jILsVN/gallery-cpu-repro.zip`。逐轮日志在同目录 `logs/`，Instruments 原始采样在 `traces/`。发行库计时、计数版和采样版分别运行。准备探针时与编译并行的校准轮次未计入 CPU 表。其他操作系统、其他主题和实际机器上的瞬时峰值需要使用相同口径另行测量。[已有 Gallery 测量入口](README.md) · [12 月 1 日的历史对照](GALLERY-BASELINE-COMPARISON-2026-12-01.md)
