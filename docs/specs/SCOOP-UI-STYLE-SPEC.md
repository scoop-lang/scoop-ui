# Scoop 公共 UI 样式规范

日期：2026-11-04。状态：graphics 滤镜／图层、公共 Style、主题绘图、基础控件消费、完整展示及宿主／后台下载组合已完成原有 macOS 验证，见 [UI 实施记录](../ui/PROGRESS.md)。新增场景与纯绘图分离按[基础交互实施记录](../ui/foundations/PROGRESS.md)验收；各批验证 aarch64，全部功能完成后再统一验证 x86_64，Windows 后续。分批范围见 [UI 设计](../ui/DESIGN.md)。

## 1. 分层与接入

生产 Scoop 源码不限定 Darwin，也不包含 OS native 代码或平台判断；键盘、文本服务、字体和呈现均依赖基础库的公共合同。Web 的 wasmgc 目标与原生宿主共用 shadcn、macOS、Fluent、Material、Liquid Glass 的主题源码。平台专用取色与 AppKit 依赖只在相应平台启用。Web Gallery 使用相同目录、模型、页面与内嵌资源，宿主提供窗口作用域和可取消的定时等待。

`scoop.ui.style` 是独立普通 Cone，依赖实际使用的 ui、graphics、graphics.text、surface 及 core／std／platform。它定义[公共主题绘图与几何协议](SCOOP-UI-THEME-SPEC.md)、视觉状态、语义颜色／字体／尺寸／动画参数，同时提供通用 Style、外框装饰和内容效果的 UI 应用方式。graphics 提供绘图、滤镜与图层；ui 只提供挂载、State／Props、布局、输入和作用域，不依赖或识别 style／component。控件库负责交互和 ButtonStyle／CheckboxStyle 的明确局部覆盖，向主题提交类型化视觉状态并消费同一几何与绘图。主题合同不在 component 中定义。

文字继续使用 `scoop.graphics.text` 的 TextStyle／SpanStyle、ParagraphStyle；Theme 的公共 typography 也直接使用这些类型，Style 不定义另一套字体、段落或文本继承模型。第三方完全自绘组件和基础控件使用同一公开适配，没有专用 View 分支、控件节点或效果注册入口。

Linux GNU 与 macOS 共用这些协议及实现；Wayland 和 X11 通过 GLES RenderTarget 执行相同的装饰、效果和绘图缓存。资源相容性仍由 graphics context 决定，系统字体由 Fontconfig／FreeType 提供。

`styled(content, style = style(), key = ViewKey.Position)` 始终建立相同具体类型的普通组件／元素及单个内容子项，包括空 Style。更新只替换 Props；在相同 key 和类型下，从无效果到有阴影、阴影移除、参数或效果顺序改变，都保留内容的实例和 State。调用者改变 content 自身的 key／类型时继续执行正常重挂载规则。

第三方 Element 可在 onMount 中 `scope.resource { StylePainter() }`，在 scene 中调用公共 `StylePainter.scene(context, style, content)`；也可提供显式局部 bounds。回调接收隔离后的 SceneContext，可提交 draw 块并调用 children。StylePainter 同时保留独立的 paint(Canvas, Rect, Style, direction = LayoutDirection.Ltr, content) 入口，供真实离屏组合使用。隔离复用通用 SceneContext.withState／Canvas.withState，不访问 UI 内部节点。回调借用不能逃出作用域。

`StylePainter.scene(context, style)` 和显式指定边界的 `scene(context, bounds, style)` 在背景与边框之间按正常顺序呈现子项一次。样式中的内容裁剪和滤镜作用于这些子项，与在内容回调内调用 `children()` 一致。

## 2. 描述与参数

Style 是普通不可变、可复用的完整描述 class，经 Props 传递，不拥有需要调用方 close 的 native 对象。主题的局部输入使用 StyleOverride，只替换明确指定的属性；StyleValue<T>.Inherit／Set 区分继承和显式清除。覆盖在最终几何计算前解析，具体协议见主题规范第 3 节。

