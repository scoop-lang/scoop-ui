# Scoop 文本排版库规范

wasm32 GC 使用同一份 SkParagraph、SkShaper、HarfBuzz 与 ICU，应用以字体字节显式构建字体集合，使用 FreeType 解析。排版、字形回退、基线、绘制、命中与选区遵守下文的坐标和标量索引合同。该目标不提供原生文件路径、系统字体枚举及变化监控。调用者负责按依赖关系显式关闭资源。

日期：2026-11-03。状态：原有独立文本能力及 UI 接入已完成 macOS aarch64 实施和 x86_64 补验，包括字体、StyledText／TextSpan／SpanStyle、Paragraph／TextLayout、行内对象及文字绘制查询。原有 x86_64 使用 Apple Silicon 上的 Rosetta，范围见 [UI 实施记录](https://github.com/scoop-lang/scoop/blob/main/docs/ui/PROGRESS.md)；第 6.1 节新增导航按[基础交互实施记录](https://github.com/scoop-lang/scoop/blob/main/docs/ui/foundations/PROGRESS.md)先验证 aarch64。取舍、迁移和调研依据见 [文本排版设计](https://github.com/scoop-lang/scoop/blob/main/docs/graphics/text/DESIGN.md)。UI 接入见 [UI 规范第 7.5 节](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-UI-SPEC.md#75-公共文本接入)。

## 1. 定位与依赖

`scoop.graphics.text` 是普通 Scoop Cone，负责富文本内容、字体来源、shaping、段落排版及文字／行内对象的几何查询。直接绘图程序和 UI 控件使用同一套公共能力。它依赖实际使用的 core／std／platform 和 `scoop.graphics`，不依赖 window、surface、ui 或控件库。

Cone 名称为 `scoop:scoop.graphics.text`，公共 package 为 `scoop.graphics.text`，源码目录为 `src/scoop.graphics.text/`。命名上属于 graphics 的文本排版领域，编译单元仍独立；依赖、导入和 internal 可见性遵守普通 Cone 规则，共享名称前缀不产生跨 Cone 内部访问权。`scoop.text` 是 scoop.std 已有的文本处理 package，负责字符串操作、数值文本转换和 Hex，见[标准库规范](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-STDLIB-SPEC.md)；其含义和现有 API 保持。

| 层 | 目标职责 |
| --- | --- |
| `scoop.graphics` | 几何、颜色、Canvas、Paint、Path、Image、绘图目标及 native 绘图接入 |
| `scoop.graphics.text` | 字体、StyledText／TextSpan、样式、Paragraph、TextLayout、行内对象排版及 Canvas.drawText 扩展 |
| `scoop.surface` | 窗口呈现、帧、动画、区域输入；caret 只接收局部 Rect |
| `scoop.ui.text` | `scoop.ui` Cone 内的公共文本适配包，连接段落排版与正常子组件测量／放置 |
| `scoop.ui.component` | Label、Button 等控件的外观、交互及使用入口 |

绘制扩展定义在 graphics.text，因此依赖保持 `scoop.graphics.text → scoop.graphics`；graphics 不引用 TextLayout。`scoop.ui.text` 不另建 Cone，也不提供现成控件。UI 框架使用 graphics.text 的地方声明直接依赖；独立绘图程序无需引入 UI 或 Application。

文本算法继续采用当前固定版本的 SkParagraph、HarfBuzz 与 SkUnicode，系统字体发现继续复用 CoreText／DirectWrite／Fontconfig。拆分不要求新的文本引擎、语言语法、编译器处理、runtime ABI 或插件协议。

macOS 和 iOS 使用 Skia Apple Unicode，以 Core Foundation 的分词、断行和字素行为为准，允许随系统更新。双向算法使用 Skia 配套的 ICU Bidi 子集。iOS 设备和模拟器各自使用相应 SDK 构建 arm64 Skia 静态库，Ganesh 使用 Metal，系统字体来自 CoreText。其他当前目标沿用 ICU 后端。公开文本偏移在各平台都以 UTF-8 字节计。

当前实施批次先以 macOS aarch64 的 CoreText 与真实离屏／Metal 绘图为验收目标，本期功能完成后统一补验 x86_64。拆分时一起移动已有的 DirectWrite 工厂及目标选择，避免保留两套文本所有权；Windows 的新增接入和运行验收留待后续。共享文本模型仍按本规范实现，目标平台的可用性以已交付的 Cone 源码和验证记录为准。

Linux GNU 阶段使用 Skia 的 Fontconfig／FreeType 字体工厂，并沿用同一 HarfBuzz、ICU、段落布局和 UTF-8 索引合同；字体文件、集合和布局继续由所属资源持有。系统字体依 Fontconfig 查询，不能假定 macOS 字体名称存在。集合创建时按 Fontconfig 的配置替换与默认规则解析 `sans-serif`、`serif`、`monospace`，保存匹配到的实际 family，之后的段落快照复用该选择。固定字体测试使用仓库已有字体输入，真实显示通过 GLES／EGL 的 Wayland 和 X11 Surface 验证；实施范围和结果见 [Linux GUI 记录](https://github.com/scoop-lang/scoop/blob/main/docs/linux-gui/PROGRESS.md)。

鸿蒙从公开的 `OH_Drawing_GetSystemFontConfigInfo` 读取字体目录、通用家族、别名、字重映射和语言回退组；使用同一固定 Skia 的 FreeType 读取实际字体。集合保存配置快照，创建时解析 sans-serif / serif / monospace，普通查询和绘图不重新扫描目录。缺字匹配按调用方 BCP 47 语言优先级、适用的系统回退组及实际字形覆盖选择，沿用 ICU 的语言 / script 解析；SDK 的 opaque 字体对象不与本库 Skia 类型混用。自定义字体登记、关闭 systemFallback、字体目录查询、TTC / 可变字体与 UTF-8 边界均遵守以下公共合同。必要配置或通用字体缺失报告 GraphicsException，不静默退回硬编码的实验字体文件。

本期支持段落内多字体／字号／样式混排，以及不可分割的行内图片和控件盒子。完整编辑文档、撤销、剪贴板系统接入、accessibility 树、分页、浮动元素和跨多行图文绕排不属于本库本期交付；文本位置、替代文字与选择几何则在本期有明确合同。

图文绕排、分栏与区域续排列为后续增强，现有内容模型的复用范围、SkParagraph 的边界及实施方向见 [文本排版设计第 8 节](https://github.com/scoop-lang/scoop/blob/main/docs/graphics/text/DESIGN.md#8-后续增强图文绕排分栏与区域续排)。本期的 Paragraph.layout(width) 仍表示固定宽度的段落排版，不提前加入区域流式排版参数或空实现。

## 2. 内容与样式

`StyledText` 是无 native 资源的不可变 class，保存基础 TextStyle 与有序 `Array<TextSpan>`。TextSpan 同样是不可变描述。两者通过接收者构造入口创建：

```text
fun styledText(configure: StyledTextBuilder.() -> Unit = {}): StyledText
fun textSpan(configure: TextSpanBuilder.() -> Unit = {}): TextSpan
fun textStyle(configure: TextStyleBuilder.() -> Unit = {}): TextStyle
fun spanStyle(configure: SpanStyleBuilder.() -> Unit = {}): SpanStyle
fun paragraphStyle(configure: ParagraphStyleBuilder.() -> Unit = {}): ParagraphStyle
```

配置块同步执行一次，返回独立描述，不创建字体、Paragraph、TextLayout 或 UI 资源。StyledText、三种样式描述及 builder 的构造器只供库内部使用；TextSpan 的原 text／span／inlineObject companion 工厂移除。String 输入的 Paragraph 便利构造仍生成同一个 styledText 描述，排版及绘图仍由显式入口执行。

StyledTextBuilder 与 TextSpanBuilder 继承同一个 TextChildrenBuilder，提供以下真实成员；全部返回 Unit，按调用顺序追加恰好一项：

| 成员 | 内容 |
| --- | --- |
| `text(value: String)` | 普通 String |
| `span(configure: TextSpanBuilder.() -> Unit = {})` | 局部 SpanStyle 与有序子片段 |
| `inlineObject(key: InlineKey, alternateText: String)` | 一个有稳定 InlineKey 的行内对象及其替代文字；两项均为必需参数 |
| `add(value: TextSpan)` | 追加已有的不可变片段，包括由 textSpan 创建的可复用内容 |

StyledTextBuilder 的 `style: TextStyle` 可写属性默认等于 textStyle()；TextSpanBuilder 的 `style: SpanStyle` 默认等于 spanStyle()。两者各自提供 `style(configure: TextStyleBuilder.() -> Unit)`／`style(configure: SpanStyleBuilder.() -> Unit)` 成员，基于当前样式配置，重复块累积、空块不重置；直接赋入完整 style 表示替换。空 styledText 生成空文本和完整默认样式，空 textSpan 不插入字符。

TextStyleBuilder 的可写属性、类型和默认值如下，TextStyle 公开相应只读值：

| 属性 | 类型 | 默认值 |
| --- | --- | --- |
| families | Array<String> | ["sans-serif"] |
| fontSize | Double | 14.0 |
| color | Color | Color.Black |
| weight | Int | 400 |
| width | Int | 5 |
| slant | FontSlant | FontSlant.Upright |
| locale | String | "" |
| letterSpacing | Double | 0.0 |
| wordSpacing | Double | 0.0 |
| lineHeight | Option<Double> | None |
| features | Array<FontFeature> | [] |
| variations | Array<FontVariation> | [] |

SpanStyleBuilder 为上述每个字段增加一层 Option，全部默认 None；因此 lineHeight 为 Option<Option<Double>>。SpanStyle 公开对应的只读覆盖值。ParagraphStyleBuilder 的可写属性为 `alignment: TextAlignment = TextAlignment.Start`、`direction: TextDirection = TextDirection.Ltr`、`maxLines: Option<Long> = None`、`ellipsis: String = "…"`，ParagraphStyle 公开相应只读值。

`TextStyle.copy(configure: TextStyleBuilder.() -> Unit = {}): TextStyle`、`SpanStyle.copy(configure: SpanStyleBuilder.() -> Unit = {}): SpanStyle` 与 `ParagraphStyle.copy(configure: ParagraphStyleBuilder.() -> Unit = {}): ParagraphStyle` 以当前完整值或覆盖值初始化配置，供主题、控件等跨 Cone 的嵌套样式继续修改；空块保留全部字段，包括 SpanStyle.lineHeight 的继承／清除／设置区别。它们分别与 textStyle、spanStyle、paragraphStyle 工厂共用一次配置及快照实现，SpanStyle.copy 不解析或冻结父级 TextStyle。

子项收集在发布时转换为独立 Array；Array 的元素槽及这些描述本身不可变，可以共享已有数组、样式和片段，不增加额外复制协议。之后修改被捕获的 builder 不改变已发布内容或样式。回调或规范化失败不发布部分结果；InlineKey 唯一性仍在整个 StyledText 的规范化边界检查。builder 不承担持久编辑状态，也没有 native 生命周期。

片段树只表达内容与样式，不是 UI 挂载树；Span 不产生组件身份或资源作用域。同一段落中的文字共同进行双向分析、shaping 和断行，不能把样式片段变成多个独立 Label 后拼接。Span 可以跨行；行内对象占一个不可拆分盒子。换行符沿既有 Paragraph 行为产生显式换行。

TextStyle 是完整样式，沿用当前的 family 顺序、字号、颜色、weight／width／slant、locale、字距、词距、行高、OpenType feature 和 variation。SpanStyle 对这些属性表达局部覆盖：未指定时继承最近父样式，最外层继承 StyledText.style；指定时替换该属性。数组属性整体替换，不隐式合并或追加。

局部覆盖必须区分继承、显式设置与清除可选值。例如 TextStyle.lineHeight 为 Option<Double>，SpanStyle 对应字段为 Option<Option<Double>>：None 继承，Some(None) 恢复字体自然行高，Some(Some(value)) 设置行高。空 feature／variation 数组可以显式清除继承设置。基础 TextStyle 的默认值不能冒充 SpanStyle 的未指定值。

`SpanStyle.resolve(parent: TextStyle): TextStyle` 公开同一套继承计算，返回普通完整描述，不创建排版或 native 资源。主题、控件和其他文本消费者可以把局部覆盖应用到当前默认样式；再次用新的 parent 解析时，未指定属性随 parent 更新。嵌套 TextSpan 也使用此方法，不另建主题字体模型或另一套解析规则。参数有效性仍由实际文本排版入口按既有合同检查。

进入段落引擎前，将描述展开为最终样式的文字 run 和行内对象记录。相邻等样式文字允许合并，空 Span 不插入额外字符。原始描述可以复用；不要求它是 struct、不强制深复制数组，也不为每个片段分配 native 资源。解析后的 TextRun 是排版输入的内部正常形态，不再另设一套平行的公开富文本模型。

纯空内容或仅含空片段时，段落的默认字体、行高与起始 caret 来自 StyledText.style；空的局部样式片段不制造一行或改变无文字段落的样式。段落构造使用基础样式设置默认文本属性，非空片段使用各自解析后的完整样式。

StyledText 公开规范化的 text，以及 `inlineObjects: Array<InlineObject>`；InlineObject 保存 key、range、alternateText，按逻辑顺序排列，供直接绘图和 UI 适配建立对应。内容规范化在本对象内计算并复用，不依赖字体或 shaping；调用方无需重新遍历文本、猜测编码位置或访问 internal 数据。

## 3. 行内对象与测量输入

InlineKey 是值类型，包含 Text(String) 和 Number(Long) 两种显式标识，在一个 StyledText 内唯一。它标识内容中的一次出现，不是字节位置、glyph 序号、视觉顺序或组件地址。重复使用同一图片或控件描述时，每个出现位置需要不同的 key。

文本层不保存 View、Component、InputArea、绘制回调或 Image 所有权。调用方负责取得对象实际尺寸；排版入口接收 `Array<InlineMetrics>`，每项包含 key、Size 与 InlineAlignment。有行内对象时，每个 key 恰好对应一份完整 metrics；重复、缺失和多余项作为参数错误处理，不用零尺寸补齐。无行内对象时传空数组。

InlineAlignment 的含义为：

| 对齐 | 几何含义 |
| --- | --- |
| `Baseline(kind, offset)` | kind 为 Alphabetic 或 Ideographic；对象顶部到该基线的距离为 offset，故对象顶部为段落基线减 offset |
| `AboveBaseline(kind)` | 对象底边贴该基线 |
| `BelowBaseline(kind)` | 对象顶边贴该基线 |
| Top／Bottom／Middle | 对齐排版引擎确定的所在行盒子的顶部、底部或中部 |

尺寸是有限非负逻辑值，基线偏移为有限有符号值；外框裁剪不要求基线一定落在外框内。零尺寸对象仍是实际内容，不代表被隐藏。对象的 ascent／descent 参与行高计算，不能仅在完成普通文字排版后叠画图片。

同一行的所有对象共用基线参照。两条基线之间的距离由该行文字的字体／行高度量决定，在计入对象高度前确定；没有文字时使用段落基础样式。对象可以扩大行盒子的 ascent／descent，但不能通过自身高度改变后续对象选择的基线距离。TextLayout 的首行基线与 TextLine.baseline、文字绘制及 InlineBox 使用同一实际坐标，包含排版引擎对行高的舍入结果；不能直接混用引擎未舍入的字体度量 getter 与绘制坐标。

对象前后的断行与双向排序交给段落引擎，采用对象替换字符的 Unicode 语义；本期不增加任意回调式断行策略。超过可用行宽的对象仍不可拆分，按段落的换行／截断规则处理，不自动缩小对象。需要限制尺寸的调用方在提供 metrics 前完成约束。

图片调用方可以由图片尺寸或显式目标尺寸给出 metrics，并在返回的位置调用 Canvas.drawImage。UI 可以先测量子控件，再提供同样的 metrics；两种路径使用相同的段落排版接口。

## 4. 字体与 Paragraph

FontCollection、TextStyle、ParagraphStyle、TextRange／TextPosition 等文本类型迁入 graphics.text。FontCollection 管理显式字体、family 别名和系统 fallback。成功改变字体登记时更新其只读 revision，供段落宿主判断字体输入是否变化；普通查询与失败登记不改变 revision。这只是本集合的缓存更新标记，不是全局身份或产物字段。

`FontCollection.copy(): FontCollection` 创建独立拥有的集合，保留调用时已登记的字面、别名、系统通用字体选择和 fallback 设置，不重新扫描系统字体或复制字体文件。两个集合的后续登记、关闭和观察者互不影响，副本的 revision 从 0 开始。需要在多个延迟创建的 Paragraph 中保持同一字体输入的宿主可持有副本并保持它不变；创建、使用和关闭仍限 owner 线程。已关闭来源的复制报告状态异常。

`FontCollection(systemFallback = true)` 为 `sans-serif`、`serif`、`monospace` 三个通用 family 名提供宿主字体。后端在集合创建时解析系统默认无衬线、衬线和等宽字体，集合保存该选择；段落快照复用它，不反复扫描系统字体。显式 register 的同名 family 优先，关闭 systemFallback 时只使用显式字体，不偷偷加入系统别名。普通 family 仍按 TextStyle.families 的声明顺序匹配，缺字 fallback 继续由系统字体管理器处理。通用名保证字体类别和正常排版，不保证不同平台的同名、相同度量或像素结果；必要字体不可用时报告现有 GraphicsException。CoreText／DirectWrite／Fontconfig 及系统字体选择只存在于 text 后端。

`Paragraph(fonts, content: StyledText, settings)` 保存展开后的内容、最终样式与字体来源快照。另提供 String 加 TextStyle 的普通便利构造，它产生相同的纯文本内容。之后字体登记、来源关闭或创建另一段落，不改变已有 Paragraph 和 TextLayout。

排版入口的签名形状为：

```text
fun layout(width: Double, inlines: Array<InlineMetrics> = []): TextLayout
fun layoutUnwrapped(inlines: Array<InlineMetrics> = []): TextLayout
```

width 是有限非负逻辑宽度；无界请求用 layoutUnwrapped，保留显式换行，不把 Infinity 传给引擎。对象尺寸属于此次排版输入，不固化在 Paragraph 的内容快照中。对象尺寸变化可以复用内容与字体快照，再创建新 TextLayout。

布局结果必须独立。后一次 layout、metrics 改变或关闭 Paragraph，都不能使旧 TextLayout 的文字、行、对象位置和绘制结果发生变化或失效。底层 SkParagraph 可变时，分别保留其实际结果及所需字体资源。

### 4.1 字体目录、字面与可变字体

原生目标通过扩展为 FontCollection 提供 `systemFonts(): FontCatalog`，显式取得系统字体目录快照；关闭 systemFallback 不影响查询，也不会因查询而启用 fallback。`FontCatalog.fromData(Array<Byte>)` 复制并打开 TTF／OTF／TTC／OTC 数据，`FontCatalog.Companion.load(Path)` 复用 `Path.readAllBytes()`。这些入口不安装字体或改变进程外状态。

```text
FontCatalog.families(): Array<FontFamilyInfo>
FontCatalog.faces(family: FontFamilyId): Array<FontFaceInfo>
FontCatalog.openFace(id: FontFaceId): FontFace
FontFace.info: FontFaceInfo
FontFace.axes: Array<FontAxis>
FontFace.namedInstances: Array<FontNamedInstance>
FontFace.coordinates: Array<FontVariation>
FontFace.withVariations(values: Array<FontVariation>): FontFace
FontCollection.register(face: FontFace, family: String)
FontCollection.replaceFamily(family: String, faces: Array<FontFace>)
FontCollection.observeChanges(onChanged: (Long) -> Unit): Closeable
```

FontFamilyId 和 FontFaceId 是不同的不可变标识类型，绑定所属目录；不同目录的 ID 不能混用。它们不作为持久偏好保存。FontFamilyInfo 包含 id、name；FontFaceInfo 包含 id、family、styleName、可用时的 postScriptName、weight／width／slant、isVariable，以及文件来源已知时的 collectionIndex。目录保存实际 style set／字面的原生引用，打开选项不会再按名称近似匹配。系统目录只列系统管理器公开的字体，不承诺隐藏字体；新快照才重新枚举，查询不后台轮询。

FontAxis 包含四字节 tag、可用时的 name、minimum／defaultValue／maximum、hidden。FontNamedInstance 包含可用时的 name／postScriptName 和完整 coordinates。元数据复制为普通不可变值；缺失的名称为 None，成功查询的静态字体具有空 axes／namedInstances。查询失败报告 GraphicsException，不能用空结果掩盖失败。后端复用 SkTypeface 字体表与可变字体接口、固定 HarfBuzz 的集合计数／轴／命名实例／名称接口，不另写 OpenType 解析器。

withVariations 返回独立资源。省略的轴保留来源当前坐标；先传命名实例的完整坐标，再传局部覆盖即可微调。重复 tag、未知轴、非有限值或超出轴范围的值是 IllegalArgumentException，不静默钳制。返回坐标从实际 SkTypeface 查询；字体字面样式值和轴坐标保持不同含义，OS/2 width class 不是 wdth 轴单位。FontFaceInfo.id 标识来源目录字面，同一来源的变体通过 coordinates 区分。

固定 Skia 的 CoreText 数据工厂只接受集合索引 0，而 CoreText 的数据描述符列表会同时展开命名实例，不能用该列表的位置代表 TTC／OTC 字面索引。macOS 对集合中的后续字面使用 HarfBuzz face builder 按实际索引提取字体表，交给同一个 Skia 数据工厂打开；普通文件与集合首字面直接打开。该路径也用于原有 register(data) 接口，不安装字体、不按名称重匹配，也不另写字体解析器。CoreText 对静态字体的可变参数查询可能返回 -1；后端依据实际字体表确认无可变轴，可变字体仍要求轴与当前坐标查询成功。轴的 defaultValue 来自字体元数据，coordinates 来自实际打开的字面，系统字面可能已经选择了不同于默认值的实例。

DirectWrite 的 SkTypeface.makeClone 要求参数中的 collection index 与实际原生字面一致，否则会直接返回来源字面而忽略变化。Windows 实例化时通过 SkTypeface 的字体流接口取得实际索引并传给 clone；不能一律使用 0，也不能以公开的来源 collectionIndex 代替系统字面的原生索引。该索引仅用于打开同一字面的变体，不改变 FontFaceInfo 的来源身份。集合中的后续字面与首字面使用相同的命名实例／轴坐标和像素验收。

FontCatalog／FontFace 与集合一样在创建线程使用、关闭，关闭幂等。关闭目录不关闭已经打开的字面；集合登记后独立保留字面，调用者可关闭 FontFace。已复制的元数据在资源关闭后仍可读取。空／坏字体数据、原生读取失败报告 GraphicsException；无效目录 ID、空别名或空替换数组报告参数异常；已关闭资源或错误线程报告状态异常。文件读取失败保留文件系统错误。

register(data, family, collectionIndex) 继续可用；register(face, family) 复用实际字面。replaceFamily 要求非空字面数组，一次替换该别名下全部显式字面，失败不改变登记和 revision。旧 Paragraph／TextLayout 保持原快照；新排版使用新集合。选中的实际字面经应用别名送入 SkParagraph，并同步其 weight／width／slant，避免样式不匹配导致合成粗体或倾斜；不依赖当前 shaping 路径未消费的 TextStyle.setTypeface。

成功登记或替换只增加一次 revision，并在 owner 线程同步通知当时仍有效的订阅者；普通查询、withVariations、失败变更不通知。订阅不发送初始事件，关闭订阅停止后续通知，关闭集合结束全部订阅。通知时允许关闭订阅；观察者异常不回滚已发布字体，其他有效观察者仍收到通知，随后传播首个异常。UI 依赖订阅接入见 GUI 扩展设计，不在本库引入 UI 状态或窗口对象。

## 5. TextLayout 与行内对象结果

TextLayout 是拥有排版资源的 Closeable class。它保存内容快照、尺寸、首行 alphabetic／ideographic baseline、intrinsic 宽度、行信息、截断信息、grapheme 边界、未解析 glyph 数量，以及供绘制／命中／caret／selection 使用的同一份结果。几何都在段落局部逻辑坐标中。

新增 `inlineObjects: Array<InlinePlacement>`，按内容逻辑顺序为每个对象保留一项，包含：

- key：原 InlineKey。
- range：该对象在规范化文本中的 UTF-8 字节范围。
- box：Option<InlineBox>；Some 保存 rect、所在行索引和方向，None 表示该对象被 maxLines／ellipsis 排除，没有可绘制位置。

结果数量不因截断而缩短；None 是明确的布局结果。零宽或零高对象仍可得到 Some。对象位置来自排版引擎，调用方不能按数组顺序累加宽度推测 x，也不能将逻辑顺序当成 RTL／混合 bidi 下的视觉顺序。

native 的可见 placeholder 矩形需要结合原始对象记录及可见范围还原成上述结果；不能把一份缩短后的矩形数组直接 zip 到所有 UI 子项。身份、可见性与几何在同一 TextLayout 中保持对应。

maxLines／ellipsis 决定排版可见性；Canvas clip 只决定某次绘制的裁剪，不反向修改 TextLayout。布局宽度不自动变成绘制裁剪。被排版截掉的对象没有 box，未被截掉但超出外框的内容由调用方显式决定 clip。

## 6. 文本位置、命中与替代文字

规范化文本按内容顺序连接普通文字，每个行内对象插入一个 U+FFFC，并另存 key／range 元数据。它在 UTF-8 中占三个字节；不能把一个对象当作一个字节。普通文本中已有的 U+FFFC 只有字符语义，没有对象元数据就不是可挂载对象。

对外位置继续使用 Long UTF-8 字节偏移和 TextAffinity；范围为半开区间，端点须在 Unicode 标量边界。UTF-8／UTF-16、grapheme、cluster 与 glyph 的关系由接入层维护；描述树路径和对象 key 不取代文本位置。新增内容或换行可以改变位置，但不会改变未替换对象的 key。

既有纯文字查询继续适用：Upstream／Downstream 选择边界前／后的视觉 run，在软换行处可对应不同行；caret 返回具有指定 thickness 的逻辑矩形。TextLayout 同时提供 grapheme 边界、各行 range／contentRange／visibleRange、基线和 unresolved glyph 数量。空文字有字体决定的行高与起始 caret，无换行请求仍保留显式换行。超过实际 ICU／SkParagraph 索引表示范围的文本在接入处报参数错误。

每个行内对象作为一个原子文本单元，其两端保留为定位边界，不与相邻纯文字合并成不可分的定位单元；纯文字仍按 grapheme 定位。caret 只在对象前后，不落入其编码内部。hitTest 在对象盒内选择其前／后文本位置，结合方向、距离与 affinity 处理；需要把指针交给实际控件时，UI 仍走该控件的 InputArea，不能用文字 hitTest 代替控件事件分发。

selection 返回可见文字和已选中对象的 TextBox；完全覆盖对象的范围包含其实际盒子，被截断部分没有选择几何。一个逻辑范围在 bidi 下仍可返回多个矩形。被截断位置的 caret 为 None，空文本的行高及起始 caret 保持既有行为。

`StyledText.toPlainText(range)` 接受上述规范化文本范围，将其中对象替换为 alternateText；无参形式导出全部内容。替代文字不参与原段落的 shaping、断行或位置计数，导出的字符串使用自己的索引。空替代文字合法，但应由调用方根据图片或控件含义明确选择。辅助功能和复制的上层实现可以消费该数据，本库不接管剪贴板或 UI 语义树。

### 6.1 公共编辑导航

TextLayout 提供以下纯查询；它们使用同一不可变布局和所属线程，不修改文档或选择状态：

| 查询 | 行为 |
| --- | --- |
| `wordRange(position: TextPosition): TextRange` | 返回 Unicode 分词段，位置恰在边界时按 affinity 选择前／后段；空文本返回空范围 |
| `moveWord(byteOffset: Long, forward: Boolean): Long` | 从当前位置向指定逻辑方向移动到词段末／首，跳过途中纯空白段；标点和 emoji 继续使用 平台后端的实际分段 |
| `moveGrapheme(byteOffset: Long, forward: Boolean): Long` | 返回指定逻辑方向上的相邻 grapheme 边界；标量位于 grapheme 内时移到该 grapheme 的对应边界，文档端点收敛 |
| `moveCaret(position, movement, preferredX = None): CaretMove?` | 按实际视觉位置或行／文档边界返回新位置；CaretMove 同时返回 position 与供后续上下移动复用的 preferredX |
| `logicalLineRange(position: TextPosition): TextRange?` | 返回显式换行分隔的整条逻辑行，合并其软换行片段并包含末尾换行；不可见位置返回 None |

分词采用当前目标 SkUnicode 后端的 word iterator 和段落基础 TextStyle.locale，行内对象仍单独成段；不能以空格或 ASCII 分类近似。wordRange、moveWord 和 moveGrapheme 的输入必须是文档内的 UTF-8 标量边界，返回范围／偏移处于 grapheme 边界。moveWord 不把一次删除拆成每个码点的循环。

CaretMovement 包含 Left、Right、WordLeft、WordRight、Up、Down、LineStart、LineEnd、LineLeft、LineRight、DocumentStart、DocumentEnd。moveCaret 的输入必须是 grapheme 边界；LineStart／LineEnd 指当前视觉行的逻辑起止，保留行尾空白并排除显式换行；LineLeft／LineRight 指该视觉行物理上的最左／最右字形边缘。Left／Right 沿实际字形边缘移动，使用排版引擎的方向与 caret 几何，不按 UTF-8 大小排序视觉顺序。重合位置的别名不会使按键停顿；到达同一视觉位置时采用所跨字形相应边缘的 byteOffset 和 affinity。跨行的继续方向依段落基础方向，软换行前／后的同一 byteOffset 保留不同 affinity。

WordLeft／WordRight 沿同一物理方向的字形边缘移动，跳过开始处的 Unicode 空白，并到达沿途第一个非空白 Unicode 词段在该方向的边缘；词中开始时完成当前词段。软换行不把一个词拆成多个移动单元，跨行本身不算经过新字形。混合 bidi 的每个词段使用其实际字形方向和到达侧 affinity，不能把逻辑 moveWord 的 forward 当作物理方向。词段、行边缘与普通字符移动共用已缓存的布局结果。

Up／Down 使用 preferredX 或原 caret 的 x，在相邻视觉行选最近的合法 caret，返回同一 preferredX，经过短行后仍可回到原列。其他移动返回新 caret 的 x。达到边界时返回收敛后的合法位置；源位置或目标文档端点被截断时返回 None，不把 ellipsis 冒充文档末尾。空行和行内对象仍遵守同一规则。非法偏移、非有限 preferredX 报参数错误，关闭／跨线程查询沿 TextLayout 原有状态错误规则处理。

词段和视觉 caret 的派生结果按不可变文本／布局复用；它们只包含文本位置和排版几何，不保存 UI、输入回调、选择状态或编辑历史。公共编辑适配负责 selection 的 anchor、Shift 扩展和期望列的生命周期。此增补先执行 macOS aarch64 的定向验证，x86_64 在全部 UI 基础交互功能完成后统一验证。

末尾显式换行之后的空行，其 range／contentRange／visibleRange 均为文档末端的空范围；换行属于前一行，不能重复占据末尾空行。换行不生成虚构的字形边缘，空行本身仍有合法 caret，字符、词、行边界及上下导航使用同一行表。

### 6.2 原生只读查询

原生 accessibility 等消费者通过 `@Unsafe TextLayout.withNativeLayout(block)` 借用 `scoop.graphics.text.native.NativeTextLayout`。该 CLayout 值保存 opaque context、配套 retain／release，以及 hit、caret、boxes、range、lineRange、lineIndex 函数指针；函数及返回值不含 Scoop 对象。入口在 TextLayout 所属线程使用，查询复用已经排好的同一个结果，不重新 shaping、不保存 UI、编辑器、正文版本或选择状态。

block 正常返回或抛错均释放本次借用。需要在 block 外保存的消费者先 retain，每份拥有的引用最后 release 一次；普通 struct 复制不增加引用。保留引用独立于公开 TextLayout、Paragraph 和字体来源的寿命，可以由 native 线程查询及释放。并发只读查询和原有绘制／查询共用文本数据上的串行访问边界，保护 SkParagraph 与 SkUnicode 的派生缓存；普通 Scoop 资源仍遵守原有 owner 线程规则。native 调用及 boxes visitor 不进入 Scoop、布局、run loop 或业务回调，不抛出跨 ABI 异常。

所有偏移为原布局正文的 UTF-8 字节，坐标为段落局部逻辑坐标；文本投影、替代文字、屏幕变换、clip、内容版本与 Accepted 发布由实际宿主负责。affinity 的原生值为 0（Upstream）和 1（Downstream）。hit 返回 NativeTextPosition；caret 返回 NativeTextRect。boxes 对同一 selection 查询的每个实际矩形调用 native visitor(context, Rect, direction)，direction 为 0（Rtl）或 1（Ltr），不合并 bidi 的独立矩形；空范围可以成功且没有矩形。visitor 的 context 仅在此次同步调用期间借用。

range 的 unit 为 0（grapheme）、1（Unicode word）、2（视觉行）、3（逻辑行），沿既有边界和 affinity 选择单位。文档末端的 Downstream grapheme 是空范围，Upstream 选择前一 grapheme；空正文两者均为空。lineRange 按零起始视觉行号返回包含行尾换行的范围，lineIndex 返回位置所属视觉行号；软换行处按 affinity 选择前／后行，末尾空行保留自己的行号。grapheme／word 不要求已显示该位置，视觉行／逻辑行遵守现有截断可用性；caret 仍要求 grapheme 边界。

NativeTextPosition、NativeTextRect、NativeTextRange 的 status 以及 boxes 的返回值统一为 1（成功）、0（该布局中不可用）、-1（参数无效）、-2（原生查询失败）；仅成功结果中的数据有效。lineIndex 成功返回非负行号，-1 表示不可用、-2 表示参数无效、-3 表示原生失败。非法偏移、切断 UTF-8、非法 affinity／unit、非有限坐标或负 caret 宽度不得进入引擎；失败不改变布局或发布部分业务状态。

## 7. 绘制、缓存与所有权

定义在 `scoop.graphics.text` 的 Canvas.drawText 绘制 TextLayout 中的文字，行内对象留给调用方按 inlineObjects 绘制或放置。调用方使用同一个结果提供对象位置、文字选择及输入几何，不能分别测量两份段落。对象的绘制不触发文本引擎回调，也不在排版中调用组件 render／paint。

`TextLayout.paintBounds: Rect` 是该文字绘制在段落局部坐标中的保守边界，包含真实字形 overhang、装饰和文本效果，不包含由调用方绘制的行内对象。空绘图返回空矩形；它独立于布局 size，不能据此改变行高、命中或排版裁剪。边界由同一 Skia 文字绘制的记录和后端边界计算取得，并在不可变 TextLayout 内按需复用，不按字号、字符数量或布局盒子估算。光栅缓存仍须给抗锯齿及采样保留像素边缘；查询关闭对象报状态错误。

跨 Cone 绘制通过 `scoop.graphics.native` 提供的同步、受限 Unsafe 画布借用接入；有效期沿用原 Canvas。适配经不透明 C ABI 句柄连接同一固定版本的 Skia，不复制 SGCanvas／SGObject 的私有布局，不把 C++ 类型暴露为 Scoop API。graphics.text 自己持有并释放段落／字体对象；graphics 不按文本类型分派或为 graphics.text 建立资源注册表。借用不允许保存画布、跨线程／挂起使用，文字绘制结束后恢复调用方几何状态。

具体入口为 `Canvas.withSkiaCanvas`，签名及原生借用约束见 [Surface 规范第 2 节](SCOOP-SURFACE-SPEC.md#2-几何与绘制)。Canvas.drawText 在这段借用内绘制同一 TextLayout，只使用公开的 Point／Rect／Color 值布局及 Skia 头文件，不包含 graphics 的私有 native 头文件。

FontCollection、Paragraph 和 TextLayout 的普通 Scoop API 在创建线程使用与关闭；跨线程 native 查询只经第 6.2 节的成套引用接口，不将普通不可变结果误作任意 Skia 并发保证。native 持有跨调用需要的数据或原生引用，不能保存移动 GC 对象的裸地址。关闭幂等，失败与清理继续遵守既有 GraphicsException、参数／状态异常和 ResourceUseException 合同。

缓存由实际宿主拥有。内容、样式、段落设置或字体集合／revision 改变时重建 Paragraph；宽度、行内尺寸或基线改变时重排。仅位置、Canvas 变换、整体透明度及不改变尺寸的行内绘制变化复用排版。颜色等已经保存在 Paragraph 中的样式变化可以走重建路径，本期不要求另建绘制样式增量系统。

复用以同一不可变内容／配置、字体来源及 revision、相同布局参数为最低合同；不要求对两个新描述执行全树深比较。新的内容描述可以按输入变化处理。每帧测得的有限尺寸和基线使用实际值判断，不能仅因生成了新 metrics 数组而反复重排。

公共 UI 宿主按 UI 规范登记一个可替换的 Closeable 缓存，创建新值成功后替换并及时关闭旧值，失败时关闭新取得资源。关闭 TextLayout 或 Paragraph 不会关闭行内组件、Image、输入区域或动画；这些资源继续由实际拥有者管理。应用不为每个 TextSpan 或行内对象书写 use。

## 8. 实施与验收

独立 Cone、字体和段落资源所有权、公开 Canvas 借用、统一内容描述、样式继承、行内 metrics／placement 和相关查询已实现，并完成测试与 Surface 示例迁移，不保留旧 package 别名或公开 run 作者接口。Paragraph 的输入为 StyledText 或 String／TextStyle 的便利构造，Paragraph／TextLayout 公开同一内容快照；toPlainText 按 UTF-8 标量边界替换对象的 alternateText。Skia 的基线补丁由正常目标资源准备过程应用，具体验证范围以实施记录为准。

普通行为测试使用所属 Cone 的 scoop.test，至少覆盖：

1. 固定字体的多字体／字号／颜色／weight／slant 混排，嵌套 Span 继承、局部覆盖、显式清除与空片段。
2. CJK、阿拉伯文与混合 bidi、组合字符、emoji、fallback、显式换行、零宽和无界请求；旧 Paragraph／TextLayout 的快照独立性。
3. 行内图片与控件尺寸输入、alphabetic／ideographic 对齐、不同高度对象影响行高、超宽对象及零尺寸对象。
4. 多对象在 RTL／混合 bidi 中的 key／位置对应；maxLines／ellipsis 保留完整结果数组，并正确标出不可见项。
5. UTF-8／UTF-16 映射、对象前后 caret、对象命中与 selection、替代文字导出，以及普通 U+FFFC 不成为附件。
6. 内容／字体登记／宽度／对象 metrics 更新和缓存复用；借用资源、来源提前关闭、构造／重排失败及资源替换。
7. 独立 Cone 只依赖 graphics.text／graphics，完成真实 Skia 离屏图文绘制与查询，验证跨 Cone 画布借用和目标 native 链接。

UI 自绘嵌入、控件状态保留、截断后的输入退出、动画重排和窗口关闭分别归 ui／component 的组合验收。测试围绕上述真实能力，不复制通用编译器负例，也不新增仅用于测试的排版后端。
