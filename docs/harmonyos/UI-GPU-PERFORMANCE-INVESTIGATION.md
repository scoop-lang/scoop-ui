# 鸿蒙 UI Gallery 真机性能调研清单

调研日期：2026-12-01。对象：真机上已安装的 `org.scoop.uigallery`。状态：已完成初步采样，以下调研与优化项尚未闭合。

2026-12-01 更新：线程外层持有 attachment、pthread TLS 在线程退出时 detach 的原型已完成模拟器、真机生命周期与交互复采，详见[原型实现与验证记录](UI-THREAD-ATTACH-PROTOTYPE.md)。原先 `pthread_getattr_np → mremap` 的约 32.74% CPU 周期热点在新样本中未再出现；应用 CPU 峰值记录为 95%，原轮为 124%。两轮手动场景与记录时长不同，绝对收益仍需固定序列对照，硬件 GPU busy 统计仍未取得。

Gallery 的硬件 GPU 路径已经在运行，交互期间的 CPU 占用升高也已复现。当前最大的明确热点是外部回调进入 runtime 时的线程栈范围查询：`pthread_getattr_np` 调用链占约三分之一的采样 CPU 周期。优先研究这项重复成本，同时准备匹配的调试符号，再细分库内 CPU 开销、EGL 切换和帧调度。

现有的 Skia 鸿蒙构建配置启用了 Ganesh 所需的 EGL / GLES；本地图形产物也包含 GPU 后端。真机采样出现了 Gallery 自己的 GL 上下文和 Maleoon 驱动调用。当前证据支持继续排查 runtime 与 UI 的执行成本，没有发现构建过程遗漏 GPU 后端的问题。

## 采样范围与观察结果

CPU 记录来自一个包含用户手动交互的 45 秒采样窗口，使用 HiPerf 的 `hw-cpu-cycles` 事件、99 Hz 采样和 DWARF 调用栈。共记录 5,256 个样本，其中主线程 1,796 个。不同样本的周期权重不同，下面的周期占比不能按样本数量比例计算。

| 观察项 | 结果 | 统计含义 |
| --- | --- | --- |
| 系统 GPU 驱动 | HUAWEI / Maleoon 910，OpenGL ES 3.2 B312 | 来自 RenderService 的 GPU 信息 |
| Gallery GPU 资源 | 有独立 GL 上下文；交互后 GL 统计约 305 MiB | 应用级上下文、纹理和程序资源存在；不代表 GPU busy 百分比 |
| 应用 CPU 峰值 | `top` 为 124% | `top` 的 100% 表示一个 CPU 核，不是整机总算力 |
| 主线程 CPU 周期占比 | 88.37% | 占该应用整份 CPU 周期采样的比例 |
| 栈范围查询调用链 | `pthread_getattr_np` 为 32.74%，其中 `mremap` 自身为 32.59% | 两项是包含关系，不能相加 |
| 主线程库内 CPU 周期 | `libscoop_app.so` 约 28.8% | 包含 Scoop、runtime 和静态链接图形代码，尚未细分到方法 |
| EGL 上下文激活调用链 | `eglMakeCurrent` 约 3.5% | 已观察到成本，冗余切换次数尚未量化 |
| 窗口缓冲提交 | 保留追踪内 130 次，约 20.14 次/秒 | 追踪环形缓冲只保留最后约 6.456 秒，速率仅按该时段计算 |
| `NativeWindowFlushBuffer` 耗时 | 中位数 0.373 ms，P95 0.531 ms，最大 0.773 ms | 衡量缓冲提交步骤，不是完整绘制时间或 GPU 执行时间 |
| 硬件 GPU busy | 本次未取得 | 用户观察到的接近零读数仍需核对统计口径 |

窗口缓冲提交次数不等同于屏幕实际呈现帧数，也不能将最后 6.456 秒的速率外推为整个 45 秒的平均帧率。

## 调研清单

### 1 外部回调的重复栈范围查询

- [ ] 量化同一宿主线程反复查询栈范围的成本，确定可复用的结果与必要刷新条件。

**优先级：高。当前状态：采样热点已确认，持久登记原型通过模拟器与真机生命周期 / GC 验证；真机交互样本未再出现重复栈查询热点，精确调用次数与固定场景收益待量化。**