公开构造与派生入口采用以下接收者签名，均同步执行 configure 一次并返回独立描述：

```scoop
style(configure: StyleBuilder.() -> Unit = {}): Style
Style.copy(configure: StyleBuilder.() -> Unit = {}): Style
styleOverride(configure: StyleOverrideBuilder.() -> Unit = {}): StyleOverride
StyleOverride.copy(configure: StyleOverrideBuilder.() -> Unit = {}): StyleOverride
```

Style／StyleOverride 及两个 builder 的构造器仅供库内部使用；Style.withBackground／withBorder 由 copy 配置替换。copy 以原值初始化全部字段，空块保留原配置。内部几何计算仍可直接生成同一种完整值，不另设结果或执行通路。

StyleBuilder 公开七个可写属性：`background: Paint? = None`、`border: Border? = None`、`corners: Corners = Corners.all(0.0)`、`boxShadows: Array<BoxShadow> = []`、`contentEffects: Array<ContentEffect> = []`、`clipContent: Boolean = false`、`glass: GlassMaterial? = None`。Style 公开对应只读值。StyleOverrideBuilder 的同名属性分别包装为 `StyleValue<对应类型>`，全部默认 Inherit；StyleOverride 保存对应只读覆盖值。

StyleOverrideBuilder 另有与七个属性同名的设置方法，例如 `background(value: Paint?): Unit`、`border(value: Border?): Unit`、`contentEffects(value: Array<ContentEffect>): Unit`、`glass(value: GlassMaterial?): Unit`，都只把同一个槽写为 Set(value)。显式把该属性赋为 StyleValue.Inherit 恢复继承；`border(None)` 表示清除边框，`glass(None)` 表示清除材质。效果数组整体替换并保持顺序，不把读取未指定覆盖伪装成某个完整默认值。

发布后修改被捕获的 builder 不改变结果；Array 元素槽及效果描述不可变，可以共享。回调失败直接抛错，不发布部分结果，不创建 painter、滤镜、窗口或资源作用域。数值和 Paint 合法性继续在本规范已有的几何／绘图边界检查，配置入口不重复这些检查。

`StyleOverride.then(next)` 有序组合覆盖：next 中的 Inherit 保留前一覆盖，Set 替换对应属性，包括显式 None 与完整效果数组。组合结果仍是覆盖描述，之后才对当前主题 resolve，不冻结旧主题。控件的普通／hover／pressed／focus／disabled 局部外观复用这个操作，再把结果交给主题计算几何。

主题 InteractionVisual 的焦点输入为 `focusVisible`；InteractionStyles.focused 也以此判定是否应用。逻辑焦点继续由 UI／Surface 持有，样式层不记输入设备，失焦、指针聚焦及显式指示策略使用同一公共结果。

| 输入 | 合同 |
| --- | --- |
| background | 可选 graphics Paint 填充，复用颜色／渐变描述；其 PaintingStyle 必须为 Fill |
| border | 可选 Border.Physical／Logical，四边分别提供 BorderEdge(width, color)，沿外框向内占用像素；不增加布局尺寸 |
| corners | Corners.Physical／Logical，四角椭圆半径，应用于背景、边框、外框阴影和显式内容 clip |
| boxShadows | 有顺序的 `Array<BoxShadow>`，每项含 offset、sigmaX／sigmaY、color |
| contentEffects | 有顺序的 `Array<ContentEffect>`，首批为 Blur、DropShadow、Glow |
| clipContent | 默认 false；开启后把最终内容效果输出裁到外框轮廓，同时限制该作用域内的子输入几何 |
| glass | 可选、资源无关的玻璃材质，在阴影之后、背景填充之前处理当前下层；轮廓使用同一 corners |

BorderEdge 的 width 缺省为零、color 缺省为透明。Border.Physical 接收 BorderEdges(left, top, right, bottom)；Border.Logical 明确接收 start／top／end／bottom。Border.all(width, color) 是四边相同的便利构造。resolve(LayoutDirection) 返回物理 BorderEdges，其 insets 提供实际四边宽度。Corners.Physical 接收 graphics.CornerRadii；Corners.Logical 使用 topStart／topEnd／bottomEnd／bottomStart 的 Size，all(radius) 构造四角相同的圆形半径。物理与逻辑字段不混用，Style／StyleOverride 只有一份 border 和 corners 配置。

