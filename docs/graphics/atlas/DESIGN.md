# 图集、逐帧动画与控件外观共享

已在图形库、窗口时间轴和 UI 库实现。目标用例是游戏从精灵表取图、应用用几张自绘小图或一个 GIF 播放动画，以及同一应用的多个控件和窗口复用外观。三者共用的最小单位是 `ImageRegion`，即一张不可变图片上的矩形像素区域。

| 所属 Cone | 职责 | 典型调用者 |
| --- | --- | --- |
| `scoop.graphics` | 裁取区域、生成图集、画精灵。保存帧和时长，按经过时间取帧，解码 GIF | 无窗口的 Raster 程序、游戏、自绘 UI |
| `scoop.surface` | 每个播放器独立计时，把下一次换帧接入所属窗口的时间轴 | 有窗口的自绘程序、UI 挂载节点 |
| `scoop.ui` | 在真实绘图目标上复用小图，由宿主管理跨窗口的图形资源 | 样式库的绘制入口 |
| `scoop.ui.style`、`scoop.ui.component` | 从解析后的主题外观选择可缓存的部件，提供静图和动画视图 | Checkbox、Radio、Switch、应用代码 |

## 1. 从一张图取一个精灵

区域使用整数源像素，目的矩形使用 Canvas 的逻辑坐标。调用者可以直接切现成精灵表，也可以一次导入导出工具给出的一组矩形。资源名称、动画名称和动作到帧的映射由应用保存。

```scoop
fun drawHero(canvas: Canvas, sheet: Image, bounds: Rect) {
    val hero = sheet.region(PixelRect(32, 0, 16, 24))
    canvas.drawImage(hero, bounds, ImageSampling.Nearest)
}
```

| `scoop.graphics` 接口 | 合同 |
| --- | --- |
| `PixelRect(x: Int, y: Int, width: Int, height: Int)` | 左上原点，右、下边不包含在内 |
| `Image.region(): ImageRegion`、`Image.region(source: PixelRect): ImageRegion` | 返回整图或子区的只读视图，公开 `pixelWidth: Int`、`pixelHeight: Int`。借用此次调用的 Image |
| `ImageAtlas.fromImage(image: Image, sources: Array<PixelRect>): ImageAtlas` | 保留页面引用，按输入顺序建立区域表。允许重叠、重复和空表，创建时无需复制像素 |
| `ImageAtlas.size: Long`、`operator get(index: Long): ImageRegion` | 索引从零开始，条目次序在图集寿命内稳定。返回值借用图集 |
| `Canvas.drawImage(region: ImageRegion, destination: Rect, sampling: ImageSampling = ImageSampling.Linear, opacity: Double = 1.0)` | 绘制结果相当于单独取出该图块后绘制。整幅独立图片走整图入口 |
| `Canvas.isCompatible(region: ImageRegion): Boolean` | 按区域实际页面复用现有 Image 兼容性判断 |

创建区域时检查正宽高、非负起点和图像边界，以宽整数计算右、下端点。空区域和越界源矩形报告 `IllegalArgumentException`，图集索引越界报告 `IndexOutOfBoundsException`。目的矩形沿用 Canvas 的有限坐标、零面积、变换、裁剪与透明度规则。