**观察到的现象。** 主线程的 `pthread_getattr_np → mremap` 调用链占整份采样 CPU 周期的 32.74%。当前 [外部回调入口](https://github.com/scoop-lang/scoop/blob/main/runtime/src/callback.c)在需要时 attach 宿主线程，并在回调返回后 detach 本次拥有的 attachment；[线程状态创建](https://github.com/scoop-lang/scoop/blob/main/runtime/src/thread.c)在 `new_thread_state` 中获取栈范围。鸿蒙复用的 [栈范围实现](https://github.com/scoop-lang/scoop/blob/main/runtime/src/platform/os/linux.c)调用 `pthread_getattr_np`。这套进入机制会让后续顶层宿主回调再次支付栈查询成本，符合采样中观察到的热点。

**建议调研方向。**

- 按 VSync 通知、输入派发、异步就绪、owner mailbox 唤醒等实际入口统计顶层回调次数、attach / detach 次数及栈查询次数，确认主要触发源。
- 单独测量该真机上 `pthread_getattr_np` 的调用次数和单次耗时，区分查询成本与回调中的业务执行成本。
- 评估同一 OS 线程跨回调复用栈范围查询结果。复用方案应保留 `scoop_thread_ensure_stack_range` 的实际范围刷新、外部回调重入和现有 GC 握手合同。

**预期结果。** 给出栈查询次数、单次耗时分布、各类回调贡献，以及复用方案的适用条件和预计可减少的成本。

### 2 主线程与共享库内部的 CPU 开销

- [ ] 将主线程的库内热点分解到组件更新、布局、文本、绘制和 runtime 方法。

**优先级：高。当前状态：CPU 集中现象已确认，具体方法归因未完成。**

**观察到的现象。** 应用 CPU 峰值为 124%，88.37% 的采样 CPU 周期落在主线程。主线程在 `libscoop_app.so` 内执行的代码还占整份采样约 28.8%；这些代码同时包含 Scoop 函数、runtime 和静态链接的图形实现，具体方法归因尚未完成。

**建议调研方向。**

- 使用第 6 项准备的对应调试符号，将热点归到组件状态更新、布局测量、文本整形、绘制记录生成、Skia 命令生成、分配和 GC 等阶段。
- 分别观察静止、连续滚动、页面切换及控件操作，明确每种操作实际触发的工作，避免用混合场景的结果判断单个 API。
- 检查状态未变化时是否仍重复测量、文本整形或重建绘制记录，并区分首次进入页面的准备成本与稳定交互成本。

**预期结果。** 得到带函数名和源码位置的阶段开销，明确重复工作发生在哪里，哪些结果可以按现有状态变化规则复用。

### 3 EGL 上下文与 Surface 切换

- [ ] 统计每帧 EGL 激活和目标切换，确认其中可减少的重复操作。

**优先级：中。当前状态：激活成本已观察到，冗余程度待验证。**

**观察到的现象。** `eglMakeCurrent` 调用链占约 3.5% 的采样 CPU 周期。[GraphicsResource.get](../../src/scoop.graphics/src/native/resource.scoop)会调用平台图形访问入口；[鸿蒙 GLES 激活实现](../../src/scoop.graphics/native/hmos/gles.cpp)依据资源的 Surface 激活上下文，未指定 Surface 时使用 pbuffer。实际窗口、离屏目标和图像等资源的访问可能带来不同的激活需求。

**建议调研方向。**

- 记录每帧 `eglMakeCurrent` 次数，以及 context、draw Surface、read Surface 的变化；区分真正的目标切换与已经处于正确状态的访问。
- 沿资源访问路径查明哪些对象会触发窗口与 pbuffer 之间的切换，检查绘制记录、图像和离屏缓存的访问是否需要改变当前 Surface。
- 评估复用已有正确绑定状态的空间，并保留宿主切换上下文、Surface 重建及资源关闭时所需的激活行为。

**预期结果。** 得到每帧切换次数、触发对象与实际耗时，判断减少切换能带来多少收益。

### 4 从 VSync 到窗口提交的帧链路

- [ ] 用持续需要出帧的场景定位通知排队、CPU 绘制和提交之前的耗时。

**优先级：中。当前状态：提交速率已观察到，完整帧耗时尚未拆分。**

**观察到的现象。** 最后保留的约 6.456 秒中有 131 次 Scoop Surface VSync 通知和 130 次窗口缓冲提交，提交速率约 20.14 次/秒。缓冲提交步骤中位数为 0.373 ms、P95 为 0.531 ms。该提交步骤的耗时较短，仍需定位帧机会到提交之间的时间。

**建议调研方向。**

- 在持续滚动或动画场景中，对齐 VSync 到达、`uv_async` 交付、owner mailbox、帧获取、UI 绘制、图形提交和窗口缓冲提交的时间点。
- 区分主线程排队、栈查询、绘制执行与等待真实帧机会的时间；核对通知合并、重绘需求及 `Deferred` 返回是否符合当时窗口状态。
- 精简追踪类别或调整追踪缓冲，确保完整保留所选操作窗口，按实际保留时段计算指标。

**预期结果。** 得到可复现的帧链路耗时分布，明确约 20 次/秒的提交速度由哪些阶段决定。

### 5 GPU 利用率读数与执行时间

- [ ] 核对接近零的 GPU 读数，并将 GPU 指标与 CPU 和提交记录对齐。

**优先级：中。当前状态：GPU 路径已确认，利用率统计尚未闭合。**

**观察到的现象。** 真机存在 Gallery 自己的硬件 GL 上下文、GPU 程序与纹理资源；CPU 采样进入了 Maleoon 的 `libhvgr_v200.so`，窗口也持续提交缓冲。用户同时观察到 GPU 占用接近零。本次取得的是上下文、内存和提交证据，没有取得硬件 GPU busy 或 GPU 执行时间。

**建议调研方向。**

- 明确监控工具名称及统计口径，包括整机或单进程、GLES 覆盖、采样间隔、平滑方式和归一化方式。
- 在同一操作窗口中获取系统或厂商支持的 GPU busy、频率和执行时间信息，并与窗口提交、CPU 热点及等待时间对齐。
- 判断低读数主要对应 CPU 供帧较慢、GPU 工作量较少，还是计数器未覆盖该渲染路径；取得 GPU 执行时间后再判断 GPU 是否也是瓶颈。

**预期结果。** 给出 GPU 利用率读数的准确含义，以及 CPU 供帧、GPU 执行与可见卡顿之间的对应关系。

### 6 调试符号与运行产物对应性

- [ ] 准备与运行版本对应的调试产物，重新符号化现有 CPU 样本。

**优先级：诊断前置，可与第 1 项同时推进。当前状态：符号限制已确认。**

**观察到的现象。** 共享库已剥离静态符号，许多热点只能显示为 `libscoop_app.so + offset`。系统库中的 `pthread_getattr_np`、`mremap` 和 EGL 函数可以识别，但共享库内部的具体 Scoop、runtime 与 Skia 方法尚未全部命名。

**建议调研方向。**

- 查找与运行版本对应的未剥离共享库或已有调试产物，按标准调试匹配信息确认对应关系后重新符号化。
- 同时保留 Scoop 根共享库、静态链接 native 代码与 runtime 的函数名和必要源码位置，使阶段归因覆盖完整调用链。
- 后续诊断构建保持 release 优化与相同目标、SDK 和应用配置，并分别记录其样本与对应产物。

**预期结果。** 得到准确的方法名、源码位置和调用链，为第 2、3 项的归因提供依据。

## 建议执行顺序

1. 优先量化第 1 项的重复栈查询，同时准备第 6 项的匹配调试符号。
2. 在同一批完整调用栈中推进第 2、3 项，先明确 CPU 主要成本与 EGL 切换次数。
3. 用持续出帧的操作窗口联合推进第 4、5 项，将 CPU、帧链路与 GPU 指标放在同一时间轴上比较。

## 原始记录与相关实现

代表性原始记录保存在仓库相邻的 `scoop-validation/hmos-ui-gpu-20261201/`，不随本仓库提交。记录内容如下：

| 文件 | 用途 |
| --- | --- |
| `findings.json` | 数值概要和统计口径 |
| `gallery-cpu.perf.data` | 45 秒 CPU 原始采样 |
| `cpu-report.txt`、`cpu-callstacks.txt`、`cpu-report.json` | CPU 热点、调用栈与结构化报告 |
| `process-cpu.txt` | 应用、RenderService 与 compositor 的 `top` 记录 |
| `frame.trace`、`frame-capture.log` | 系统帧追踪与捕获范围 |
| `cpu-capture.log` | CPU 采样参数与完成记录 |
| `gpu-driver.txt`、`gpu-memory.txt` | GPU 驱动与 Gallery GPU 资源信息 |

宿主帧与异步派发实现见 [Surface 帧时钟](../../src/scoop.surface/native/hmos/clock.cpp)、[窗口缓冲提交](../../src/scoop.surface/native/hmos/renderer.cpp)和 [Harmony 异步宿主](../../src/scoop.window.asyncio/native/hmos/host.cpp)。native-app 与外部线程接入合同见[运行时规范 2.8.1](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-RUNTIME-SPEC.md)。已有功能验证范围见 [UI 实施记录](UI-IMPLEMENTATION.md)。