StylePainter.scene 使用 SceneContext.layoutDirection，独立 paint 使用显式 direction 参数，先解析逻辑边和角，再进入 graphics.RoundedOutline。四边内缩、归一化圆角和边框环形区域统一计算；背景、clip、shadow 与 focus 使用相同外轮廓。不同颜色的边在共享接合处只合成一次覆盖率，半透明接缝不能加深或漏出细缝。颜色分区覆盖内圆角区域，不能仅用四个矩形或相互覆盖的描边。边框依旧不自动占用布局空间。

sigmaX／sigmaY 是 Gaussian 标准差，offset、边框宽度、圆角和 bounds 都是局部逻辑单位。有限性、非负尺寸和颜色沿 graphics 合同检查；不把半径冒充 sigma，不预乘 DPI。零 sigma 合法。Style 没有隐式 padding，布局留白由控件／容器的显式布局输入决定。

BoxShadow 沿填满的圆角外框 alpha 生成，与 background 是否存在、是否透明以及子内容形状无关。DropShadow 沿真实子树 alpha 生成，带原内容；不是外框的另一种写法。两者都不提供首批未实现的 spread／inset 语义。

Glow(sigmaX, sigmaY, color) 等价于零 offset 的带源 DropShadow：对源 alpha 模糊后用 color 着色，再将原内容以 SrcOver 合成到光晕上。color.alpha 决定光晕不透明度，没有另一个不明单位的 strength，也不默认采用加色或 HDR。文字直接以实际 glyph 绘图结果为源，无需转 Path；透明图片、行内对象和子组件采用相同通路。

Styled 的单内容入口为 `styled(content: View, configure: StyledBuilder.() -> Unit = {}): View`。StyledBuilder 提供 style: Style = style()、key: ViewKey = Position，并提供返回 Unit 的 style(StyleBuilder.() -> Unit) 成员；嵌套配置基于当前 Style.copy，完整赋值替换。构造器内部化，入口只产生现有 StyledProps／Styled 的 View 描述，保留空样式包装；不运行内容、创建 painter 或挂载组件。配置执行一次、异常直接传播，发布后修改 builder 不改变已产生的输入。

## 3. 绘制、布局与输入

同一装饰节点依次执行：

1. 按数组顺序绘制各个外框阴影，后项覆盖前项。
2. 绘制圆角背景填充。
3. 绘制一次完整内容子树，按 contentEffects 的顺序处理；clipContent 为 true 时将最终输出裁到圆角外框。
4. 绘制向内的边框，保持边缘清晰。

本节点的内容效果只处理第 3 步，不处理自己的背景、外框阴影和边框；嵌套子节点的装饰属于该子树实际内容，因此会被处理。若要对完整装饰卡片做 blur，用外层 styled 包住它。内容回调发生一次，不为每种效果重画子树或重复放置 InputArea。

`[Blur(a), DropShadow(b)]` 表示先模糊内容，再根据模糊结果投影；`[DropShadow(b), Blur(a)]` 则将原内容与阴影一起模糊，结果不同。图层以透明黑开始，普通组合使用 SrcOver。空效果列表直接绘制内容，不分配效果图层。

clipContent 是滤镜输出 clip；Skia 可以读取输出所需的外围样本。若希望先裁内容、再让光晕向外扩展，可将带 clipContent 的内层 styled 作为外层 glow 的内容。该节点外框阴影不受自身 clipContent 截断，但仍受祖先 clip／目标范围限制。整个装饰也要裁剪时，由更外层的显式 clip 负责。

styled 把同样的约束传给唯一子项，原点放置，并原样返回其 LayoutMetrics（尺寸及两条可选基线）。效果像素不会扩大测量、基线、子项位置或点击范围；styled 不额外创建 InputArea。显式 clip 使用实际 Canvas 的同一 Path 几何，最终命中仍由 Surface 成功提交的 placement 决定。

