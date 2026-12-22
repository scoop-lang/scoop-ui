# Gallery 原生调用返回时的浮点环境

## iPhone 上的热点

iPhone 13 Pro Max，iOS 27.2.1。对 Gallery 的 3 轮目录上拖、下拖使用 Time Profiler，共得到 901 个进程运行态样本，权重各 1 ms。60 个样本的调用栈经过 `scoop_rt_leave_native_safe`，其中 34 个叶样本在系统 `fesetenv`，占全部进程样本的 3.77%。[真机输入和采样窗口](NATIVE-THREAD-ATTACH-2026-12-01.md#iphone-13-pro-max-真机)

通过 LLDB 在这台手机上反汇编 `libsystem_m.dylib`，并核对本机 Xcode DeviceSupport 中同一 UUID 的映像。这版 `fesetenv` 从参数指向的内存读取两个 64 位值，依次写 FPSR、FPCR，返回 0。系统的 `FE_DFL_ENV` 这 16 字节全为零。Scoop 调用该函数成功后又把 FPCR 写零，所以一次普通原生调用返回会产生一次 FPSR 写、两次 FPCR 写。FPCR 控制舍入、trap 和非正规数处理，FPSR 保存累积异常等状态。[Scoop AArch64 实现](https://github.com/scoop-lang/scoop/blob/main/runtime/src/platform/arch/aarch64_float_environment.c#L7) · [Arm AAPCS64 浮点寄存器](https://github.com/ARM-software/abi-aa/blob/main/aapcs64/aapcs64.rst#simd-and-floating-point-registers)

将 34 个叶样本的指令地址对齐到 4 字节，再与真机反汇编比对，25 个落在写 FPSR 的地址，3 个落在写 FPCR 的地址，5 个落在随后的返回值赋值，1 个落在读取环境的指令。采样 PC 能定位热点附近的指令，单条指令的延迟需通过计时实验测量。

用 iOS 目标产物的符号表回查离返回边界最近的 Scoop 调用方，14 个样本来自 `geometryHit`。这 14 个样本的上层均有 `semanticActivation` 和 `RootSemantics.publish`。每次发布遍历活动节点并刷新激活点；每个点最多尝试 5 × 5 个位置，逐个走实际的输入命中路径。在几何、输入区域、遮挡、节点可用性等相关输入未变时复用激活点，是可以继续实测的跨平台优化。另有 4 个样本来自 `canvasScope`，其上层均为 `Canvas.withState`。[节点发布](../../src/scoop.ui/src/accessibility/root.scoop#L96) · [激活点选择](../../src/scoop.ui/src/accessibility/activation.scoop#L11) · [几何命中](../../src/scoop.graphics/src/native/geometry.scoop#L43)

## 返回路径和回调的契约

普通 `NativeSafe` 和 `NativeBorrowed` 共用 `leave_native`。任意 native callee 可以修改控制环境，所以返回时须重新建立 Scoop 的最近偶数舍入、关闭 trap 和保留 subnormal。源码没有浮点状态标志 API，也不承诺标志跨原生调用累积。现实现会清零状态，下列原型都保留这一可由后续 C 代码检查的行为。仅用线程本地布尔值记住“已初始化”无法发现后续 C 调用修改了硬件寄存器。[语言浮点语义](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-SPEC.md#L2028) · [运行时边界](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-RUNTIME-SPEC.md#L988) · [公共返回路径](https://github.com/scoop-lang/scoop/blob/main/runtime/src/thread/transitions.c#L199)

所有临时原型都只替换普通 native 返回时那一次重设。**直接写**按真机系统库的顺序，各写一次 `FPSR = 0`、`FPCR = 0`。**按需重设**先读 FPCR，控制字非零时执行现有完整重设，控制字为零时再读 FPSR，只在状态非零时清零。**只用系统库**直接调用 `fesetenv(FE_DFL_ENV)`，省去 Scoop 的额外 FPCR 写和那层包装调用。各原型均保留 GC 握手。bootstrap、托管回调和静态 NoGC 回调仍通过原来的 guard 保存和恢复每一层宿主自己的控制与状态。已在 macOS arm64 和 iOS arm64 模拟器运行仓库的 gateway/transition 定向测试，覆盖 NativeSafe、NativeBorrowed、外部线程和嵌套回调的不同舍入与异常标志。[定向测试](https://github.com/scoop-lang/scoop/blob/main/runtime/tests/float_environment_test.c#L30) · [宿主保存与恢复](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-RUNTIME-SPEC.md#L990)

在同一系统映像中，`fegetenv` 读取完整 FPSR 和 FPCR。当前 AArch64 回调 guard 还在入口单独保存 FPCR，出口在 `fesetenv(saved)` 后再写一次保存的 FPCR。若单独优化这一支，必须逐层恢复任意宿主原值。此前相同拖动手势每轮约 500 次托管回调，本次计数则有约 109 万次普通原生返回。[回调 guard 实现](https://github.com/scoop-lang/scoop/blob/main/runtime/src/platform/arch/aarch64_float_environment.c#L14) · [真机回调计数](NATIVE-THREAD-ATTACH-2026-12-01.md#iphone-13-pro-max-真机)

## 真机返回时的寄存器状态

单独编译计数版，在重设前读取 FPCR 和 FPSR。下面的总数只覆盖交互窗口。所有返回均为 NativeSafe，NativeBorrowed 的实际计数为 0。

| 真机操作，两轮 | 普通原生返回次数 | FPCR 非零次数 | FPSR 非零次数 | FPSR 非零占比 |
| --- | ---: | ---: | ---: | ---: |
| 设置页进出 4 次，目录上下短滚 4 次 | 374,399 / 374,377 | 0 / 0 | 32,203 / 32,203 | 8.60% / 8.60% |
| 目录上拖、下拖 3 轮，120 个触点事件 | 1,082,892 / 1,093,090 | 0 / 0 | 211,298 / 213,958 | 19.51% / 19.57% |

在第一轮拖动里，210,674 次返回携带 inexact 标志。普通算术即可产生这类累积状态。通过单个 FPCR 比较只能判断控制字是否符合要求。原型的真机定向测试在每次重设前写入 14 组控制值和 9 组状态值的组合，再比对当前实现和候选实现读回的两个寄存器。126 个输入组合均一致，并验证了最近偶数的半 ULP 舍入、保留 subnormal、native 更改控制与状态后的正常返回，以及嵌套回调返回宿主时逐层恢复原值。

## 真机短往返和 Gallery 进程 CPU

Release Gallery 的 UIKit 主线程通过真实托管回调进入 Scoop，在 Scoop 中循环调用普通 C extern。每段 120,000 次，每个进程轮换 4 类输入各 6 轮，预热后读取线程 CPU。独立计数版验证计时窗口确有 2,880,000 次 NativeSafe 返回。每组依次新启原版、直接写、按需重设三个版本，6 组用遍三者的 6 种先后顺序。表中给出各进程中位数的中位数，单位为 ns/次，包含 C 端设置相应状态的工作。

| C 函数的行为 | 原版 | 直接写 FPSR、FPCR | 按需重设 |
| --- | ---: | ---: | ---: |
| 只做整数加一 | 27.20 | 22.65 | 22.28 |
| 置 inexact，FPCR 保持默认 | 40.38 | 37.10 | 44.83 |
| 改 FPCR 舍入方向 | 47.10 | 44.88 | 47.31 |
| 同时改控制字与状态字 | 58.88 | 56.57 | 58.50 |

直接写对只做整数加一的往返节省 4.52 ns（配对中位数，6 组均更快），C 端置 inexact 时节省 3.23 ns。按需重设在后一种输入下反而多花 4.45 ns，6 组均更慢。

Gallery 另起进程运行相同的固定交互。切页和短滚经 UIKit 无障碍接口驱动。连续拖动从 iOS 窗口触点队列回放，核对 6 次拖动各自将目录项沿预期方向移动约 213 pt。计时版本无逐调用计数，所有窗口都在前台、热状态正常、低电量模式关闭。整段取进程用户态加内核态 CPU 时间，每帧取整段 CPU 除以 Metal 实际呈现帧数。变化率先在每组内计算 `候选 / 原版 − 1`，再取中位数。

| 交互 | 原型 | 整段 CPU 配对变化 | 整段更快组数 | 每呈现帧 CPU 配对变化 |
| --- | --- | ---: | ---: | ---: |
| 4 次设置页往返和 4 次短滚往返 | 直接写 | −1.34% | 4 / 6 | +7.42% |
| 同上 | 按需重设 | +0.42% | 2 / 6 | −0.34% |
| 6 次连续拖动 | 直接写 | +0.65% | 3 / 6 | +4.34% |
| 同上 | 按需重设 | +3.64% | 2 / 6 | +1.70% |

连续拖动中，直接写的整段 CPU 配对变化范围是 −7.75% 至 +10.19%。若把每次返回粗分为状态全零和带 inexact 两类，用对应短往返的节省量乘以实测次数，直接写一轮拖动约省 4.6 ms，相对于约 936 ms 的整段进程 CPU 约为 0.5%。这是对成本量级的估算，实际 UI 数据见上表。

## 保留系统 `fesetenv` 的最小改动

在同一部 iPhone 上另外做 6 对独立启动，每对重新测原版，两个版本先运行的次数各占一半。两版都保留系统 `fesetenv(FE_DFL_ENV)` 与错误处理，原型在普通返回处直接调用它。这个对照同时省去一层 Scoop 包装调用和额外的 FPCR 写，数值体现两项合计的成本。

| C 函数的行为 | 同组原版 ns/次 | 只用系统库 ns/次 | 配对耗时变化 |
| --- | ---: | ---: | ---: |
| 只做整数加一 | 27.03 | 22.92 | −15.09% |
| 置 inexact | 40.39 | 36.75 | −9.19% |
| 改舍入方向 | 47.55 | 45.82 | −3.38% |
| 同时改控制字与状态字 | 58.52 | 57.17 | −2.30% |

四种输入各有 6/6 对更快。连续拖动的整段进程 CPU 有 4/6 对更低，配对中位数 −1.88%，范围 −12.19% 至 +1.18%。每个实际呈现帧的 CPU 配对中位数为 +0.07%，3/6 对更低。这批数据支持缩短 Darwin arm64 的普通返回路径，尚未测到稳定的 Gallery 每帧 CPU 收益。

为拆出边界切换以外的开销，还在同机的 5 个独立进程中只调用 C 重设函数。下表为线程 CPU 的 ns/次，每段 400,000 次，各输入和实现轮换 6 轮。每次迭代包含准备该输入的成本，空函数列保留这部分成本。

| 调用前输入 | 空函数 | 原版完整重设 | 只用系统库 | 直接写 | 按需重设 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 默认环境 | 1.36 | 8.52 | 4.76 | 4.42 | 5.79 |
| 置 inexact | 4.13 | 21.12 | 18.78 | 17.72 | 22.84 |
| 改舍入方向 | 3.75 | 31.33 | 28.62 | 24.86 | 31.71 |

另一个对照仅检查 FPCR，在默认环境中为 1.70 ns。预置 inexact 后真机读回 FPSR 仍为 `0x10`，而现有实现读回 0。

## M4 Pro 的独立对照

iOS 27.2 模拟器中用 Release Scoop 循环调用普通 C extern，每段 120,000 次。每组新启进程，三种实现的 6 种先后顺序各用一遍。每次运行按 6 轮轮换输入状态，先取该进程每次往返的线程 CPU 中位数，再跨进程取中位数。计时覆盖整个 Scoop → C → Scoop 往返，含 C 端写入指定状态的开销。

| C 函数的行为 | 原版 ns/次 | 直接写 ns/次 | 按需重设 ns/次 |
| --- | ---: | ---: | ---: |
| 只做整数加一 | 18.39 | 14.84 | 14.48 |
| 置 FPSR 的 inexact 标志 | 29.90 | 30.87 | 36.21 |
| 改 FPCR 舍入方向 | 37.99 | 37.73 | 41.33 |
| 同时改控制字与状态字 | 49.12 | 48.08 | 50.85 |

同一台 M4 Pro 的 macOS 原生 C 进程还单独测了重设函数，5 个进程，轮换顺序，按线程 CPU 计时。输入寄存器均为零时，空函数 0.75 ns、仅系统 `fesetenv(FE_DFL_ENV)` 3.53 ns、现有 Scoop 完整重设 6.34 ns、直接写 3.28 ns、按需重设 4.04 ns。刻意只检查 FPCR 的对照为 1.00 ns，先置 inexact 时会留存 FPSR，不能作为现有行为的等价替换。M4 Pro 的结果用于解释分支和寄存器访问成本。[先前 macOS Gallery 整体对照](GALLERY-CPU-2026-12-01.md#macos-arm64-返回路径对照)

## 平台边界

Darwin arm64 的直接双写必须按目标平台选择。glibc 的 AArch64 `fesetenv(FE_DFL_ENV)` 会把原 FPSR 与保留位掩码 `0x0fffffe0` 相与再写回。由源码可推得，若原 FPSR 同时有 QC（bit 27）和 inexact（bit 4），glibc 的默认路径会保留 QC。Scoop 随后的附加写入只修改 FPCR。把 iPhone 的两次写零直接用在 glibc 上会额外清掉 QC。x86-64 的 Scoop 实现则同时依赖 CRT 浮点环境和完整的 MXCSR。这里的跨平台判断来自实现对照，耗时数据来自 Apple 硬件。[glibc 的 AArch64 重设](https://raw.githubusercontent.com/bminor/glibc/master/sysdeps/aarch64/fpu/fesetenv.c) · [glibc 保留位掩码](https://raw.githubusercontent.com/bminor/glibc/master/sysdeps/aarch64/fpu/fpu_control.h) · [Scoop x86-64 实现](https://github.com/scoop-lang/scoop/blob/main/runtime/src/platform/arch/x86_64_float_environment.c#L8)
