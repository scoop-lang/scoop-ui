# 鸿蒙 UI 线程持久登记原型验证

日期：2026-12-01。分支：`codex/hmos-ui-thread-attachment`。线程生命周期、GC、模拟器 UI 集成与真机交互复采已完成。真机采样中，原先占约三分之一 CPU 周期的重复栈查询热点未再出现；绝对性能收益仍需固定操作序列对照。

原型针对[真机性能调研清单](UI-GPU-PERFORMANCE-INVESTIGATION.md)第 1 项：同一宿主线程在顶层回调之间反复 attach / detach，使线程状态创建反复调用 `pthread_getattr_np`。改由鸿蒙 UI 后端在线程外层持有 attachment，让后续回调借用同一登记。

## 实现与生命周期

以下记录描述原型时的行为。现行 iOS 与鸿蒙后端直接使用 [runtime 宿主线程登记](https://github.com/scoop-lang/scoop/blob/main/runtime/src/thread/foreign.c)，TLAB 的当前寿命见[运行时规范 3.1、3.5](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-RUNTIME-SPEC.md)。

原型中的线程登记辅助函数使用进程寿命的 `pthread_key` 保存当前线程是否拥有后端创建的 attachment。首次 attach 成功后设置线程值，OS 线程正常返回或调用 `pthread_exit` 时，由 key 析构函数 detach。`pthread_once` 只初始化这一枚 key。

已经由 bootstrap、其他 managed gateway 或 executable main 登记的线程只被借用，后端不保存它们的所有权。创建 key 或保存线程值失败时报告原生错误并终止；保存失败会先解除本次新建的 attachment。

实际接入两个 owner 回调入口：

- [Window 事件派发](../../src/scoop.window/native/hmos/application.cpp)的 `deliver`，覆盖 owner mailbox 与窗口事件交付。
- [Surface 帧时钟](../../src/scoop.surface/native/hmos/clock.cpp)的 libuv `notify`，在释放帧时钟 mutex 后、进入 Scoop 回调前取得或借用登记。

后端拥有的顶层线程按以下生命周期执行：

| 时点 | 执行状态 | attachment 与回调资源 |
| --- | --- | --- |
| 首次原生回调进入前 | NativeSafe | 创建一次 attachment 并保存线程所有权 |
| Scoop 回调执行期间 | Managed | 使用原有握手、精确根和 TaskContext |
| 回调返回宿主 | NativeSafe | 清理本次根与 Context、退役本次分配区，保留 attachment |
| OS 线程正常退出 | 解除登记 | TLS 析构调用 detach，移除 registry 项并释放线程状态 |

嵌套回调仍恢复之前的 mode。空闲的 NativeSafe 线程可以被 collector 直接视为停稳；登记持续存在不意味着线程持续处于 Managed。实际栈范围刷新继续由现有 `scoop_thread_ensure_stack_range` 处理。

关闭 Window、Surface 或 HarmonyApplication 退休对应 UI 资源，仍存活的宿主 OS 线程保留登记。native-app 使用现有进程寿命合同；普通 executable 退出前仍须完成其外部线程的退出与登记清理。合同已记入[运行时规范 3.5](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-RUNTIME-SPEC.md)及[Window 规范的 HMOS 章节](../specs/SCOOP-WINDOW-SPEC.md)。

## 验证环境与结果

宿主为 macOS ARM64，使用仓库 LLVM 22.1.8 和已准备的 OHOS Native SDK 26.0.1.120。模拟器为 `Desktop_2in1`，HarmonyOS 7.0.0 / API 26、ARM64、4 核、4 GiB，HDC 目标为 `127.0.0.1:10551`；内核为 Linux 5.10.210。普通 HAP 均使用 release，生命周期 C 测试启用 heap verification，并显式执行 minor / full GC。

| 验证项 | 覆盖范围 | 结果 |
| --- | --- | --- |
| 格式与静态检查 | Cargo fmt、workspace Clippy、鸿蒙目标 C/C++ 严格编译 | 通过；Clippy 输出包含已有告警 |
| [线程生命周期 C 测试](https://github.com/scoop-lang/scoop/blob/main/runtime/tests/foreign_attachment_lifetime_test.c) | 重复回调复用同一状态、移动 GC 后根更新、空闲线程期间 full GC、借用外层登记、普通返回及 `pthread_exit` 析构、main shutdown | 交叉编译后在模拟器通过；工作线程退出后 registry 数量由 2 恢复为 1 |
| [宿主线程握手回归](https://github.com/scoop-lang/scoop/blob/main/compiler/codegen/src/runtime_collector_tests/thread_handshake.rs) | full 请求协调、parked epoch、NativeSafe 返回与根移动；共 3 项、8 组配置 | 通过 |
| [Window / Surface HAP](https://github.com/scoop-lang/scoop/blob/main/tests/hmos-native-app/window/verify.py) | deadline、空闲 VSync、动画、尺寸及零尺寸恢复、丢帧、Surface 重建、触摸、前后台与 pending close | 通过 |
| [Asyncio HAP](https://github.com/scoop-lang/scoop/blob/main/tests/hmos-native-app/asyncio/verify.py) | watch 退休、TCP / timer、Context、worker 唤醒、显式关闭、取消与回调失败清理 | 通过 |
| [UI HAP](https://github.com/scoop-lang/scoop/blob/main/tests/hmos-native-app/ui/verify.py) | 真实控件、系统语义查询、外部线程辅助动作、TCP / timer 更新、resize 命中、Surface 重绑、前后台、空闲与关闭 | 通过 |
| [Gallery 桌面验证序列](https://github.com/scoop-lang/scoop/blob/main/tests/hmos-native-app/gallery/verify.py) | 相同序列验证基线与原型：12 次按钮点击、Input 页面、Material 明暗、RTL、Glass 背景重绘、前后台恢复与模型保持 | 两个 HAP 均通过 |

Window 像素检查在二合一兼容窗口中需要使用实际显示缩放：原生 buffer 的 density 与合成到桌面的缩放不同。仓库外的验证调用按可见宽度与报告的逻辑宽度换算检查坐标，保留原有红、蓝、绿像素断言。首次安装的桌面图标询问也已处理，后续启动正常。

Gallery 使用仓库外的桌面验证调用复用现有脚本的方法，安装已经构建的基线 / 原型 HAP。手机脚本中的固定键盘候选坐标不适用于该模拟器；基线上的一次 `uitest uiInput text` 注入没有更新输入模型，因此本轮 Gallery 结果覆盖 Input 页面及模型保持，中文候选输入留待手机环境验证。

## 真机线程与 GC 验证

2026-12-01，在 HDC 目标 `192.168.2.151:42047`、HongMeng Kernel 1.13.0 / ARM64 真机上完成同一套生命周期验证。直接执行 shell 临时目录中的测试 ELF 返回 `Permission denied`（退出码 126），改由正常开发签名 HAP 的 NAPI 入口执行 C 测试；使用已有签名材料，测试源码及 runtime 不变，C 测试的 main 仅重命名为库入口。

签名 HAP 显示 `PASS: TLS=42; callbacks, minor/full GC, NativeSafe, return and pthread_exit`。它确认 pthread key 析构期间 C TLS 值仍为 42，重复回调与移动 GC、NativeSafe 空闲状态、借用登记、普通线程返回和 `pthread_exit` 清理均通过。HAP 包装也先在模拟器验证。

随后已安装正式 release Gallery 原型并确认目录页实际出图。真机签名包、未剥离库与调试文件的 GNU Build ID 仍为 `a377738645077aebb2ae749ed11ac8e0f51a91a2`，与模拟器原型一致。真机记录保存在 `scoop-validation/hmos-persistent-attach-device-20261201/`；`prototype-gallery-signed.hap` 为本次真机包。

## 真机交互复采

操作方明确开始后，在 PID 52472 的 Gallery 上记录 60 秒，包含请求的 45 秒连续操作与 15 秒提示缓冲。CPU 使用 `hw-cpu-cycles`、99 Hz、DWARF 16384 字节栈、延后展开与禁止调用栈扩展，取得 7,924 个样本，主线程 2,634 个；HiPerf 报告零丢样。前面的启动确认超时、等待应用重新启动及短记录不用于比较，结果只使用这份完整记录。

| 指标 | 原真机记录 | 持久登记原型 | 解读 |
| --- | --- | --- | --- |
| CPU 记录时长 | 45 秒 | 60 秒 | 原型包含操作提示缓冲，两轮手动场景及空闲比例不同 |
| `pthread_getattr_np` inclusive CPU 周期 | 32.74% | 样本中未出现 | 重复栈查询热点已消除；采样不能证明调用次数为零 |
| `mremap` self CPU 周期 | 32.59% | 样本中未出现 | 与栈查询热点一致 |
| 应用 `top` CPU 峰值 | 124% | 95% | 100% 为一个 CPU 核；该对比描述各自窗口，不是固定场景的加速率 |
| 主线程占应用 CPU 周期 | 88.37% | 87.20% | 剩余工作仍集中在主线程 |
| 主线程 `libscoop_app.so` self CPU 周期 | 约 28.8% | 55.53% | 分母与热点分布已变化，库内占比升高不表示库内绝对成本翻倍 |
| `eglMakeCurrent` inclusive CPU 周期 | 约 3.49% | 约 2.09% | 使用调用链外层；wrapper 与 vendor 层不相加 |

本轮可确认原型消除了已观察到的高成本重复登记路径。CPU 峰值下降提供了进一步验证收益的线索；不同手动操作、记录时长和空闲比例限制了绝对性能比较。

用完整的未剥离共享库重新符号化后，可读的主线程 self 热点包括 `scoop_thread_require_managed` 约 1.49%、`leave_native` 约 0.99%、`sktext::gpu::TextBlob::Key::operator==` 约 0.77%，以及无障碍快照 `swhax::Host::publish` 约 0.68%。Scoop callable 仍显示为 persistent-v1 的实体 ID，后续应映射到声明和源码，再归因组件更新、布局与绘制。此次 HiPerf 使用 debug-only ELF 时仍出现库偏移；以完整未剥离 ELF 重新生成的 `cpu-full-report.json` 为最终符号化记录。

帧追踪启用 graphic / ace / window / app，缓冲为 32768 KiB，最后保留约 29.019746 秒。该时段有 729 次 `scoop.surface` VSync 通知和 729 次 `NativeWindowFlushBuffer` 提交，约 25.12 次/秒；完整提交调用的中位数 0.459 ms、P95 0.792 ms、最大 1.405 ms。原记录最后 6.456 秒内为 130 次提交、约 20.14 次/秒，提交中位数 0.373 ms、P95 0.531 ms。两段保留范围与操作不同，提交速率不等同于屏幕 FPS，提交 API 耗时也不等同于完整绘制或 GPU 执行时间。

真机仍使用 HUAWEI / Maleoon 910、GLES 3.2 B312，采样包含 vendor EGL 调用；操作后应用 GL 统计为 154,284 KiB，约 150.7 MiB。GPU 资源与窗口提交持续存在。本轮 shell 对 devfreq 等计数器目录读取被拒绝，尚未取得硬件 GPU busy 百分比；用户观察到的接近零读数仍需结合其监控工具口径验证。

## TLS 析构的平台边界

独立探针在 worker 中写入 C TLS 值 42，再由 pthread key 析构读取。鸿蒙模拟器读到 42；macOS 读到 0。macOS 的 C TLS 在该 pthread key 析构前已被退休，不能直接使用同样的清理方法。

当时原型只登记在 HMOS 的 native sources 中。原型验收由 Linux 宿主调用 C 测试，macOS 宿主将同一测试交叉编译到鸿蒙模拟器。后续 runtime 将实际 attachment 存入 key，Darwin 与 Linux 均直接运行该回归测试。

## 产物与真机复采

原始日志、截图、验证调用和产物保存在仓库相邻的 `scoop-validation/hmos-persistent-attach-20261201/`，不随源码提交。主要产物：

- `baseline-gallery.hap`：重建前保存的 Gallery 包。
- `prototype-gallery.hap`：release 原型，使用 `--no-sign` 生成并已安装到模拟器；真机部署时消费现有开发签名配置。
- `libscoop_app.so`、`libscoop_app.so.debug`：保留符号的共享库与分离调试文件；构建使用 `--keep-symbols --emit-debug-file`。
- `hmos-attachment-test`、`hmos-tls-order`：可在鸿蒙设备上直接运行的生命周期 / GC 测试与 TLS 顺序探针。
- `gallery-build-ids.txt`、`gallery-thread-symbols.txt`：包内共享库、保留库与调试文件的 GNU Build ID 均为 `a377738645077aebb2ae749ed11ac8e0f51a91a2`；可解析 attach、回调退出和线程析构函数。
- `simulator-attachment-test.log`、`host-thread-handshake.log`、`window-desktop.log`、`asyncio-validation.log`、`ui-validation.log`、`gallery-baseline-desktop.log`、`gallery-prototype.log`：对应验证结果。

本次验证确认线程生命周期、GC 和 UI 路径可行。模拟器的图形实现经宿主 Metal 执行，CPU / GPU 性能结果不能代替 Maleoon 真机数据。

真机复采的代表性记录为 `interaction.perf.data`、`cpu-full-report.json`、`cpu-full-report-summary.json`、`interaction.trace`、`frame-summary.json`、`top-interaction.txt`、`application-memory-after.txt` 与 `findings.json`。后续优先映射剩余 Scoop callable，拆分 UI / Skia / 无障碍快照成本；用固定操作序列对照基线与原型，并取得同一时段的 GPU 利用率统计。原调研清单继续记录这些未闭合项。
