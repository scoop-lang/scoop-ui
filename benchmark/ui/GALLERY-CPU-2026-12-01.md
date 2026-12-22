# macOS Gallery CPU 采样基线（2026-12-01）

在 release Gallery 的完整目录中，持续拖动滑块耗用单核的 **75.4%**，沿目录悬停 **64.6%**，滚动目录 **61.6%**，均为三轮中位数。只让右侧四个 Spinner 运行，把左侧目录从 70 项筛到 1 项，整个进程每个呈现帧的 CPU 从 **3.64 ms** 降到 **2.93 ms**。静态目录随动画帧产生的工作，以及连续输入引起的临时分配，可以独立复测。

## 连续操作

Apple M4 Pro，macOS 27.2.1，桌面 shadcn、系统配色，实测窗口含标题栏 1120 × 705 逻辑点，2× 缩放。Gallery 源码来自 `f8848e2ae`，工具链和预编译库为 `0.0.0-dev.20261201`（`8189a1c2f`），两个提交之间的 `sysroot/src` 和 runtime 无差异。构建使用 `--release --debug-info line-tables --keep-symbols --emit-debug-file --emit symbols`。

三轮各启动一个新进程，使用相同的前台鼠标和键盘事件。每段约 9 秒，切页、预热、截图和读取辅助功能树均在段外。CPU 取目标进程用户态加内核态 CPU 时间除以墙钟时间，100% 对应占满一个核。前两轮使用 Instruments Time Profiler，第三轮关闭采样器。

| 场景及每轮输入 | CPU 第一轮 | CPU 第二轮 | CPU 关闭采样器 | 两轮 CPU 样本 |
| --- | ---: | ---: | ---: | ---: |
| Button 页面静止 | 0.01% | 0.01% | 0.04% | 4 |
| 目录悬停，540 次移动，60 Hz | 66.2% | 63.4% | 64.6% | 10,977 |
| 目录往返滚动，540 次，60 Hz，每次 16 点 | 62.4% | 61.6% | 58.0% | 10,759 |
| 在 Settings、Workspace、Data、Conversation 四页间点击 20 次 | 32.8% | 33.0% | 33.2% | 5,645 |
| 在目录搜索框输入和退删 `input`，65 次按键 | 33.0% | 32.2% | 32.9% | 5,736 |
| 连续拖动音量滑块，540 次拖动，60 Hz | 75.8% | 75.4% | 73.0% | 13,069 |
| 在 Data app 点击金额表头排序 23 次，24 条记录，每页 5 条 | 26.3% | 26.2% | 26.9% | 4,613 |
| 在 Button 页切换深浅主题 17 次 | 16.5% | 16.7% | 16.6% | 2,889 |
| Spinner 页面静止，按钮显示 Start | 0.01% | 0.01% | 0.01% | 3 |

悬停前后的窗口像素差异局限于一个目录按钮。三轮滚动条都从 0 移到 0.182，搜索结果都收窄到 Input、Input OTP、Input Group，滑块都从 35 变到 67，排序后的前五条记录和最终页面也一致。

## CPU 花在哪里

下表按各场景两轮合并的进程运行态样本计数。除 `fesetenv` 统计栈顶外，其余列均包含子调用，同一栈内的递归只计一次。各列可能重叠。GC 列取并行标记池 `run_worker` 和收集入口 `scoop_gc_collect_*` 的并集，覆盖主线程及工作线程。

| 场景 | UiRoot.paint | GC | 组件树 reconcile | Paragraph.createLayout | RootSemantics.publish | fesetenv 自身 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 悬停 | 36.6% | 22.2% | 0.2% | 0.0% | 11.4% | 6.5% |
| 滚动 | 37.2% | 20.5% | 0.3% | 0.0% | 12.2% | 6.3% |
| 切换应用页 | 27.8% | 19.5% | 14.0% | 3.0% | 11.4% | 6.2% |
| 输入筛选 | 24.0% | 22.4% | 17.2% | 7.4% | 6.9% | 3.7% |
| 拖动滑块 | 30.9% | 29.5% | 20.4% | 7.9% | 7.7% | 2.9% |
| 表格排序 | 29.8% | 18.7% | 10.4% | 2.8% | 13.6% | 5.9% |
| 切换主题 | 44.9% | 19.1% | 7.1% | 11.8% | 8.8% | 4.5% |

