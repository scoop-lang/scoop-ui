# 原生往返与线程注册（2026-12-01）

Scoop 的普通原生往返复用线程已有的 attachment。在 `ForeignCallback` 入口，runtime 查询当前 OS 线程的 TLS。已有 attachment 时只返回 `false`。首次注册才取得栈范围、分配线程与 GC mutator 状态、加入线程目录并绑定 TLS。回调入口以返回值记录所有权，完成回调和 token 收尾后，仅释放本次创建的 attachment。编译器生成的静态 NoGC 回调使用独立的浮点保护，也不创建 attachment。[注册与注销](https://github.com/scoop-lang/scoop/blob/main/runtime/src/thread.c#L220) · [普通原生调用](https://github.com/scoop-lang/scoop/blob/main/runtime/src/thread/transitions.c#L119) · [托管回调入口](https://github.com/scoop-lang/scoop/blob/main/runtime/src/callback.c#L339) · [静态回调约定](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-RUNTIME-SPEC.md#L992)

## macOS 桌面 Gallery

在 Apple M4 Pro 上用 release 版本实际运行九段桌面交互，在 registry 插入和移除处计数。全程有 **58,648,121 次 NativeSafe 往返、57,199 次托管回调和 5 对实际 attach/detach**。主线程在程序启动和退出时各操作一次，另四条 OS 线程各一对。57,195 次回调复用了主线程，另外四次各自拥有一条外部线程的 attachment。九段交互的计时窗口内均为零次注册和注销。

| 操作 | NativeSafe 往返 | 主线程回调 | 实际 attach / detach |
| --- | ---: | ---: | ---: |
| 悬停 9 秒 | 13,868,314 | 15,119 | 0 / 0 |
| 滚动 9 秒 | 13,385,823 | 14,561 | 0 / 0 |
| 拖动滑块 9 秒 | 8,832,878 | 9,455 | 0 / 0 |

`scoop.platform.Thread.start` 的线程正文通过单个 OneShot 回调进入 Scoop。正文里的循环及间接发起的普通 FFI 可以复用这次 attachment。[Thread.start](https://github.com/scoop-lang/scoop-base-cones/blob/main/src/scoop.platform/src/concurrent/thread.scoop#L76) · [原生线程入口](https://github.com/scoop-lang/scoop-base-cones/blob/main/src/scoop.platform/native/threads.c#L38)

## iOS 模拟器的 UIKit 主线程

在同一台 M4 Pro 上运行 iOS 27.2 的 iPhone 17 模拟器。用 XCUITest 驱动 release Gallery，在切页和手势前后取计数。用 `pthread_main_np()` 识别 UIKit 主线程。对 `native-app` 的 Scoop registry 来说，这条线程属于 foreign thread。原版在 bootstrap 返回宿主前释放临时注册，UIKit 此后通过应用函数表回调。[native-app 生命周期](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-RUNTIME-SPEC.md#L374) · [UIKit 启动](../../src/scoop.ui.component/examples/shadcn/ios/Host/AppDelegate.swift#L14) · [场景回调](../../src/scoop.ui.component/examples/shadcn/ios/Host/SceneDelegate.swift#L17)

| 同一组操作 | 原版主线程回调 | 原版 attach / detach | 宿主持有时的主线程回调 | 持有期间 attach / detach |
| --- | ---: | ---: | ---: | ---: |
| 进入设置页再返回，3 次 | 203 | 203 / 203 | 213 | 0 / 0 |
| 目录上滑再下滑，3 次 | 722 | 722 / 722 | 724 | 0 / 0 |

原型在 `scoop_app_init` 成功后，由 AppDelegate 通过 Gallery 自己函数表中的原生 C 函数注册主线程一次。两个 UI 测试都通过了相同的手势和界面断言。首次显示目录时，原型主线程累计有 2 次注册和 1 次注销，分别对应 bootstrap 的临时注册和宿主新持有的注册。手势结束后，通过主队列投递测试收尾事件，实测只注销一次。原型的 Scoop framework 仍只有 `scoop_app_init` 一个公开符号。模拟器数据只用来核对手势和注册次数。

## iPhone 13 Pro Max 真机

iOS 27.2.1，Release Gallery，arm64。真机使用已安装的开发工具链 `8189a1c2f`，工作区为 `f8848e2ae`，两者的 runtime、Gallery 共享源码和 iOS 窗口后端相同。两种模式共用同一个程序，通过启动参数选择默认行为或在 bootstrap 返回后由 UIKit 宿主持有主线程注册。计数版在 registry 插入和移除处计数，并在托管回调处识别 UIKit 主线程。计时版只在操作边界读取 `getrusage(RUSAGE_SELF)` 的用户态加内核态 CPU 时间，Metal 每个 drawable 回报后对 `presentedTime > 0` 计一帧。两种模式使用相同的帧观察器。下文的 CPU/帧是整个窗口内的进程 CPU 除以呈现帧数。所有计时窗口均在前台，热状态正常，低电量模式关闭。[Metal 呈现时间](https://developer.apple.com/documentation/metal/mtldrawable/presentedtime?language=objc)

| 同一组 UIKit 无障碍操作，分别运行两遍 | 默认主线程回调 | 默认 attach / detach | 持有时的主线程回调 | 持有期间 attach / detach |
| --- | ---: | ---: | ---: | ---: |
| 进入 Settings 再返回目录，4 次 | 178、184 | 178 / 178、184 / 184 | 176、184 | 每遍 0 / 0 |
| 目录向下、向上各一步，4 次 | 40、40 | 每遍 40 / 40 | 40、40 | 每遍 0 / 0 |

每次导航都走 Gallery 按钮的 `accessibilityActivate`。目录滚动走 `accessibilityScroll`，每步都核对 Settings 项的纵坐标在 175 pt 和 135 pt 之间往返。两次持有注册的运行都在最后一层回调退出后只注销一次。[UIKit 无障碍入口](../../src/scoop.window/native/ios/accessibility_view.m#L21)

关闭逐调用计数后，以上 16 次操作在 6 对独立启动中按两种先后顺序各运行 3 对。每轮约 7.2 秒。默认和持有模式的进程 CPU 中位数分别为 **878.29 ms 和 893.90 ms**，每呈现帧 CPU 中位数分别为 **26.59 ms 和 26.91 ms**。在每对内计算持有相对默认的变化，整段 CPU 中位数为 **+0.08%**，范围 −3.29% 至 +8.64%，每帧 CPU 为 **+0.72%**，范围 −6.19% 至 +21.17%。两项都是 3 对升、3 对降。切页和短距离滚动的整段 CPU 没有显示出可重复的下降。

另在 iOS 窗口后端的 `SWIView.enqueueContact:` 入口回放 3 轮上拖、下拖，每次含 1 个按下、18 个移动和 1 个抬起，共 120 个触点事件。事件经过正常窗口队列、手势识别和渲染，每次都核对可见目录项沿预期方向移动约 213 pt。输入从 UIKit 已转换好的触点开始，未覆盖触摸屏采集和 `UITouch` 转换。默认两遍分别有 **492 和 530 次主线程回调，同数的 attach/detach 对**。持有的两遍分别有 **500 和 504 次回调，均为 0 对**。[iOS 触点入队](../../src/scoop.window/native/ios/view.m#L75)

连续拖动的无逐调用计数版本也交替测了 6 对。默认和持有的整段进程 CPU 中位数分别为 **955.10 ms 和 954.44 ms**，每呈现帧 CPU 中位数分别为 **9.79 ms 和 9.38 ms**。逐对计算后，整段 CPU 变化中位数为 **+0.33%**（−2.67% 至 +4.39%，3 对更快），每帧 CPU 为 **−0.82%**（−12.67% 至 +4.72%，4 对更快）。启动计时前已进入目录，一轮拖动约 6.1 秒。每轮实际呈现 87 至 104 帧。

在默认模式另录一份真机 Instruments Time Profiler，使用保留符号的 Release，并核对 trace 和 framework 的 UUID。按设备时钟截取 6 次拖动，排除启动和结束后的空闲时间。得到 **901 个 Gallery 进程的 1 ms Running 样本**，其中 809 个来自主线程。实际样本栈中，75 个经过 NativeSafe 进出（8.32%），包括 60 个经过 `scoop_rt_leave_native_safe`、15 个经过进入函数。60 个返回样本中有 34 个叶帧在 `fesetenv`，占全部样本的 3.77%。attach/detach 函数及 `detach_current` 的栈命中为 0。注册次数由独立计数版测得。这份拖动采样中，GC 的 `scoop_gc_mark_range` 有 40 个叶样本，Skia 的 `SkPathPriv::Contains` 有 30 个。就原生往返而言，优先评估返回 Scoop 时重设浮点环境的成本，并保留外部代码改变浮点状态时的语义。[NativeSafe 返回](https://github.com/scoop-lang/scoop/blob/main/runtime/src/thread/transitions.c#L199) · [AArch64 浮点环境](https://github.com/scoop-lang/scoop/blob/main/runtime/src/platform/arch/aarch64_float_environment.c#L8)

在同一台手机和同一条 UIKit 主线程上，另给 Gallery 的真实 `ForeignCallback` 场景函数表添加一个直接返回 1 的操作，在无逐调用计数的 Release 中预热再计时。5 个进程各测 10 对，每种模式每段 100,000 次，交替先后顺序，使用线程 CPU 时间。默认 **672.80 ns/次**，持有 **588.16 ns/次**，配对节省中位数为 **85.06 ns/次（12.65%）**，50 对中 47 对更快。按这一短回调差值粗估，两轮切页和短滚动各自的 218 至 224 次回调约省 0.019 ms。这是对注册成本量级的估算，整段 CPU 以上面的直接测量为准。

## 持有 attachment 的成本和生命周期

外部 pthread 在同一条线程上反复执行返回“输入加一”的真实 Scoop 回调，交替比较默认临时注册和整个循环只注册一次。未插桩 release 可执行文件，5 个独立进程，每进程 10 对，每段 100,000 次回调，预热后计时，包含每段的注册和收尾。工作线程 CPU 中位数从 **271.46 ns/次**降至 **222.22 ns/次**，下降 **18.1%**。50 对都更快，配对差值中位数为 50.58 ns。这一比例描述短回调本身，整帧 CPU 另行测量。

在真正的 Darwin `native-app` 动态库中，bootstrap 临时注册并在返回前注销。同一宿主线程串行执行 10,000 次顶层回调，默认得到 10,000 对注册和注销。通过应用函数表里的两个原生 C 入口包围整个循环后，得到 **1 对注册和注销，10,000 次回调全部复用**。实验同时核对了动态库对外只导出 `scoop_app_init`。另用可执行程序验证持有 attachment 的线程可以在两次回调之间停留在 NativeSafe，由主线程触发 GC，也验证了嵌套回调的 Context、宿主浮点状态、异常返回、同线程注销和正常 shutdown。[启动和退出](https://github.com/scoop-lang/scoop/blob/main/runtime/src/startup.c#L172) · [native-app 导出合同](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-IMPL-SPEC.md#L1534) · [回调状态切换](https://github.com/scoop-lang/scoop/blob/main/runtime/src/thread/transitions.c#L51)

适合提前注册的入口是宿主管理的长寿命 OS 线程或一段确定在同一线程执行的回调循环。拥有者记录 `scoop_rt_attach_foreign_thread()` 返回的布尔值，在最后一层回调退出后，由同一线程对成功创建的 attachment 调用 `scoop_rt_detach_foreign_thread()`。中间每次回调仍建立自己的 GC 栈边界、TaskContext，保存并恢复宿主浮点环境。独立的窗口或可在线程池中迁移的回调 token 不适合作为线程 attachment 的拥有者。对于没有线程结束通知、且可能活过 Scoop main 的宿主线程池，保留现有临时注册，避免正常 shutdown 遇到残留非主线程。JNI 的宿主接口也将显式注册绑定到当前 native 线程，直至它自行解除。[已有 C API](https://github.com/scoop-lang/scoop/blob/main/runtime/include/scoop_rt.h#L133) · [回调契约](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-RUNTIME-SPEC.md#L834) · [shutdown 契约](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-RUNTIME-SPEC.md#L1022) · [JNI Invocation API](https://docs.oracle.com/en/java/javase/17/docs/specs/jni/invocation.html#attaching-to-the-vm)

UIKit 可由持有主线程生命周期的宿主在 bootstrap 成功后注册一次，并在终止该宿主的正常路径上同线程配对注销。多个 scene 共用这条线程。Gallery 的鸿蒙桥接也从宿主事件入口调用应用函数表，仍需在该宿主上确认回调的 OS 线程归属。[鸿蒙桥接入口](../../src/scoop.ui.component/examples/shadcn/hmos/hmos/entry/src/main/cpp/bridge.cpp#L40)

原始数据均在仓库外。桌面和模拟器的计数、宿主示例与 XCUITest 结果位于 `scoop-work/ui-thread-attach-20261201/`。真机逐轮 JSON 位于 `scoop-work/ui-thread-attach-iphone-20261201/raw/`，同级的 `helper/` 保存构建、驱动和分析脚本，`touch-profile/gallery.trace` 保存真机调用栈。测试结束后已原位装回从这台手机备份的 Gallery，并核对宿主和 framework 的 Mach-O UUID。正式 runtime 和 Gallery 源码沿用 `f8848e2ae`。