图层不使用布局矩形作隐式 clip／crop，也不把阴影向外扩展当成布局 padding。盒阴影的源只有已知的外框轮廓，须把该源范围传给 graphics 的 saveLayer bounds 提示，避免按祖先视口分配中间纹理；不同颜色边框的中间层同样使用其实际边框范围。提示不裁掉滤镜向外扩展的输出。内容子树的源范围未知时继续省略提示，不能以父布局矩形截断文字或子项效果。背景矩形大小为零时不绘制该外框装饰，子内容仍遵循其正常绘制合同。有限目标／祖先 clip 可以裁掉效果，调用方需通过布局明确留出可见空间。

## 4. 资源、更新与动画

StylePainter 是实际 Element 拥有的 Closeable 缓存，通过 ComponentScope 登记一次。它保留当前参数对应的滤镜和必要轮廓，参数未变复用；新结果完整构造后替换，及时关闭旧对象。失败关闭本次临时结果，旧缓存保持可清理。卸载、原生窗口关闭和异常退出沿正常 scope 路径释放，不把历代滤镜逐帧追加进 scope。

StylePainter 的一个 scene／paint 回调结束前，不能重入同一 painter 或关闭它；这些调用报告状态错误。另一个 painter 可在内容回调内正常嵌套，Canvas／SceneContext 隔离各自借用，回调抛错后恢复原状态。

首批不缓存子树图像或显示列表。每个真实帧重画当帧内容，filter／轮廓缓存不代替内容更新，因此文字、透明图像替换、子项 State 和动画不会因为 Style 引用不变而滞后。未来若有实际需求增加像素缓存，失效必须包含内容、尺寸、DPI、效果参数与子项动画，不能只比较 Style。

静态样式没有时钟、timer、轮询或 UI 更新任务。资源存在本身不请求帧。参数动画由所属 Element 的 Surface Animatable 驱动，在 update／输入中设置真实变化的目标，在 scene／draw 读取已采样值交给 StylePainter；不在 scene／draw 重启动画，不要求每帧写 State 或重建父组件。普通 styled 的外部 Style 变化通过 Props 进入。

动画完成、暂停、取消、隐藏及卸载遵守既有 Surface 停帧合同。稳定区间同时停止逻辑更新、测量／绘制、平台帧需求和 GPU 提交；只检查画面相同不足以验收。替换滤镜不会引入额外驱动器。

## 5. 主题实现与验证

五套可切换的自绘主题由独立 scoop.ui.style.macos／material／fluent／shadcn／liquidglass 实现，同一套公共协议覆盖表面、Checkbox 标记、Radio 标记和 Scrollbar。geometry 方法不依赖 Canvas；ThemePainter 的绘图只需要 Canvas、同一几何和普通视觉数据，资源由 scope 登记的可替换缓存拥有。完整主题来源、覆盖、几何和展示验收见[主题规范](SCOOP-UI-THEME-SPEC.md)，这些能力纳入本期。

### 5.1 效果验证与后续

普通行为放在本 Cone 的 scoop.test，使用真实 RasterSurface 及必要的 Metal／UI 组合：

- 对照圆角外框阴影与稀疏内容 alpha 阴影；文字、透明图像和带子装饰的 subtree glow／blur。
- 有序组合的不同像素、边框与背景顺序、源范围外的像素、显式 clip、零参数、透明颜色及一次 DPI。
- 无效果／有效果双向切换保留组件实例、State、尺寸、基线和输入区域；子项动画或内容变化即时反映。
- Surface 参数动画的真实帧与最终值，完成／暂停／取消／隐藏／卸载后逻辑及底层帧需求停止。
- 缓存复用、替换、构造／绘制异常、卸载和原生窗口关闭，确认资源及时释放。

背景毛玻璃与自定义折射使用 `Canvas.drawBackdrop`。StylePainter.scene／paint 可通过可选 backdrop 参数借用 ImageFilter，在外框阴影之后、背景填充之前按同一圆角轮廓合成。Style 保存可复用的描述，资源由调用方管理。