紧排的外部精灵表用 Skia 的严格源矩形采样。库生成的页面在每个图块四边和四角复制一圈边缘像素，覆盖当前 Nearest／Linear 的采样范围。公开区域只含内容像素。现有 `drawImageRegion(image, source, destination, …)` 还承担相邻瓦片拼接，它需要读取源矩形外的延伸像素。把隔离采样放在新的区域重载，两种用途都能得到正确边缘。[现有子区绘制](../../../src/scoop.graphics/native/shared/drawing.cpp) · [Skia 采样约定](https://github.com/google/skia/blob/f326a1e25fc736704063922b9ce76b527b1c5efe/include/core/SkCanvas.h)

## 2. 在程序里生成图集

`Canvas.buildImageAtlas(configure: ImageAtlasBuilder.() -> Unit): ImageAtlas` 在来源画布的后端构建一次。Builder 提供 `add(region: ImageRegion)` 和 `add(pixelWidth: Int, pixelHeight: Int, draw: (Canvas) -> Unit)`，均返回 Unit，添加顺序就是区域索引。如下例，自绘三个半径不同的圆就能做成一个呼吸点动画。

```scoop
fun makePulse(canvas: Canvas): FrameSequence {
    val atlas = canvas
        .buildImageAtlas {
            val center = Point(8.0, 8.0)
            val dot = Paint(Color.White)
            for (radius in [3.0, 5.0, 7.0]) {
                add(16, 16) { tile -> tile.drawCircle(center, radius, dot) }
            }
        }
    return atlas
        .use { images ->
            val frames: Array<ImageFrame> = [
                ImageFrame(images[0L], Duration.milliseconds(80L)),
                ImageFrame(images[1L], Duration.milliseconds(160L)),
                ImageFrame(images[2L], Duration.milliseconds(80L))
            ]
            FrameSequence.of(frames, playCount = None)
        }
}
```

传入区域时，当场取得兼容图片的原生引用。绘制回调在对应的 `add` 内同步执行一次，得到从透明开始、原点为 (0, 0)、一个单位为一个源像素的独立画布。这样 `clear`、裁剪、saveLayer 和抛错只作用于当前图块。来源 Canvas 在构建期间处于借用状态，回调退出后结束子 Canvas 借用，配置退出后结束 builder 寿命。

首版按加入顺序逐行排布，计入每边一个像素，行满换行，页满换页。页面按已用范围分配，条目保留原方向和透明边距。常规页边长是可调整的实现参数，并受实际后端纹理尺寸约束。超出常规页尺寸的单项使用刚好容纳内容的独立页，整图边缘自带钳位。超出后端实际创建能力时报告 `GraphicsException`。空 builder 产生零项、零页的图集。

准备好本页布局后，把内容及边缘写入兼容离屏面，整页只发布一次不可变快照。GPU 上的临时图块、边缘复制和快照留在同一 context，使用结束就释放临时资源。构建失败释放本次页和临时引用，回调异常原样传播。这个流程也适用于从 CPU 图片打包到 GPU 页面。

### 页面与区域的寿命

`ImageAtlas` 和 `FrameSequence` 都是 owner 线程上的 `Closeable`，提供 `isClosed` 和幂等 `close()`。持有者按实际源页取得独立原生引用，包括 GPU context 及平台资源。关闭输入 Image 后，从它建立的图集可继续使用。关闭图集后，直接从它借出的区域失效，已由帧序列独立持有的页面则生存到序列关闭。`ImageRegion` 本身无需 close，也不向借用者交出可关闭的页句柄。访问已关闭来源或跨线程使用沿用 graphics 的状态错误。CPU 页可以在 owner 线程供不同后端消费，GPU 页只在同一实际 context 使用。当前绘图记录保活已经记录的原生图片。[图形资源线程边界](../../../src/scoop.graphics/src/native/resource.scoop)

### 有序批量绘制

`SpriteDraw(region: ImageRegion, transform: Transform = Transform())` 把左上原点、大小为源像素宽高的局部矩形映射到 Canvas 逻辑坐标。`Canvas.drawSprites(sprites: Array<SpriteDraw>, sampling: ImageSampling = ImageSampling.Linear, opacity: Double = 1.0)` 的基准语义是按数组顺序逐项保存画布、拼接变换、绘制及恢复。透明度逐项应用，空数组无操作。实现可把同页、相同采样、连续且可等价绘制的项交给 `SkCanvas.drawAtlas`。该原生变换支持平移、旋转和等比缩放。非等比缩放、错切或需要严格子区钳位的线性采样等情况走逐项入口，重叠半透明精灵的先后顺序在两条路径上相同。[Skia 批量绘制](https://github.com/google/skia/blob/f326a1e25fc736704063922b9ce76b527b1c5efe/include/core/SkCanvas.h)

## 3. 帧序列和 GIF

| 接口 | 合同 |
| --- | --- |
| `ImageFrame(region: ImageRegion, duration: Duration)` | 一个显示帧，同一区域可以在多个位置出现并停留不同时间 |
| `FrameSequence.of(frames: Array<ImageFrame>, playCount: Long? = Some(1L)): FrameSequence` | 获取时长与区域的快照，每个源页只保活一次。至少一帧，每帧时长严格为正，有限播放次数至少为一，None 表示无限循环 |
| `frameCount: Long`、`cycleDuration: Duration`、`playCount: Long?`、`operator get(index: Long): ImageFrame` | 一轮时长是所有帧时长之和。有限次数包含首轮。返回帧的区域借用序列 |
| `FrameSequence.sample(elapsed: Duration): FrameSample` | 纯时间查询。`FrameSample` 含 `index: Long`、`nextBoundaryIn: Duration?` 和 `finished: Boolean`。下个边界是距离换帧或有限播放结束的剩余时间 |
| `FrameSequence.decodeGif(encoded: Array<Byte>): FrameSequence` | 一次解码完整的短动画，返回自有 CPU 页。普通 GIF 展示只需这一个入口 |

每帧占左闭右开的时间区间，边界时刻显示下一帧。有限序列到总时长后停留在末帧，返回 `finished = true` 和 `nextBoundaryIn = None`。单帧序列在各轮交界处保持第 0 帧，有限播放的下一边界直接指向总结束时间，无限播放返回 None。负 elapsed 和非法帧参数报告参数错误。用精确的 Duration 算术累加，构造时检查单轮及有限总时长能否表示，溢出按 Duration 报算术错误。采样按周期取余并在累计结束时间表二分，长时间跳跃不逐帧补播，也不把整个 Duration 强行收窄为 Long 纳秒。

例如时长为 80、160、80 毫秒的三帧播放两轮。在 0、80、240、320、560 毫秒时索引依次为 0、1、2、0、2。在 640 毫秒时索引为 2 且已结束。自绘程序可直接按自己的时钟调用以下函数，两个实例传各自的 elapsed 即可。

```scoop
fun drawAnimation(canvas: Canvas, clip: FrameSequence, elapsed: Duration, bounds: Rect) {
    val sample = clip.sample(elapsed)
    canvas.drawImage(clip[sample.index].region, bounds)
}
```

### GIF 解码

固定 Skia 已经通过 Wuffs 提供 GIF codec。构建时按该 Skia 的 DEPS 引入 `wuffs-mirror-release-c` 的 `e3f919ccfe3ef542cfc983a82146070258fb57f8`，接入现有 Skia vendor、许可和 GUI 目标准备流程。静图入口按现有 PNG／JPEG 合同选择 codec，GIF 入口显式选择 GIF decoder。[Skia 构建说明](https://github.com/scoop-lang/scoop/blob/main/scripts/README.md#开发-sysroot) · [Skia 固定依赖](https://github.com/google/skia/blob/f326a1e25fc736704063922b9ce76b527b1c5efe/DEPS) · [GIF 构建开关](https://github.com/google/skia/blob/f326a1e25fc736704063922b9ce76b527b1c5efe/BUILD.gn)

解码输出为 GIF 逻辑画布上的完整显示帧。让 SkCodec 处理局部矩形偏移、透明索引、前帧依赖和 disposal。按 Skia 的透明画布语义，RestoreBackground 清除相应区域，RestorePrevious 恢复绘制该帧之前的内容。只以 SkCodec 允许的依赖帧填充工作像素并传递 `fPriorFrame`。遇到 RestorePrevious 时，下一帧从被保留的先前画面继续。逐帧成功取得完整像素后写入页并保留元数据，图片格式错误、codec 报告截断或某一帧解码失败时释放本次结果，抛出 `GraphicsException`。[GIF89a 图像与控制扩展](https://giflib.sourceforge.net/gifstandard/GIF89a.html) · [SkCodec 帧依赖与时长](https://github.com/google/skia/blob/f326a1e25fc736704063922b9ce76b527b1c5efe/include/codec/SkCodec.h) · [Skia 透明画布处置规则](https://github.com/google/skia/blob/f326a1e25fc736704063922b9ce76b527b1c5efe/include/codec/SkCodecAnimation.h)

保留 GIF 中所有正的帧延时，包括 10 毫秒。缺省或零延时采用 **100 毫秒**，这是 Scoop 的定时播放默认值。GIF 循环扩展的有限重复数加一后得到 playCount，未声明循环播放一次，显式无限循环映射为 None。固定版 Wuffs 将无扩展的单帧也报告为无限，解码器按 GIF 块边界读取循环扩展并确认尾标记，压缩像素仍全部交给 SkCodec。单帧 GIF 也产生合法序列。[Skia GIF 循环次数转换](https://github.com/google/skia/blob/f326a1e25fc736704063922b9ce76b527b1c5efe/src/codec/SkWuffsCodec.cpp)

展开 512×512 的 100 帧约需 100 MiB RGBA 像素。需要按需消费时，使用同一后端的 `GifDecoder.open(encoded: Array<Byte>): GifDecoder`。这个 Closeable 持有编码字节、帧元数据和当前解码所需的工作像素，公开 `frameCount: Long`、`playCount: Long?`、`isClosed: Boolean`、`frameDuration(index: Long): Duration` 和 `decodeFrame(index: Long): Image`。后者返回调用方独立拥有的完整 CPU Image，跳转可从所需前帧重新解码。短动画的便利入口逐帧消费同一解码逻辑，已写入不可变页的中间帧可立即释放。

## 4. 播放器与 UI 展示

`AnimationTimeline.framePlayer(sequence: FrameSequence)`、`AnimationGroup.framePlayer(sequence: FrameSequence)` 和 `ComponentScope.framePlayer(sequence: FrameSequence)` 返回 `FramePlayer`。播放器借用序列，调用者让序列存活到播放器关闭。时间轴、组或 scope 在各自退休时清理播放器，也可提前 close。它复用 `AnimationSource` 的读取登记，公开只读的 `frameIndex: Long`、`state: AnimationState`、可写的 `isFrameEnabled: Boolean`（默认 true），以及 `play()`、`pause()`、`cancel()`。每个实例只保存自己的起点、暂停时累计经过时间和当前索引。

| 操作 | 播放行为 |
| --- | --- |
| 创建、播放 | 初始 Idle，显示第 0 帧。Idle、Cancelled、Finished 上 play 从头开始，Running 上重复 play 合并 |
| 暂停、恢复、取消 | Running 上 pause 冻结当前帧及其剩余时间，Paused 上 play 从该时间继续。cancel 停在当前图并进入 Cancelled。关闭撤销该实例的时间轴登记 |
| 窗口隐藏、遮挡或条目离屏 | 撤销该实例的换帧需求，保持逻辑起点。再次可见时直接采样当前时间。显式暂停的实例保持冻结 |
| 播完 | 逻辑时间到达末帧结束点进入 Finished，撤销后续需求。另一窗口的播放器独立计时 |

离散播放器把**到期时间**交给现有窗口 `WindowDeadline`。Surface 在已有动画期限和播放器的有效期限中取最早值，每窗复用一个一次性 deadline。期限先到时，按当前单调时间采样，合并本窗已改变显示索引的重绘请求。真实帧先到时直接在该帧显示采样结果，并从同一起点推算下一边界。完成状态按实际读取登记失效。帧间隔较长时窗口可以休眠，隐藏的无限循环撤销换帧唤醒，有限播放只保留必要的结束期限。离屏时间轴通过已有 `advanceTo` 接收测试或应用给定的时刻。[帧调度](../../surface/DESIGN.md#6-帧调度与平台协议)

在 `scoop.ui.component` 增加 `imageView(region: ImageRegion, naturalSize: Size, configure: ImageViewBuilder.() -> Unit = {})` 和 `animatedImageView(sequence: FrameSequence, naturalSize: Size, configure: AnimatedImageViewBuilder.() -> Unit = {})`，顶层入口返回 View，同名 ChildrenBuilder 成员追加一个子项并返回 Unit。两者复用现有 fit、alignment、clip、sampling、opacity、key 和图片语义。动画 builder 增加 `playing: Boolean = true`。整段动画只测量一个 naturalSize，各帧映射到同一目标框。素材需要局部偏移时将其画进统一透明画布。换帧只失效绘制，同一序列更新样式不重启，换序列则从首帧按当前 playing 重新开始。展示借用素材，卸载释放自己的播放器。装饰动画可将 playing 绑定到系统减少动画偏好。[已有图片视图](../../specs/SCOOP-UI-COMPONENT-SPEC.md#10-imagepathsvg-与图标展示)

一个 GIF 可以在组件创建时解码一次。多个子视图接收同一份 `frames` 时，各自从挂载时开始播放。

```scoop
private class Sticker(scope: ComponentScope, encoded: Array<Byte>) : Component(scope) {
    private val frames = scope.resource { FrameSequence.decodeGif(encoded) }

    public override fun render(): View = animatedImageView(frames, Size(24.0, 24.0))
}
```

UI 按最近 Accepted 的实际呈现和 clip 管理播放器可见性，组继承祖先及挂载的帧参与状态。Discarded 帧不发布新的可见资格。更新可见性和恢复请求遵守现有场景收尾顺序，避免因自己已经停帧而无法随滚动重新开始。[可见动画与资源](../../specs/SCOOP-UI-COMPONENT-SPEC.md#134-可见动画与资源)

## 5. 全程序共用哪些控件像素

一个 UiHost 在 owner 线程上延迟创建小图缓存，其兼容窗口共用条目。独立渲染 context 按同一描述生成自己的 GPU 资源。多个控件只要绘出相同外观就能命中，包括来自不同实例或不同 ThemeSource 的等价配置。每个控件自行登记布局、命中、绑定、语义和焦点，标签、图标子项及它们的整体透明度留在原场景顺序。[Metal 多窗口资源](../../../src/scoop.surface/src/platform/metal/renderer.scoop) · [元素绘图缓存的现有用途](../../specs/SCOOP-UI-SPEC.md#721-有限绘图层与分块像素缓存)

| 部件 | 可共享的单位 | 直接绘制的情形 |
| --- | --- | --- |
| Checkbox | Off／On／Mixed 三态标记，含能确定边界的状态层和焦点外环 | 勾线显现中、hover／press 插值中、依赖下层的装饰 |
| Radio | 未选／已选的指示器。同组中的每一行仍有各自的标签和操作 | 圆点缩放或状态色过渡中。父级对指示器和内容一起施加禁用透明度 |
| Switch | 稳定开／关端点，按实际顺序复用轨道背景、滑块、轨道前景中可独立绘制的部分 | 选择进度、滑块位置／尺寸／颜色变化时按当前采样绘制，玻璃或阴影超出已知范围的部分走原 painter |

### 如何判断两个外观相同

样式库为内置 ShapeTheme 已知的绘制路径生成不可变的部件键。键包含部件类型、实际绘法、相对于绘图原点的轮廓和尺寸、解析后的填充／描边／标记／外环、影响这些值的局部覆盖和交互外观。一组端态的键涵盖组内各变体的输入，当前 On／Off 等状态只用于选择索引。宿主另外匹配有效缩放（含 DPI）、实际像素宽高和目标格式。只在影响像素时区分方向或高对比度，按内容比较，哈希相同仍比较键值。按控件局部坐标记录外观，主题实例变化后，相同的解析结果仍能命中。解析后的键可随控件稳定输入复用。任意自定义 ThemePainter 直接绘制，除非它能显式提供这些像素语义。

### 哪些位置可以复用像素

首版自动复用限于标准八位 sRGB 目标、可独立从透明背景以 SrcOver 合成的标记、已知并包含全部外扩的有限绘图框。要求最终设备变换为正向等比缩放，绘图框原点及边缘精确对齐设备像素，按同一缩放生成和使用图片。1.25× 本身可以使用，半个设备像素的平移、旋转或错切走直接绘制。记录 Canvas 的最终缩放未知，也走直接绘制。遇到背板采样、目标相关混合或穿过图块的软裁剪边缘时同样直接绘制。保守包围盒不能证明复杂 clip 完全覆盖标记。[主题绘图与合成](../../specs/SCOOP-UI-THEME-SPEC.md#7-效果缓存与能耗)

### 宿主与样式库的接入

`scoop.ui` 在 PaintContext 提供一个同步入口，`tryDrawSharedImage(key: SharedImageKey, bounds: Rect, index: Long, count: Long, drawVariant: (Canvas, Long) -> Unit): Boolean`。`SharedImageKey` 只要求 `Equals<SharedImageKey>` 与 `Hash`。主题部件和图标的绘制入口各自提供类型化的实际键和纯像素回调，UI 层持有图形缓存。每个变体使用同一 bounds。回调获得独立透明画布，其栅格比例取自实际目标，bounds 左上映射到图块原点，绘制函数继续使用原局部坐标。count 和相对于原点的几何参与匹配。count 须为正，index 须在范围内。资格不满足时返回 false，由调用方执行一次直接绘制。命中或成功建图后绘制所选项并返回 true。建图回调抛错时清理临时资源，异常原样传播，已有条目继续有效。回调只在此同步调用内使用。已有 `ThemePainter.drawCheckbox／drawRadio` 的 Canvas 入口是直接绘图基准，控件通过接收 PaintContext 的样式适配使用缓存。

为跨 Cone 取得实际栅格条件，`scoop.graphics.native` 增加同步查询 `Canvas.rasterPlacement(bounds: Rect): RasterPlacement?`。符合上节目标和几何条件时返回 `scale: Double`、`pixelWidth: Int`、`pixelHeight: Int`、`layout: GpuPixelLayout`（Rgba8 或 Bgra8）以及 `isGpu: Boolean`。不适合贴图时返回 None。查询不分配目标、保留 GPU 设备或暴露原生指针，UI 复用结果选择栅格，使用前按实际页面判断 context 兼容性。

CPU 按首次用到的端态保存独立 Image，命中走整图绘制。GPU 对确认可共享的一组两态或三态调用一次 buildImageAtlas，首次使用时绘制这一小组，其后按索引取区域。单个可共享变体只建一张小图。这样无需对每一种焦点、主题、方向与 DPI 的组合预生成图像，也无需每加入一个控件就复制已发布的整页。高对比度、主题、局部覆盖或 DPI 更新后按新输入查找，旧外观可继续服务其他窗口。按最近使用顺序整页或整张淘汰，按实际页像素计一次占用。初始以每宿主 4 MiB 驻留图像像素为缓存容量，按页宽 × 高 × 每像素字节数计，超过容量的单组直接绘制。该数值描述缓存持有的图片，临时绘图目标和驱动的实际显存占用另计。容量和常规页边长可按后续测量调整。关闭宿主或废弃 context 时在 owner 线程释放相应资源，卸载单个控件不回收其他实例正在使用的页面。

### Lucide 图标与 Spinner

**静态小图标。** 文件树的文件／文件夹、菜单勾号、NumberBox 上下箭头、Toast 状态图标都在不同实例中重复出现。现有 `icon(asset)` 在挂载时解析 SVG，改颜色或重新绘制时复用这个实例的文档，但每次绘制仍会遍历 SVG。同一宿主的图标绘制入口用 `tryDrawSharedImage` 查找已栅格化的图像。缺页时才查询同一描边下的 SVG 墨迹范围，墨迹超出视口时，整个图标继续由原文档在目标画布上绘制。文件树使用的公共 `icon`、菜单勾号、导航箭头和侧栏图标已接入同一缓存。[文件树默认图标](../../../src/scoop.ui.component/src/tree/row.scoop) · [Icon 绘制入口](../../../src/scoop.ui.component/src/actions/icon.scoop) · [菜单勾号](../../../src/scoop.ui.component/src/menus/row.scoop)

按实际使用的 `SvgAsset.source`、最终视口与栅格尺寸、解析后的 RGBA 和有效描边宽度匹配。`absoluteStrokeWidth` 按实际显示宽度换算后参与匹配。相同素材在工具栏和树行中可以共用，只有实际引用的 SVG 进入程序。应用自带且边界明确的静态 `SvgAsset` 可以走同一入口。缓存按解析后的颜色保存，颜色插值、分数像素位置和连续缩放沿用矢量绘制。若以后对单色图标采用覆盖率遮罩并在绘制时着色，须验证半透明描边交叠处的合成与原 SVG 一致。[图标资产与链接裁剪](../../../src/scoop.icons.lucide/README.md) · [Lucide 颜色语义](https://lucide.dev/guide/react/basics/color)

**Spinner 依外观选择绘法。** 内置 Spinner 用 Lucide `loader-circle` 连续旋转。默认动画继续按当前角度绘制 SVG，停止或开启“减少动态”时可共用零度静图。对于设计为离散步进的加载动画，可在实际像素尺寸下把每个角度或亮点状态分别绘成一帧，用第 3 节的帧序列共享这些像素。各实例保留自己的起点、周期、可见性和 `running`。周期改变时仍可复用同一页。每圈 24 帧意味着一秒周期每 41.7 毫秒才换一次图，适合明确选择这种节奏的外观。[Spinner 绘制](../../../src/scoop.ui.component/src/actions/spinner.scoop) · [Spinner 动画合同](../../specs/SCOOP-UI-COMPONENT-SPEC.md#112-spinner)

### 其他可复用部件

| 部件 | 建议和理由 |
| --- | --- |
| 颜色选择器的透明度棋盘 | Alpha 条和颜色预览每次按 8×8 逻辑单位逐格绘制。320×32 的底纹要画 160 个矩形。优先缓存同尺寸的不透明底纹，拖动时单独叠加当前颜色或渐变。同样的方案适用于应用内重复出现的透明色样。[颜色选择器底纹](../../../src/scoop.ui.component/src/color_picker/bars.scoop) |
| Slider 的滑块 | 当滑块由几层固定描边、外环或范围已知的阴影组成，值得测量同款滑块的复用收益。只缓存滑块本体，值、轨道、焦点与命中仍按实例处理。拖到分数设备像素位置时用原 painter。[滑块绘制](../../../src/scoop.ui.component/src/slider/thumb.scoop) |
| 树和菜单的展开箭头 | 已使用 Lucide 的稳定朝向可复用图标缓存。手绘折线本身很便宜，只有在密集列表中测得收益才增加缓存。展开过渡沿原有角度绘制，端点按实际 LTR／RTL 朝向取图。[树展开箭头](../../../src/scoop.ui.component/src/tree/arrow.scoop) |

Separator 的主体只需一个矩形，Skeleton 的脉动只改圆角矩形的透明度，Progress 的前景是宽度或位置随进度变化的矩形。这三类继续使用原绘制入口。筛选其他候选时可以直接比较一次贴图替换了多少次路径、描边或填充，以及同样的像素在实际界面中会出现多少次。[Separator](../../../src/scoop.ui.component/src/content/separator.scoop) · [Skeleton](../../../src/scoop.ui.component/src/content/skeleton.scoop) · [Progress](../../../src/scoop.ui.component/src/content/progress_ink.scoop)

## 6. 实测依据与实施验收

2026-12-06 在 Apple M4 Pro 上，用 release 程序分别在 384×384 的 Raster 和 Metal 目标绘制 16×16 个 shadcn Checkbox 标记，三态交替，几何已准备好。三次独立运行预热后各取九组，每组六帧，Metal 在组末等待 GPU 完成。下表为每帧耗时的中位数，单位为毫秒。这个负载衡量像素复用和逐项绘制成本，整页布局、首次建图和显式精灵批绘需单独测量。

| 后端 | 主题直接绘制 | 重放 Drawing | 三张共享小图 | 一页图集逐项绘制 |
| --- | ---: | ---: | ---: | ---: |
| CPU Raster | 0.991 | 0.760 | 0.123 | 0.305 |
| Metal | 0.951 | 0.543 | 0.196 | 0.186 |

红绿图块紧排时，两端的线性采样都把最右红像素读成 RGB(159, 96, 0)，复制一列红边后恢复为 RGB(255, 0, 0)。在 1× Metal 的已选标记上，整数位置贴图与直绘逐像素相同，水平移半个设备像素后有 103 个像素的通道差超过 2，最大差为 71/255。相同半像素位置重放 Drawing 的最大差也有 41/255。这是控件在该位置选择直接绘制的依据。用户提供的位图精灵可以照常做分数平移。

### 图标、Spinner 和透明度棋盘的对照

同一台机器、同尺寸离屏目标，采用每帧 256 个 16×16 图标或一个 320×32 颜色预览。文件与文件夹各占一半。Spinner 使用同一 SVG，实例角度交错，每帧前进一档。棋盘每帧都覆盖当次的半透明选色。SVG 文档、图片和页都在计时前准备完成。三次独立进程各取七组热样本，每组图标六帧、棋盘二十四帧，Metal 在组末等待完成。下表是各次中位数的中位数，单位为毫秒／帧。

| 每帧负载 | 绘法 | CPU Raster | Metal |
| --- | --- | ---: | ---: |
| 256 个文件／文件夹 | 直接画已解析的 SVG | 0.909 | 0.745 |
| 同上 | 按图标各共享一张小图 | 0.102 | 0.189 |
| 256 个 Spinner | 按当帧角度直接画 SVG | 0.891 | 0.702 |
| 同上 | 一张零度图，绘制时旋转 | 0.548 | 0.240 |
| 同上 | 在 24 个角度分别栅格化，按角度取图 | 0.236 | 0.185 |
| 一个颜色预览 | 逐格画 160 个矩形 | 0.049 | 0.086 |
| 同上 | 一张 320×32 的共享底图 | 0.016 | 0.032 |
| 同上 | 一张 16×16 的四格图块，贴 40 次 | 0.022 | 0.036 |

静态文件和文件夹在整数位置绘制，Metal 与直接画 SVG 逐像素一致，Raster 单通道最大差为 1/255。这项收益用两张独立小图即可取得，是否合页可用真实列表的批量绘制另测。把零度 Spinner 位图旋转 15° 时，Metal 有 84 个像素与直接画 SVG 的亮度差超过 8/255，最大差为 131/255。按角度单独生成的图块在对照的 0°、15°、45° 均与两个后端各自的直绘一致，两个已存角度之间的连续运动仍需矢量绘制。棋盘的两种缓存画法在 1× 对齐、叠加相同选色后都与逐格绘制一致。整图在这个尺寸占 40 KiB RGBA8，四格图块占 1 KiB，可跨不同尺寸的预览复用。

### 实际 UiHost 的冷帧与热帧

在同一台 M4 Pro 的原生 Metal 窗口绘制 16×16 个 shadcn Checkbox，三态交错，直接绘制与宿主共享两条路径都提前准备几何。每帧清屏、绘制全部标记，再读一个像素等待 GPU。三个独立进程各运行九轮，首轮单列，其余八轮交错两条路径的先后顺序。

| 每帧耗时（毫秒） | 主题直接绘制 | UiHost 共享外观 |
| --- | ---: | ---: |
| 各进程首轮的中位数 | 2.600 | 10.984 |
| 各进程热帧中位数的中位数 | 1.408 | 0.499 |

首次共享绘制包含离屏栅格化、建页快照和该窗口第一次 GPU 绘制。这个对照包含外观查找和真实绘图目标上的放置检查。两个窗口的独立测试以绘制回调计数确认同一对图块总共只生成两次，关闭一个使用者后由宿主管理剩余资源。

### 实施与验收

| 实施顺序 | 交付及验证 |
| --- | --- |
| 1. 区域、图集和 sprite | 在 graphics Cone 用无窗口 Raster、真实 GPU 绘制紧排及带护边图，覆盖 Nearest／Linear、透明边角、多页、重叠区域、有序半透明精灵、一般仿射回退。验证关闭来源后独立所有者可用、借用失效、回调抛错收尾、同／异 context |
| 2. 帧序列和 GIF | 用手工序列锁定精确边界、跳帧、末帧和独立消费者。用小 GIF 逐帧断言完整画布像素及时间，覆盖局部更新、透明索引、两种恢复方式、有限／无限／无循环扩展、零延时、单帧、坏帧，以及按需解码倒序读取 |
| 3. 播放与展示 | 用可控单调时间验证暂停和恢复保留剩余时长。真实窗口验证低帧率动图按需呈现、同素材错峰播放、遮挡／裁剪／恢复、Discarded、关闭及空闲，观察帧请求和 GPU 提交。换帧不触发重测量 |
| 4. 控件外观共享 | 测试同窗及同 context 双窗首次生成次数、后续命中、主题与局部覆盖、1×／1.25×／2×、半像素与玻璃回退。密集列表验证选中一个控件只改变该实例的行为和语义。Radio 的组透明度与 Switch 的 RTL、滑块中间位置按直绘对照。测冷建图、热帧耗时、页占用及静止帧数 |
| 5. 扩展到图标和重复底纹 | 文件树滚动时分开测新行挂载和热帧绘制，验证颜色、绝对描边和 DPI 改变后的像素。颜色选择器拖动时只更新前景。内置 Spinner 验证连续旋转、Reduced 及离屏停帧。另以步进加载动画验证同一图集页在不同周期、不同实例起点下共用 |

Surface 规范 §2、§5，UI 规范 §7，以及主题和控件规范给出相应合同。本次验证在本机 Raster 和 Metal 上运行，GIF 使用本机目标实际构建的 Skia 归档。`scoop example ui/atlas` 提供可直接运行的三帧动画示例。[编程材料更新工作流](https://github.com/scoop-lang/scoop/blob/main/docs/scoop-programming/UPDATE-WORKFLOW.md)

本机 release 验证通过 graphics 的 103 项测试、SVG 的 15 项测试及 Lucide 资产测试。窗口用例覆盖双窗只建一次图、逐帧呈现与空闲、单选组和切换控件的独立语义、减少动态时停帧，以及选色改变后棋盘和前景的实际合成。[双窗口像素对照](../../../src/scoop.ui.component/tests-cones/layout/tests/shared_markers.scoop) · [颜色预览](../../../src/scoop.ui.component/tests-cones/layout/tests/checker_preview.scoop) · [帧动画窗口](../../../src/scoop.ui.component/tests-cones/layout/tests/animated_images.scoop)
