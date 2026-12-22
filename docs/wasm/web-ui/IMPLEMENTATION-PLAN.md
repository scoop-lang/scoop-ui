# Web UI W1～W4 分阶段实施计划

2026-12-20 · [实施与验收记录](VALIDATION.md) · [详细设计](DESIGN.md) · [B1～B6 验收基线](https://github.com/scoop-lang/scoop/blob/main/docs/wasm/web/VALIDATION.md)

本计划覆盖 `wasm32-unknown-wasmgc` 的浏览器图形、交互和完整 Gallery。保留原始分阶段计划与真机验收要求，便于复验。W1～W4 均已有实现，实际运行环境和覆盖范围见[验收记录](VALIDATION.md)。编号仅在 `docs/wasm/web-ui/` 内使用。每小节可独立提交或复验，先根据真实用例修订相关规范，再改实现与测试。

| 阶段 | 开始条件 | 可交付结果 | 后续依赖 |
| --- | --- | --- | --- |
| [W1](#w1) | 已有 B4～B6 的工具链、Skia 与浏览器套件 | 普通混合程序在 WebGL 2 上真实绘制，可独立重链，Node 离屏与 CPU 路径保持可用 | W2 必需 |
| [W2](#w2) | W1 能从普通 Cone 生成可绘制的目标 | 同一计数器、列表和编辑器可选两种后端，支持按需帧、丢失恢复和安全关闭 | W4 双后端验收必需 |
| [W3](#w3) | B6 的 Raster UI 可运行 | 桌面和触控交互、输入法、剪贴板、软键盘与可访问性得到验证 | 可与 W1、W2 并行，最终复验两种后端 |
| [W4](#w4) | 主题与共享示例可先基于 B6 开工 | 共享 Gallery 运行全部目录和五种风格，给出兼容性、性能、发布及默认后端建议 | 集成 W1～W3，独立于完整网络与异步库移植 |

主线先做 W1.1～W1.3，尽早发现 SDK、归档和 GL 上下文问题。随后 W2 先跑通计数器，再接编辑器及恢复。W3 可先修能在现有编辑器上复现的问题。W4.1、W4.2 的主题和任务适配可提前准备，W4.3 起用完整 Gallery 验证前面各阶段。

## 开工准备

1. 按[工具链与浏览器准备说明](https://github.com/scoop-lang/scoop/blob/main/scripts/README.md#浏览器集成测试)准备 release 命令、目标系统库、Emscripten、Skia 和浏览器。记录三个仓库的提交、实际检出的库版本、编译配置、SDK 与浏览器版本。先用当前[版本锁定](https://github.com/scoop-lang/scoop/blob/main/sysroot/libraries/versions.toml)复跑原有四个应用，保留失败基线。
2. 区分使用锁定版本和候选工作树的构建。优先在 [prepare.py](https://github.com/scoop-lang/scoop/blob/main/tests/web/prepare.py) 增加可选的候选库目录输入，贯穿源码、vendor、清单、打包选源、示例及字体。默认路径保持不变。对照候选 UI 与锁定 UI 的一个真实变更，确认使用的确是预期库。
3. 用现有工具测量编辑器的模块与资源体积、首个正确画面、CPU 提交次数和空闲帧。确定同一台用于前后对照的硬件、分辨率与输入脚本。软件渲染环境单独标记。
4. 普通库行为用所属 Cone 的 `scoop.test`。CLI 诊断、SLIB、重链、缓存和 ABI 使用现有正式 fixture。DOM、图像、焦点和关闭时序用浏览器套件。每批实现先格式化和 lint，再按受影响范围执行测试。原始日志、截图和性能轨迹放仓库外。

<a name="w1"></a>
## W1　让 Skia 在浏览器里画出第一帧

[设计 §2](DESIGN.md#graphics) · **主要涉及 scoop 和 scoop-ui 的 graphics**

### W1.1　打通 SDK 库声明与重链

- 先修订 [Package](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-PACKAGE-SPEC.md) 和 [实现规范](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-IMPL-SPEC.md)中 Wasm 目标库的规则，明确 SDK 默认库的通用名称传递、WebGL 版本、最终链接语义与诊断。用最小 C 调用构造消费测试，确认现有限制发生在何处。
- 检查 `compiler/toolchain/src/manifest.rs`、`compiler/linker/src/wasm.rs`、`compiler/linker/src/wasm/emscripten.rs`。让目标声明随原有 SLIB 需求传递，重复依赖合并。验证 emcc 和 em++ 选择，核对最终参数与可用 WebGL 版本。
- 使用同一组输入分别走 `scoop build`、`scoop link`、`scoop-link`。正例含跨库传递、已有 `m`、静态归档共存。负例含未知 SDK 库、非法种类与缺失目标归档。纯程序不拉入混合装载器。
- 观察实际工具调用，验证无变化时复用、切换 GL 需求或目标归档后重链、失败不发布、恢复后成功。保留全部工具和原输入，使用真实变更驱动更新。复验 `tests/wasm` 和既有 native implementation 用例。

### W1.2　最小 WebGL 图形路径

- 修订图形库和 Surface 的 Web 绘制基线与设备借用范围，明确 GPU 绘制、仅原生设备可用的接口和显式读回。核对 `scoop.graphics.text` 与 `scoop.graphics.svg` 的上下文要求。
- 在 `scoop.graphics` 添加 Web 选源、真实画布到 SDK 的桥、上下文类和目标对。先验证 SDK 内部入口在固定版本下可被链接并在优化后保留，随后接入 Ganesh。用真实目标归档排查未定义符号，避免提前重做 Skia 打包。
- 实现离屏绘制、最终设备内合成、异常清理、资源兼容检查及显式 close。验证 `isGpu` 为真时 Web 的 `gpuDevice()` 仍安全返回 None。检查未使用的原生设备实现能否排除。
- 在浏览器套件中新增最小 graphics 应用。通过 `run({canvas})` 提供真实元素，直接使用 graphics 接口，绕开当前 window 的 2D 预绑定。绘制上下不对称色块、透明叠加、文字、SVG、裁剪及离屏图像。用[既有 argv](https://github.com/scoop-lang/scoop/blob/main/runtime/wasm/host.mjs) 分别运行“提交 A”“提交 A 后绘制并放弃 B”“依次提交 A 和 B”三种场景，按场景在浏览器合成后截图，分别应看到 A、A、B。单次程序在 main 返回前完成绘制和清理，不在退出后回调。跨 RAF 的连续显示留到 W2。

### W1.3　决定能否接入窗口

| 验证 | 通过条件 |
| --- | --- |
| 确实出图 | 至少一条真实 WebGL 2 浏览器路径完成三种提交场景。检查方向、颜色、透明度和变化区域。文字与 SVG 有有效图形，截图允许抗锯齿差异 |
| 确实使用目标路径 | 同时确认 GL 版本、GPU 绘制目标和浏览器截图。正常帧没有全屏 readPixels 或 putImageData。仅显式导出测试允许回读 |
| 提交与生命周期 | 向离屏面绘制后故意放弃，不改变上一完整画面。两张画布的独立运行互不影响，正常关闭、初始化失败和丢失后释放均能清理 |
| 兼容消费 | 纯 Wasm、Node 无 DOM 的 graphics、文字、SVG、原 Raster 应用和独立重链通过。记录引入 SDK 声明的体积影响 |

**遇阻处理**　先区分目标归档、SDK 注册、Skia 接口、帧缓冲和合成阶段。如果 WebGL 不可用，仅把当前环境记录为兼容性结果，换用支持的浏览器或硬件完成 W1。W3 和 W4 的共享层可以继续推进。

<a name="w2"></a>
## W2　给现有 UI 接入双后端

[设计 §3](DESIGN.md#mount) · [设计 §4](DESIGN.md#frames) · **主要涉及装载器、window、surface、UI 缓存**

### W2.1　选择后端并保持原有行为

- 先修订[实现规范](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-IMPL-SPEC.md)、[Window](../../specs/SCOOP-WINDOW-SPEC.md)、Surface 和帧提交规则。复核[运行时](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-RUNTIME-SPEC.md)回调及退出边界，保留现有 ABI。
- `runtime/wasm/app.mjs` 增加实例选项、参数检查和实际后端读取。window 取消 2D 预绑定并保护画布占用。Surface 选择实现，保留默认 Raster。先让现有四个应用不传新参数全部通过。
- 以计数器验证完整[选择表](DESIGN.md#mount)，覆盖已获取 2D、禁止 WebGL、两者均失败、取得 GL 后创建 Ganesh 失败。分别断言 `run`、`done`、错误步骤、main 执行次数和已绑定画布不被替换。
- 将 [browser.mjs](https://github.com/scoop-lang/scoop/blob/main/tests/web/browser.mjs) 中的 2D 计数与取色限定到 Raster 场景。WebGL 用宿主截图和实际后端断言。双实例同时挂载不同画布，一个关闭后另一个继续输入与刷新。

### W2.2　帧、尺寸与调度

- 在 `scoop.surface/src/platform/wasm/renderer.scoop` 沿用现有帧接口接入 GPU 目标。对两种后端复用需求和 close 逻辑。按需申请 RAF，避免在 `Deferred` 或失效后持续重试。
- 用真实窗口和定向 Surface 测试覆盖绘制中改变配置、绘制后关闭、内容抛错和提交返回 false。核对帧完成通知、下一帧与命中区域，只发布已接受的几何。
- 在计数器与长列表上验证分数 CSS 宽高、DPR 变化、零尺寸、隐藏恢复和连续调整。静止后连续 8 个浏览器刷新机会没有额外应用提交。测试观察用的 RAF 与应用自身请求分开统计。

### W2.3　上下文丢失与清理

- 在 window 接入上下文事件和调度暂停。Surface 在丢失时使正在使用的目标失效，graphics 放弃旧设备。用恢复后的新目标完整重绘。排查场景、图层、图集和主题缓存对旧上下文的引用。
- 在状态示例与编辑器中使用 `WEBGL_lose_context`。覆盖空闲丢失、绘制中失效、连续两次恢复、隐藏时改尺寸、等待中关闭和恢复失败。检查恢复后编辑内容、选区、滚动、焦点和下一次点击。扩展不可用的环境记录缺项，另选可控环境完成恢复实验。
- 复验同步异常、回调抛错、退出、回调中关闭、重复 close、同元素同后端重挂和新元素强制 CPU 重启。检查 DOM、GL 注册、计时器、回调和应用引用的释放。

**完成条件**　原四个应用及新增 GPU 用例通过，三个 UI 示例按两种后端分别验收。强制 webgl2 不允许静默回退，auto 在可回退条件下稳定走 Raster。丢失期间没有忙循环，恢复时只重建设备相关状态。保留默认 raster，发现 GPU 回归时宿主可明确选择 raster。

<a name="w3"></a>
## W3　完善浏览器输入和可访问性

[设计 §5](DESIGN.md#pointer) · [设计 §6](DESIGN.md#editing) · **主要涉及 scoop-ui 的 window、surface、ui 和 component**

### W3.1　先修指针与滚动，再接本地拖放

- 在 [Window](../../specs/SCOOP-WINDOW-SPEC.md) 明确 Web 连击阈值、取消、滚轮单位和浏览器默认动作。在原有 Web 输入测试上复现按下次数恒为 1、DPR 2 下滚轮位移减半和页面滚动被截断。使用真实鼠标操作验证连击，合成事件补单位和异常时序。
- 调整 `scoop.window/native/wasm/window.c`、`platform/wasm/input.scoop` 与 Surface 的 Web 输入适配。验证按下与释放配对、四击计数、超时与移动重置、捕获异常、浏览器失焦、触摸与笔互不抢占。两个窗口实例交替切焦，不重复取消。
- 验证两轴 pixel、line、page 和嵌套滚动。DPR 1、1.5、2、3 下逻辑位移一致。内层到边界后外层可继续，全部未消费时页面可滚动，缩放快捷手势可用。测试不可取消事件。
- 根据 [Window 拖放](../../specs/SCOOP-WINDOW-DRAG-DROP-SPEC.md) 和 [UI 拖放](../../specs/SCOOP-UI-DRAG-DROP-SPEC.md) 统一真实鼠标与 Contact 来源。先以小型拖放用例验收，再以 W4 的 Tree 和文字拖放复验。验证拖动预览、跨目标、放下、Escape、取消、关闭和自动滚动停止。补做原生移动端 Contact 回归。

### W3.2　编辑与手机输入

- 在 Window 及[文本输入用途规范](../../specs/SCOOP-WINDOW-TEXT-INPUT-PURPOSE-SPEC.md)明确 Web 能力边界。补齐 `beforeinput` 未处理动作、不可取消替换、组合结束事件次序差异与反向选区的失败用例。
- 在 `editing.c`、`clipboard.c` 以及相应 Scoop 连接中按编辑版本处理确认、差分和迟到回调。覆盖组合提交与取消、同字连输、emoji、双向文字、剪切失败、拒绝权限、菜单等待中切换编辑器和关闭。对一个编辑动作检查文档内容、选区与一次撤销的结果。
- 增加软键盘几何、视口改变和候选位置测试。分别模拟无 API、浮动键盘、底部停靠、页面已缩小。实机检查浏览器放大、旋转、滚动、切应用与收起键盘，确认编辑光标可见且无重复底部空白。

### W3.3　语义、光标与偏好

- 在 [Window 可访问性](../../specs/SCOOP-WINDOW-ACCESSIBILITY-SPEC.md)、[UI 可访问性](../../specs/SCOOP-UI-ACCESSIBILITY-SPEC.md)核对角色、状态与动作映射。先覆盖输入、开关、范围、菜单、对话框和动态播报，再覆盖 Tree、ListView、GridView 与 DataTable。
- 保留 provider 身份，检查增量发布时属性清理、焦点恢复、滚动定位、惰性节点重用、键盘与读屏重复激活、已销毁节点以及受保护输入。用浏览器可访问树和真实动作结果交叉验证。
- 接通调整大小等光标反馈和运行中媒体偏好变化。模拟两次系统切换，验证系统模式跟随、显式设置保持、减少动态效果后动画收敛、关闭后无监听残留。

**完成条件**　Raster 与 WebGL 上跑同一组关键操作，比较最终文本、选择、焦点、滚动与动作次数。浏览器合成事件、调试协议输入和系统输入法分列结果。未完成真机或读屏检查时，保留对应未验收项。

<a name="w4"></a>
## W4　让同一套 Gallery 可以静态部署

[设计 §7](DESIGN.md#gallery) · [交付设计](DESIGN.md#delivery) · **主要涉及主题、Gallery 入口和跨库测试**

### W4.1　主题与目标依赖

- 核对 [UI](../../specs/SCOOP-UI-SPEC.md)、[Style](../../specs/SCOOP-UI-STYLE-SPEC.md)、[Theme](../../specs/SCOOP-UI-THEME-SPEC.md) 和 [Component](../../specs/SCOOP-UI-COMPONENT-SPEC.md) 的目标范围。为四个缺失主题增加 Web 共享选源，检查五个主题的独立消费与组合构建。验证 macOS 预设不拉入 AppKit。
- 更新本地 registry 选源与测试准备。分别验证路径消费、SLIB 消费和 registry 版本消费。对原生条件或未解析符号，按实际共享调用补齐依赖，保留完整主题目录。

### W4.2　消除共享示例对原生循环的依赖

- 用最小 Web 应用先验证 core 协程启动、并发等待、父任务取消、子任务异常和关闭期间清理。模拟任务早于、晚于、同时遇到取消，确认不重复恢复、不在窗口销毁后修改状态。
- 按[任务设计](DESIGN.md#gallery)将作用域和挂起函数从宿主注入五个模型，同步处理 Conversation 应用内部的实例。更新共享与原生入口清单。检查 Web 目标闭包不再包含 `scoop.asyncio` 和 `scoop.window.asyncio`。
- 保留 Tree 首次失败与重试、Toast 完成或提前关闭、消息流与图片并发、会话附件进度和问卷提交。测试切页取消、重进、重复启动、GPU 恢复和关闭时挂起。复跑桌面 Gallery 模型测试，检查 iOS 和 HarmonyOS 示例构建。

### W4.3　挂载、资源与完整目录

- 在 `src/scoop.ui.component/examples/shadcn/web` 增加独立入口，连接主题、窗口、任务、UI 根和偏好。页面提供自动选择、实际后端和显式 CPU 重启。保留原编辑器部署示例。
- 准备字体、字形覆盖用例、许可与内嵌图像，保持临时构建目录的相对依赖。验证从子路径部署、资源缺失、非 ASCII 文本、无网络业务依赖和重挂。
- 用共享库测试比对 Demo 枚举、未筛选目录、标题和[页面分发](../../../src/scoop.ui.component/examples/shadcn/src/gallery_demo.scoop)。浏览器从目录逐项打开，断言详情标题和至少一个页面特有的可见元素或可执行动作，再返回目录。使用已有语义、控件名称和自动化标识。拒绝仅按标题判断空白页。目录变化时检查缺项、重复和额外入口。
- 按下表做深度交互。在一套固定浏览器环境分别以 Raster 和 WebGL 走完所有入口，其余引擎运行代表场景。五种主题均覆盖编辑、列表、浮层、材质与应用页。避免把全部尺寸、引擎与主题做无差别笛卡尔积。

| 流程 | 验收结果 |
| --- | --- |
| 搜索、无结果、清除、进入详情、返回、横竖屏切换 | 完整目录恢复，719 与 720 逻辑宽度处导航和布局正确 |
| Input、Textarea、Input OTP、方向、日期选择、组合框 | 支持键盘、触摸、中文输入与取消。光标、焦点和菜单定位正确 |
| Dialog、Sheet、Drawer、菜单、Toast | 内外焦点和关闭顺序正确。禁用项无动作，状态更新可播报 |
| 长列表、表格、Tree、Resizable、Chart | 选择、排序、滚动、拖动、调整大小和绘制可用，取消后无残留 |
| Liquid Glass、GIF / Sprite、图标、图片 | 检查动画、当帧背景及材质回退。切换页面后旧动画停止，恢复后无旧纹理 |
| Settings、Workspace、Data、Conversation | 分别操作设置、窄屏导航、数据与确认、发送和问卷。主题切换和设备恢复后保留模型 |

### W4.4　候选发行与默认后端决策

- 执行[统一验收](#matrix)和[交付步骤](#release)。比较同一发行应用下两个后端的正确性、性能和内存。记录 GL 链接对原编辑器的影响以及 Gallery 资源成本。
- 根据结果单独决定是否把省略参数时的默认值切换为 auto。若切换，先修订装载器规范和宿主示例，再以省略参数、强制 raster、强制 webgl2 和显式 auto 复跑。兼容性或性能证据不足时保留 raster 默认值，Gallery 仍显式使用 auto。

**完成条件**　可从临时 registry 和独立安装工具构建并静态访问 Gallery，全部目录和五种主题可用，代表场景、任务取消与恢复通过。说明真实验证的设备、版本、后端和已知差异。公开发布与默认值切换分别决策。

<a name="matrix"></a>
## 统一验收矩阵

下表给出建议的最小组合。浏览器支持按实测环境记录。能力缺失与执行失败分开统计，不能用 Raster 成功替代 WebGL 成功，也不能用桌面触控模拟替代手机结果。

| 层次 | 环境和版本 | 必测内容 |
| --- | --- | --- |
| 工具链和库 | release，正常安装的 CLI 与目标系统库，Node 无 DOM | 纯 Wasm、GL SDK 请求、C++ 目标归档、重链、热构建、graphics / text / SVG 离屏、失败诊断 |
| 浏览器原基线 | Playwright Chromium、Firefox、WebKit | 原 lifecycle、custom、state、editor，默认值兼容、事件队列、异常退出与关闭。W2 起原有 2D 专用测试强制 raster |
| GPU 与回退 | 每种引擎分别运行强制 webgl2、raster 和 auto | 有 GL 时检查真出图与丢失恢复。无 GL 时检查强制失败和自动回退。另测预占 2D、初始化中断、重挂与双实例 |
| 布局与输入 | DPR 1、1.5、2、3，分数 CSS 尺寸，窄屏与宽屏 | 尺寸取整、命中、滚轮、拖动、编辑、候选锚点和语义位置。至少一次运行中跨 DPR、零尺寸及前后台切换 |
| Gallery 目录 | 固定可复现环境，双后端各一次全目录 | 基线 78 项逐一可达，无空白详情或未处理异常。另在三引擎跑五种风格与代表交互 |
| 桌面人工 | 优先 macOS Safari 与 Windows Chromium 系浏览器 | 真实 GPU、系统中文输入法、剪贴板权限、浏览器缩放、Tab / Shift+Tab、VoiceOver 或 NVDA。记录浏览器与读屏组合 |
| 手机人工 | 优先 iOS Safari 和 Android Chrome | 系统中文输入、键盘遮挡和收起、横竖屏、长按及取消、切到后台再返回、VoiceOver 或 TalkBack。关注高 DPR 下的峰值内存 |
| 原生回归 | 受影响的 macOS、Windows、Linux 及移动端 | graphics 设备借用、Surface 调度、Contact 拖放、主题和 Gallery 的原生运行。构建通过与设备执行分列 |

### 性能复验方法

1. 在同一设备上使用同一份 release 产物，交替运行两个后端。固定浏览器、缩放、视口、数据集、字体、主题和输入序列。记录是否有电源限制与浏览器软件渲染。确认实际后端。测量时关闭诊断包装和连续截图。
2. 建议每个场景每个后端至少 5 次独立运行，预热后采集相同时长的滚动、编辑、动画和玻璃材质交互。冷启动用独立缓存环境，热启动保留资源缓存。以实际可见内容确定首帧。区分显示间隔、主线程耗时和 GPU 提交耗时，保留中位数、P95 与离散情况。
3. 同样的静态页面停下操作再观察 8 个刷新机会。连续切换主题、改变尺寸、关闭重挂，并在支持的环境重复丢失与恢复。检查应用 RAF、页面元素、定时器、Wasm 内存与可观测的 GPU 资源是否持续增长。浏览器保留的堆容量和仍然活跃的对象分别记录。
4. 结论逐项对应[性能和默认策略](DESIGN.md#delivery)。优先看真实高像素设备的帧间隔、长帧与内存。若波动足以覆盖两种后端的差距，结论记为未确认。若选择保持 Raster 默认，说明 WebGL 适合显式启用的场景和后续要验证的问题。

<a name="release"></a>
## CI、跨仓库交付与回退

### 测试入口

- 沿用 [Wasm fixture](https://github.com/scoop-lang/scoop/tree/main/tests/wasm) 的 `python3 tests/run_fixtures.py --suite tests/wasm`，以及对应 Cone 的 release 测试。工具链变更另按[仓库规定](https://github.com/scoop-lang/scoop/blob/main/AGENTS.md)执行 Rust、正式 CLI 和脚本回归。
- 依照[浏览器集成测试](https://github.com/scoop-lang/scoop/blob/main/scripts/README.md#浏览器集成测试)的现有命令准备发行模式的应用，在临时目录对三个引擎调用 `node "$web/browser.mjs" "$engine" "$web/apps"`。默认包含 Gallery 和 GPU 用例，额外的性能采样需要显式选择。
- [Scoop CI](https://github.com/scoop-lang/scoop/blob/main/.github/workflows/ci.yml) 的完整浏览器步骤当前依赖手动触发，[scoop-ui CI](../../../.github/workflows/ci.yml) 尚缺对应 Web 覆盖。建议在相关 PR 上用候选 UI 跑 Chromium 的双后端小场景和定向 Cone 测试。三引擎、全部目录和安装后验证放在集成与发行前执行。无 WebGL 能力的执行机需要另配能覆盖该路径的环境。

### 建议合入次序

| 次序 | 产出 | 回退方式 |
| --- | --- | --- |
| 1. Scoop 工具链 | SDK 库支持、装载器兼容扩展、既有库回归、候选测试入口 | 未使用新声明的应用继续走既有链接和默认呈现 |
| 2. scoop-ui 候选库 | graphics → window / surface → UI / style / component → Gallery。分阶段消费同一候选工具链 | 仅 GPU 呈现异常先显式 raster。构建或共享层回归则恢复上一个兼容的库组合 |
| 3. 跨库集成 | 库提交可供检出后更新 Scoop 的库锁定，在干净目录按固定版本重建。用本地 registry 及安装后的工具复跑，核对声明的目标、Skia 归档与离线复用 | 保留上一版成套工具、库版本与已验证的静态应用 |
| 4. 对外发布准备 | 先提供支持新 SDK 声明的工具链版本，再按依赖顺序发布目标库。更新[安装与嵌入说明](https://github.com/scoop-lang/scoop/blob/main/scripts/distribution/README.md#wasm-web)、示例及[编程文档](https://github.com/scoop-lang/scoop/blob/main/docs/scoop-programming/UPDATE-WORKFLOW.md) | 不兼容时固定已验证组合。已绑定 GL 的页面按设计使用新画布重启 |
| 5. 默认值评估 | 独立评审真机数据和失败路径，通过后再修改省略选项的行为 | 恢复默认 raster，保留显式 webgl2 供复测 |

### 实施后留存的证据

[VALIDATION.md](VALIDATION.md) 按阶段记录日期、提交和版本、测试入口、实际后端、通过及未通过的场景、跳过原因、真机结论和待处理项。附上体积与性能摘要、最小复现步骤以及默认值决定。仅记录已执行的结果。本计划不要求立即发版，也不包含 W5 的通用异步 I/O 或 W6 的 WebGPU 设计。