带整体透明度的玻璃组件可在 SceneContext.withState 中先调用 saveBackdropLayer(opacity)，再使用同一个 StylePainter.scene 绘制背景效果与前景子项。该组继承下层并在退出时插值完整结果，不把下层再次 SrcOver；StylePainter 自己不创建隐式跨层采样或动画。只需在组进入时处理一次下层时，也可使用 saveBackdropLayer 的 backdrop 参数，并在随后呈现清晰内容。两种写法复用 `Canvas.saveBackdropLayer` 的采样边界。

## 6. 可复用玻璃材质

`glassMaterial(configure: GlassMaterialBuilder.() -> Unit = {}): GlassMaterial` 产生不可变、资源无关的光学描述。GlassMaterial 构造器内部化，提供 `copy(configure)`；builder 发布快照后不再影响已有材质。字段为 `blurSigma: Double = 8.0`、`refraction: Double = 8.0`、`edgeWidth: Double = 16.0`、`saturation: Double = 1.1`、`tint: Color = Color(1.0, 1.0, 1.0, 0.16)`、`highlight: Color = Color(1.0, 1.0, 1.0, 0.36)`。前三个量为局部逻辑长度，有限非负；refraction 表示每轴采样位移的保守上界，edgeWidth 是从外轮廓向内衰减的反光与折射范围。saturation 为有限非负倍率，1 保持原饱和度。颜色遵守 graphics 的 sRGB 合同。

StylePainter 使用同一归一化 RoundedOutline 处理四个物理椭圆角，先对下层作 Gaussian blur，再按边缘法线偏移采样，调整饱和度、合成 tint，并绘制定向边缘反光。refraction 或 edgeWidth 为零时不位移；blurSigma 为零时不建立 blur 节点。反光保持采样 alpha，染色按普通预乘 SrcOver 合成；随后绘制的 background、前景、子项与边框不经过背景滤镜。材质本身不建立内容裁剪，clipContent 保持原合同。

`style.glass` 与显式借用的 StylePainter backdrop 参数不能同时提供，冲突在绘制前报告参数错误。None 清除材质及其当前滤镜缓存。材质由 StylePainter 内部的一个当前参数缓存管理：参数与轮廓不变时复用程序和滤镜；变化时先完整构造新结果，再替换并关闭旧滤镜。程序、滤镜与轮廓随 painter 关闭，不缓存背景像素。错误参数、空尺寸、重入、跨线程和关闭后使用沿既有样式与 graphics 边界处理。静态材质不请求后续帧。

## 7. 连续融合的玻璃轮廓

`GlassEffectPainter` 为 owner 线程的 Closeable 资源，提供 `paint(canvas, outlines: Array<RoundedOutline>, material: GlassMaterial, blendRadius: Double = 24.0)` 及对应 `scene(context, outlines, material, blendRadius)`，只绘制背景。调用者随后绘制清晰前景。另有相同参数位置的 `fill: Color` 重载，以实体色绘制同一融合轮廓，不读取下层，供减少透明度等实际适配使用。

每个轮廓按已有圆角规则归一化。blendRadius 为有限非负的局部逻辑长度，0 表示普通并集；大于 0 时，按声明顺序对轮廓的带符号距离使用局部平滑并集，邻近轮廓形成连续的连接、法向和折射边缘。统一遮罩内只处理一次下层，重叠区域不重复增加染色或 alpha。距离场由当前几何和 SkSL 计算，经 Canvas.drawBackdrop 的 shader 遮罩入口合成；不读回背景、不在 CPU 上把轮廓采样为像素或 Path。边缘覆盖率按实际像素变换换算，DPI 仅应用一次。

空集合或空轮廓不绘制。painter 只保留当前轮廓数量的程序及当前参数的滤镜／遮罩，参数不变时复用，替换和关闭时释放旧资源。光学和实体填充共用几何，实体模式不创建背景滤镜。静态 painter 没有帧需求，调用返回后不留下 clip 或图层状态，也不改写 UI 输入几何。
