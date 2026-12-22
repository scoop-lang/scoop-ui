# iPhone Gallery 的 GC 和 C 调用成本

目录拖动时，GC 占进程运行态样本的 **16.54%**，普通 C 调用的根帧和线程切换占 **5.94%**。最值得分别跟踪的是绘制中的临时分配，以及占普通往返 **34.7%** 的 `geometryHit`。空根帧占普通调用的 **89%**，适合做 runtime 快路径实验。无障碍文本有一项已实测能删去的重复发布，固定短滚中普通往返减少 **6.67%**，每帧 CPU 收益尚未得到确认。

## 进程 CPU 采样

iPhone 13 Pro Max，iOS 27.2.1，Release Gallery。每次回放在 iOS 窗口触点入口注入 3 轮上拖、下拖，共 120 个窗口触点事件，每次拖动都检查目录项沿预期方向移动。合并三次原版 Time Profiler 回放，分别有 901、923、988 个进程运行态样本。另一次独立回放测试设置页进出 4 次和目录无障碍短滚往返 4 次。下表按目标进程的操作窗口计数，样本权重均为 1 ms。[窗口触点入口](../../src/scoop.window/native/ios/view.m#L75)

| 采样位置 | 6 次拖动，三轮合计 | 设置页和短滚，一轮 |
| --- | ---: | ---: |
| 进程运行态样本 | 2,812 | 862 |
| GC 收集入口或并行标记工作线程 | 465（16.54%） | 160（18.56%） |
| 其中叶样本在对象引用扫描 `scoop_gc_mark_range` | 127（4.52%） | 21（2.44%） |
| 发布和弹出 caller root frame | 67（2.38%） | 8（0.93%） |
| 普通 C 入口和返回的其他线程切换工作 | 100（3.56%） | 15（1.74%） |
| 上两行中取线程、查模式或解析 TLS 的叶样本 | 96（3.41%） | 13（1.51%） |

根帧和线程切换按栈中最内层的边界 helper 互斥归类，剔除了浮点环境处理，C 函数正文单独执行。96 个叶样本位于 `scoop_thread_require_managed`、`scoop_thread_current_required` 或 Darwin TLS 解析器。GC 列覆盖主线程与工作线程，其中拖动有 108 个、切页和短滚有 113 个收集样本在非主线程。两条 GC 行存在包含关系。

用相同的函数范围重算 M4 Pro 的既有 macOS Gallery 原版栈，目录悬停、滚动和拖动滑块中，GC 分别占 22.04%、20.30%、28.79%。根帧与普通 C 状态切换分别占 3.19%、2.86%、1.10%。两个平台上，分配和收集都值得独立于 FFI 优化。[桌面回放与原始采样口径](GALLERY-CPU-2026-12-01.md#cpu-花在哪里)

## GC 是怎样触发的

另起计数版进程。从交互起止时的 runtime 累计指标取差，六次拖动两轮分别分配 **246.27 MiB、235.25 MiB** 托管对象，发生 **205、202 次 minor GC**，每轮另有一次 full GC。两轮累计 GC 暂停为 129.19、128.38 ms，其中根扫描 14.04、14.02 ms，等待线程停下 0.097、0.094 ms。这些计时是运行时的墙钟分段。工作线程可以并行消耗 CPU。[计数实现](https://github.com/scoop-lang/scoop/blob/main/runtime/src/gc/statistics.c#L44) · [GC 阶段计时](https://github.com/scoop-lang/scoop/blob/main/runtime/src/gc/collector.c#L157)

三次拖动采样中，379 个运行态栈经过了分配慢路径，其中 357 个同时在收集。沿慢路径向上找到的 Scoop 分配调用方包括 `StylePainter.paint`（42 个样本）、`ArrayList.grow`（39）、`physicalStyle`（32）、`SurfaceOptionsBuilder.snapshot`（28）。这些计数衡量在慢路径采到的 CPU，精确的分配字节数只在上述整段范围测得。适合先复测重复绘制同一组件时的样式构造、快照复制和列表增长。[绘制](../../src/scoop.ui.style/src/painter.scoop#L18) · [方向样式转换](../../src/scoop.ui.style/src/theme/geometry.scoop#L72) · [样式快照](../../src/scoop.ui.style/src/theme/option_builders.scoop#L31) · [列表扩容](https://github.com/scoop-lang/scoop/blob/main/sysroot/src/scoop.core/src/array_list.scoop#L27)

## 一次普通 C 调用经过什么

编译器先发射 `push_caller_roots`、`enter_native_safe`，再调实际 C 函数。返回后发射 `leave_native_safe`，重读需要重定位的引用，最后 `pop_caller_roots`。四个 helper 分别取得当前线程，其中三个还检查 managed 模式与深度。进入 C 时冻结当前托管栈段，返回时与 GC 协调。即使本站点的显式根数为零，冻结栈段和外层根仍可能含有活引用。[代码生成](https://github.com/scoop-lang/scoop/blob/main/compiler/codegen/src/function/call/native.rs#L122) · [线程状态](https://github.com/scoop-lang/scoop/blob/main/runtime/src/thread.c#L284) · [返回握手](https://github.com/scoop-lang/scoop/blob/main/runtime/src/thread/transitions.c#L180) · [收集器扫描](https://github.com/scoop-lang/scoop/blob/main/runtime/src/gc_binding/collector_roots.c#L33)

| 交互，两轮独立进程 | 普通 C 调用 | 显式根为零 | push / pop 对数 | 返回握手走等待分支 |
| --- | ---: | ---: | ---: | ---: |
| 6 次拖动 | 1,113,042 / 1,062,349 | 89.35% / 89.36% | 1,113,042 / 1,062,349 | 0 / 0 |
| 设置页和短滚 | 365,261 / 360,659 | 83.36% / 83.32% | 365,261 / 360,659 | 0 / 0 |

这些调用均为 NativeSafe。两轮拖动分别进入 539、518 次托管回调，根帧 push 在这两个窗口内遍历既有根链的次数都是 0，获取新的 OS 栈范围也是 0 次。现有实现为并发收集保留的 RETURNING 握手仍然必要。正常 UI 中可针对重复的 TLS 查询和根帧操作下手。[根帧实现](https://github.com/scoop-lang/scoop/blob/main/runtime/src/thread/roots.c#L3) · [栈范围检查](https://github.com/scoop-lang/scoop/blob/main/runtime/src/thread.c#L73)

M4 Pro 的原生 C 对照只执行一对 push/pop，线程已处于 managed 状态。没有外层帧时，零个、一个、四个根条目的线程 CPU 中位数分别为 3.99、4.18、4.91 ns。加一层外部根帧后，空帧 push/pop 为 4.25 ns。这个计时不含入 C 和返回的状态切换。

两个 runtime 原型分别测量了不同的改动。

- **内联线程查询和栈范围快路径。** 保留四个 ABI 调用、TLS 读取、模式检查、根帧和 GC 握手。在 iPhone 上交替运行原版和原型各 6 个进程，六次拖动整段进程 CPU 的配对中位数为 −0.11%，每个实际呈现帧为 +0.33%，两项均为 3/6 对更低。这个改动单独带来的变化小于本次回放波动。
- **把空根帧的 push 并进入口、pop 并进返回。** 私有 C 原型仍保留每次独立的空根帧、精确栈段、LIFO 和 RETURNING 协议，每半程只取一次线程指针。M4 Pro 上用同一基准二进制交替运行两种路径，每次 400 万次单工作线程往返。12 对中有 11 对更快，整段墙钟时间折合每次从 18.50 ns 降为 17.47 ns，配对中位数 −5.04%。另用冻结栈里保有活对象的空根帧，验证与移动 minor/full GC 交错时都能重定位。iPhone Gallery 的编译器尚未生成这种合并调用。[既有 native 基准](https://github.com/scoop-lang/scoop/blob/main/runtime/tests/native_transition_benchmark.c#L69) · [移动 GC 交错测试](https://github.com/scoop-lang/scoop/blob/main/runtime/tests/native_safe_handshake_test.c#L113)

## C ABI 与调用频率

iPhone 上另起无逐调用计数的 Release Gallery，从 UIKit 调用 Scoop，再由 Scoop 循环调真正的 C 函数。每段完成 120,000 次操作，每进程轮换顺序测 8 轮，取 6 个原版进程中位数的中位数。计时使用执行线程 CPU，包含 Scoop 循环。独立计数核对了普通整数和双浮点结构各 960,000 次普通 C 调用，16 次一批的版本只有 60,000 次。

这项短调用对照的整个计数窗口合计 1,980,000 次 NativeSafe 往返和 40 次托管回调，进程的托管分配增量只有 1,280 字节。拖动时观察到的数百 MiB 分配需要沿 UI 的对象构造路径归因。

| 每次逻辑操作 | ns/次 |
| --- | ---: |
| 整数加一，普通 C 调用 | 33.54 |
| 同样的整数加一，合规的 `@GCLeaf` C 函数 | 1.59 |
| 同一个普通 C 函数每批执行 16 次整数加一 | 2.14 |
| 传入并返回两个 Double 的 C-layout 结构，普通 C 调用 | 33.11 |
| 同样的结构和计算，`@GCLeaf` | 1.72 |

反汇编显示，上述标量和结构均直接调用目标 C 符号。Gallery 的 `geometryHit` 也在寄存器中传资源指针与两个坐标。该函数的工作量会随裁剪链和路径复杂度增长。`canvasScope` 分配子画布，`GraphicsResource.close` 释放底层资源。评估这些入口时，减少查询或合并操作能同时省去往返与 C 正文工作。`@GCLeaf` 适用于完整调用链都短时、无阻塞、无回调并满足 GC 契约的函数。[目标 C ABI](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-IMPL-SPEC.md#L728) · [GCLeaf 契约](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-SPEC.md#L3492) · [几何命中](../../src/scoop.graphics/native/shared/geometry.cpp#L170) · [画布作用域](../../src/scoop.graphics/native/shared/canvas.cpp#L13)

逐个解码两轮拖动里实际执行过的普通 C 站点，1,022,949 / 976,466 次（91.91% / 91.92%）直接跳转到有名的原生函数。另外 90,093 / 85,883 次通过寄存器中的函数指针间接调用。这两个窗口的命名调用目标里均没有编译器生成的 outbound storage bridge。这个结论只覆盖实际执行到的签名和站点。

一个可逐项核查的 leaf 候选是 `drawingCompatible`，机器代码对应的 C++ 只读取两个资源的 GPU context 并比较指针，两轮分别调用 4,206、4,010 次，约占普通往返的 0.38%。图形资源的 owner 检查调用 `currentThreadId`，它已使用 `@GCLeaf`。[兼容性查询](../../src/scoop.graphics/native/shared/recording.cpp#L64) · [指针比较](../../src/scoop.graphics/native/shared/graphics.h#L204) · [当前线程声明](https://github.com/scoop-lang/scoop-base-cones/blob/main/src/scoop.platform/src/concurrent/thread.scoop#L148)

## 调用从哪里来

在每次 NativeSafe 入口记录 statepoint 返回 PC，按同一真机二进制的符号表定位，再与调用站点反汇编比对。计数覆盖全部普通 C 边界，两个窗口都没有丢失站点。以下为离该边界最近的 Scoop 函数，含被内联的调用。

| Scoop 调用方 | 第一轮拖动 | 第二轮拖动 |
| --- | ---: | ---: |
| `geometryHit` | 386,374 | 369,066 |
| `GraphicsResource.close` → `scoop_graphics_drop` | 141,002 | 134,416 |
| `canvasScope` | 116,368 | 110,932 |
| `NativeAccessibilityProjection.text` | 95,652 | 91,182 |
| `NativeAccessibilityProjection.publishNode` 内的直接调用 | 47,933 | 45,693 |

这五处合计占两轮边界次数的 70.74%、70.72%。`geometryHit` 可先从无障碍激活点的重复命中测试入手。对画布作用域，可将连续绘制操作放入同一个真正需要的作用域，并核对裁剪、变换与异常退出时的状态恢复。[激活点候选](../../src/scoop.ui/src/accessibility/activation.scoop#L25) · [画布状态恢复](../../src/scoop.graphics/src/drawing/canvas.scoop#L76)

表中前四项覆盖的五个机器调用站点都把静态根条目数 0 传给 `push_caller_roots`。它们合计贡献 739,396 / 705,596 个空根帧，约占对应窗口全部空根帧的 74%。可用现有 Gallery 在这些真实站点上复测编译器合并空根帧的收益。

在 `geometryHit` 的 arm64 调用点，编译器会在发布前写零 24 字节根帧和 64 字节 transition，随后 runtime 填入各字段，退出时清理。在 M4 Pro 上另做一组 C 对照，保留全部四个边界 helper，只比较是否发射这两次预清零。反汇编确认对应的写零指令只出现在对照版。每次 400 万次单线程往返，12 对测量中省去预清零的版本均更快，两版中位数为 18.05 和 17.50 ns，配对中位数节省 0.55 ns（3.04%）。这组对照与空帧合并各自独立，两项收益需在同一生成代码上复测。[发射根帧](https://github.com/scoop-lang/scoop/blob/main/compiler/codegen/src/function/call/native.rs#L108) · [发射 transition](https://github.com/scoop-lang/scoop/blob/main/compiler/codegen/src/function/call/native.rs#L153) · [发布时写入](https://github.com/scoop-lang/scoop/blob/main/runtime/src/thread/transitions.c#L153) · [退出清理](https://github.com/scoop-lang/scoop/blob/main/runtime/src/thread/transitions.c#L225)

## 实测减少无障碍文本的 C 调用

iOS 的几何更新目前会回退到完整节点发布。`publishNode` 先调用 `put`，再逐一发布名称、描述、自动化 ID、值、错误和 URL 六个文本字段。iOS 共享的 C++ 后端中，`put` 为本次待提交的节点创建全新的 `State`，六个字段初始都是空的 optional。Scoop 遇到 `None` 时，再传空指针与长度 −1，C++ 将同一个字段设为空。两轮拖动由这个分支产生 72,326 / 68,946 次调用，分别占全部普通往返的 6.50% / 6.49%。[iOS 几何发布选择](../../src/scoop.window/platform/ios/abi.scoop#L61) · [节点发布](../../src/scoop.window/src/accessibility/bridge.scoop#L138) · [清空分支](../../src/scoop.window/src/accessibility/bridge.scoop#L256) · [C++ 待提交状态](../../src/scoop.window/native/accessibility/publication.cpp#L82)

私有 iOS 原型在刚执行 `put` 的路径上跳过六个字段中的 `None`。`Some("")` 仍然调用 C 入口并发送零长度字符串。用相同的 C++ 发布实现对六个字段逐项测试有值、空字符串、缺失、Unicode、上次有值本次清除和中途 abort，十次发布后仍能从快照读回预期的状态。[文本转换](../../src/scoop.window/native/accessibility/publication.cpp#L45) · [提交快照](../../src/scoop.window/native/accessibility/tree.cpp#L270)

在 4 轮目录上下短滚中，两个原版计数进程都发生 **81,138** 次普通 C 调用，两个原型进程都是 **75,730** 次。差值正好是原版的 **5,408 次**空字段发布，占这段全部普通往返的 **6.67%**。四个进程对有值字段都调用了 1,744 次，托管分配增量都是 18,432,328 字节。拖动时原型同样将空字段发布降为 0，实际呈现帧数会随轮次变化，因此采用固定短滚的数字衡量减少了多少往返。

在真机上对比原版和原型的 UIKit 无障碍树。目录、设置、返回目录分别有 31、23、31 个可访问元素。每个元素的标识符、标签、提示、值、traits 及元素顺序完全一致。

端到端计时使用关闭逐调用计数的 Release 构建。两版都重建了相同的受影响系统库，交替安装，每种交互各运行 6 对独立进程。第三行是第二行内的短滚窗口。CPU 变化先在同一对内比较，再取中位数。

| 操作窗口 | 原版整段 CPU 中位数 | 原型整段 CPU 中位数 | 整段 CPU 配对变化 | 原型整段 CPU 更低 | 每个呈现帧 CPU 配对变化 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 6 次目录触点拖动 | 970.5 ms | 924.8 ms | −4.72% | 6/6 | +0.10%（6 对） |
| 设置页进出和 8 次目录短滚 | 877.8 ms | 884.4 ms | +0.42% | 3/6 | −6.18%（6 对） |
| 其中 8 次固定短滚 | 188.5 ms | 184.9 ms | +1.85% | 3/6 | −10.80%（5 对） |

拖动的每对整段 CPU 都更低，原型呈现帧数的配对变化为 −3.64%，按呈现帧折算后只有 3/6 对更快。固定短滚的整段 CPU 变化从 −10.80% 到 +22.71%。每个进程都提交了 8 帧且目录位置逐次正确，第 6 对的两版在短滚窗口内均记录到 0 个实际呈现帧，因此该对只参与整段 CPU 比较。这次原型确定消除了冗余调用，单帧成本和切页整段成本的变化仍在回放波动范围内。

## 真机环境和数据

工具链 `0.0.0-dev.20261201`，工作区 `f8848e2ae`。原版、计数版和各个原型使用独立目录。CPU 对照在前台运行，热状态正常、低电量模式关闭。每帧 CPU 使用进程用户态加内核态 CPU 除以 Metal 实际呈现帧数。仓库外的 `scoop-work/ui-interop-iphone-20261201/` 保存 `raw/`、两次新录的 Instruments trace、按站点统计、反汇编、独立原型和复测脚本。采样、调用计数、线程内联和文本发布原型的汇总分别是 `trace-summary.json`、`diagnostic-summary.json`、`timing-summary.json` 和 `text-summary.json`。三次拖动采样包括本次拖动 trace 及之前两份原版真机记录。测量结束后已装回手机上备份的原版 Gallery，核对了设备上宿主及 Scoop framework 的 Mach-O UUID。[前次真机采样](NATIVE-THREAD-ATTACH-2026-12-01.md#iphone-13-pro-max-真机)