**场景回放和输入几何。** 悬停和滚动各有约 31% 的样本经过 `ScrollControl.scene`，约 27% 经过 `ActionInk.scene`。缓存命中后，`CachedScene.replay` 仍会呈现子节点、回放绘图、放置输入区域和语义几何。可先跟踪仅右侧动画变化时，左侧目录重复执行了哪些操作。[子节点呈现](../../src/scoop.ui/src/layout/present.scoop#L90) · [缓存回放](../../src/scoop.ui/src/layout/scene_cache.scoop#L49) · [按钮场景](../../src/scoop.ui.component/src/actions/ink.scoop#L235)

**语义发布和原生往返。** 帧被接受时，`RootSemantics.complete` 遍历已挂载的语义句柄、应用几何并请求发布。`publish` 刷新激活点并提交原生投影。悬停有 5.1% 的进程样本位于 `semanticActivation`。栈顶的 `fesetenv` 可追到 `geometryHit`、Canvas 状态作用域和文字绘制边界等调用返回 Scoop 时的浮点环境恢复。可优先减少未变几何的重新命中测试、发布和原生往返。[语义帧完成](../../src/scoop.ui/src/accessibility/root.scoop#L208) · [激活点命中测试](../../src/scoop.ui/src/accessibility/activation.scoop#L11) · [原生调用返回](https://github.com/scoop-lang/scoop/blob/main/runtime/src/thread/transitions.c#L199)

**状态变化和排版。** 拖动滑块时，20.4% 的样本经过 `reconcile`，14.8% 经过布局测量，7.9% 进入原生段落布局。筛选输入也同时触发这三条路径。Gallery 在构造 Slider 页时读取音量并生成带数值的文字，同一根组件也构造目录。可先缩小局部状态变化影响的组件范围，再核对段落宽度、内容身份和布局复用。[Gallery 根组件](../../src/scoop.ui.component/examples/shadcn/src/gallery.scoop#L71) · [音量文字](../../src/scoop.ui.component/examples/shadcn/src/slider.scoop#L38) · [组件更新](../../src/scoop.ui/src/runtime/direction.scoop#L56) · [段落缓存](../../src/scoop.ui/src/text/cache.scoop#L22)

## 托管分配和 GC

另启八个 release 进程，仅打开 `SCOOP_GC_STATS=1`。每项操作都与同页静止进程配对，使用相同的打开页面、鼠标初始位置、9 秒测量和退出流程。第二轮反转运行顺序。表中为两个进程**退出时的累计分配量之差**，包括交互收尾时产生的分配。该计数衡量对象分配总量，进程驻留内存另行计量。

| 9 秒操作 | 第一轮额外托管分配 | 第二轮额外托管分配 | 额外 minor GC（两轮） | 额外 full GC（两轮） |
| --- | ---: | ---: | ---: | ---: |
| Button 页目录悬停 | 3.917 GiB | 3.922 GiB | 1,006 / 994 | 14 / 14 |
| Slider 页持续拖动 | 4.642 GiB | 4.675 GiB | 646 / 643 | 49 / 49 |

结合 CPU 栈，GC 工作线程和收集入口在悬停占 22.2%，在拖动占 29.5%。前台分配慢路径里可见 `ArrayList.grow`，拖动时也见到 `HashStorage` 构造和样式选项构造。可以用上表的字节差验证减少临时对象的收益，具体对象类型的字节占比仍需按分配点计数。[累计分配口径](https://github.com/scoop-lang/scoop/blob/main/runtime/src/gc/statistics.c#L44) · [工作线程](https://github.com/scoop-lang/scoop/blob/main/runtime/src/gc/mark_pool.c#L76)

## 隔离目录成本

在同一窗口启动四个 Spinner，保持详情位置、主题和动效设置一致。第一轮按 70 → 1 → 70 项切换目录并采栈，第二轮按 1 → 70 → 1 项切换并关闭采样器。每段稳定运行 12 秒。筛选态的搜索框含有查询词，并显示清除按钮。下表是每种目录状态三个区间的中位数。

| 目录 | 进程 CPU | 实际呈现帧/秒 | 估算 CPU 毫秒/呈现帧 |
| --- | ---: | ---: | ---: |
| 70 项 | 51.9% | 142.5 | 3.64 |
| 1 项 | 40.3% | 137.7 | 2.93 |

帧率来自稳定区间内完整的 Metal 呈现回执统计窗口。每帧 CPU 取该区间的进程 CPU 秒/墙钟秒除以帧率。缩短目录后每帧约少 **0.72 ms（20%）**。对应采样中，`CachedScene.replay` 从 32.3% 降到 13.5%，`ActionInk.scene` 从 28.1% 降到 8.8%，`RootSemantics.publish` 从 12.9% 降到 6.7%。点击 Stop 后两次测量均约 0.02% CPU。该对照可用于复测静态子树在相邻区域持续动画时的成本。[目录构造](../../src/scoop.ui.component/examples/shadcn/src/gallery.scoop#L273) · [Spinner 场景](../../src/scoop.ui.component/examples/shadcn/src/actions.scoop#L177)

## 原生往返从哪里来

在相同的 release Gallery 中给 `NativeSafe` 和 `NativeBorrowed` 的返回路径加计数，悬停 9 秒发生 13,867,078 次返回（154 万次/秒），滚动 9 秒发生 13,387,823 次（149 万次/秒）。两段的 FPCR 控制字始终与 Scoop 默认值一致，非零 FPSR 状态位的比例分别是 8.95% 和 9.11%。计数使用单独的诊断进程。下表取最初两轮 Time Profiler，按每个 `scoop_rt_leave_native_safe` 样本向上找到的第一个 Scoop 调用方归类。

| 场景 | 普通安全返回样本 | 来自 `geometryHit` | 其中来自无障碍激活点重算 |
| --- | ---: | ---: | ---: |
| 目录悬停 | 884 | 232（26.2%） | 213 / 232（91.8%） |
| 目录滚动 | 890 | 257（28.9%） | 245 / 257（95.3%） |
| 滑块拖动 | 482 | 195（40.5%） | 190 / 195（97.4%） |

前述 Spinner 对照也能看到目录规模的影响。保持右侧动画，依次展示 70、1、70 个目录项，每段 12 秒，普通安全返回栈分别出现 521、141、554 个 1 ms 样本，折合每个呈现帧约 0.30、0.09、0.32 ms。

`RootSemantics.publish` 会让每个活动句柄重新求激活点。每个可用目标最多尝试 25 个候选位置，候选位置经 `InputArea.hitTest` 进入 `InputRouter.hit`，再按前后顺序扫描已放置区域。可先让仅颜色等绘制变化的帧复用激活点。目标、前景遮挡、输入边界、变换、裁剪或内容修订影响命中时重新计算。需要扫描时，可随场景保存保守的窗口坐标包围盒，在 Scoop 侧排除明确落在区域外的候选，其余仍走现有精确路径。帧外语义更新继续按现有时机发布。[语义发布](../../src/scoop.ui/src/accessibility/root.scoop#L64) · [候选激活点](../../src/scoop.ui/src/accessibility/activation.scoop#L11) · [命中遍历](../../src/scoop.surface/src/shared/input/scene.scoop#L141) · [发布约定](../../docs/specs/SCOOP-UI-ACCESSIBILITY-SPEC.md#L29)

悬停和滚动的安全返回样本中，另有 6.8% 和 5.7% 来自 `textPaintBounds`。不可变 `TextLayout` 已在原生对象上缓存绘制边界，但每次读仍跨 FFI 并获取互斥锁。可在 Scoop 的布局对象上惰性保存首次成功返回的矩形，每次读取沿用所属线程与关闭状态检查。[Scoop 属性](../../src/scoop.graphics.text/src/layout.scoop#L47) · [原生查询](../../src/scoop.graphics.text/native/shared/text_paint.cpp#L6)

## macOS arm64 返回路径对照

两个原型只改了普通 `NativeSafe` 和 `NativeBorrowed` 调用的返回。FPCR 偏离 Scoop 默认控制字时走原有完整恢复。FPCR 正常时，第一个原型读取 FPSR 并按需清零，第二个直接写零。两者均保留 GC 握手及嵌套回调的宿主浮点环境恢复，并分别通过已有 gateway/transition 测试和本机 81 组 FPCR/FPSR 状态组合的对照。[返回路径](https://github.com/scoop-lang/scoop/blob/main/runtime/src/thread/transitions.c#L199) · [浮点契约](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-RUNTIME-SPEC.md#L988) · [嵌套回调测试](https://github.com/scoop-lang/scoop/blob/main/runtime/tests/float_environment_test.c#L30)

每个原型与原版各做四对交替前台回放，使用新进程，悬停和滚动各以 60 Hz 输入 9 秒。下表是未挂采样器时的进程 CPU 中位数，100% 表示占满一个核心。各组的实测呈现帧率中位数在 143.3 至 143.9 帧/秒之间。按需清零的第一对启动时后台尚有反汇编工具，在最后完整重跑该对并采用补测值，原始两次结果一并保留。

| FPCR 正常时的原型行为 | 悬停 CPU，原版 → 原型 | 滚动 CPU，原版 → 原型 |
| --- | ---: | ---: |
| 读取 FPSR，仅在非零时清零 | 64.47% → 63.76% | 60.34% → 60.40% |
| 直接写零到 FPSR | 63.18% → 62.26% | 59.85% → 60.73% |

按需清零的四对悬停均有下降，滚动两对上升、两对下降。直接写零在滚动四对中都更耗 CPU。结合独立计数和调用栈，首轮跨平台改动优先减少每帧的命中查询和重复属性读取，用相同输入复测返回次数与每帧 CPU。

原版和两个原型另各跑一轮 Time Profiler。原版普通安全返回栈在 `fesetenv` 的栈顶样本，悬停 385 个、滚动 327 个，两个原型在该栈上均为零。按需清零原型的两段交互，各有 249 个栈顶样本落在读取 FPSR 的指令地址。直接清零原型分别有 282、275 个落在写入 FPSR 的指令地址。

逐轮 CPU、Metal 帧率、调用计数、按调用方分组的数据、Instruments trace 和两个实验补丁存放在仓库外的 `scoop-work/ui-native-return-20261201/`。这组运行时对照来自 Apple M4 Pro。x86-64 还有 CRT 浮点环境和 MXCSR 的处理，回调返回宿主时也要恢复该层保存的状态。[x86-64 实现](https://github.com/scoop-lang/scoop/blob/main/runtime/src/platform/arch/x86_64_float_environment.c#L8)

## 复测口径

Time Profiler 的样本权重为 1 ms，只取 Gallery PID 的 Running 行，每段首尾各去掉 30 ms。主交互共 53,695 个样本，其中 2 个缺调用栈，计入分母。Scoop 函数名以本次构建的符号观察和同址机器符号解析。统计覆盖 Gallery 进程的全部线程，GPU 执行时间和 WindowServer 有各自的计量范围。

原始 Instruments trace、可执行文件、dSYM、符号表、输入驱动、截图、GC 计数及按场景整理的函数表与折叠栈保存在仓库外的 `scoop-work/ui-gallery-cpu-20261201/`。优化后可在相同窗口、缩放、主题和输入节奏下比较进程 CPU、每个呈现帧的 CPU 和每轮累计分配。[函数级采样说明](https://github.com/scoop-lang/scoop/blob/main/tests/benchmarks/PROFILING.md)

一次准备动画对照时，Gallery 在通过搜索进入 Spinner 页、计时开始前以 `UnwrapException` 退出。同一输入在默认和启用 FPS 回执的进程各复查一次，均正常退出。正式动画对照通过目录直接打开 Spinner，以上各项计时均正常完成。
