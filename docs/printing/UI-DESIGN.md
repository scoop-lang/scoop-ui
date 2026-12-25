# scoop.printing.ui 交互打印与预览设计

本文记录交互设计和候选方案。0.1.0 的公开接口见[规范](../specs/SCOOP-PRINTING-UI-SPEC.md)，可用范围见[验证记录](VALIDATION.md)。核心类型和直打行为见 [scoop.printing 设计](https://github.com/scoop-lang/scoop-base-cones/blob/main/docs/printing/DESIGN.md)，任务拆分见[实施计划](PLAN.md)。下文标明候选方案，公开签名与运行时约束以规范为准。

## 1. 三种用法

| 用户动作 | UI 层负责 | 实际提交方 |
| --- | --- | --- |
| 仅预览 | 打开文档、浏览、缩放、显示限制 | 无。预览可在没有默认队列、无打印服务或无直打能力时工作 |
| 打开系统打印面板 | 传入文档、标题、窗口和锚点，处理取消、关闭和回调 | macOS、iOS、鸿蒙等由系统接管。Windows 面板返回打印 DC 后仅交给核心绘制一次。Linux 按选定 GTK 流程提交一次 |
| 使用应用自定义面板 | 枚举队列、编辑设置、展示打印计划、确认与跟踪 | `PrintService.submit(plan)`。此路径不再打开系统面板 |

两个提交按钮分别显示“系统打印…”和“打印”。前者把原稿交给系统，由用户在系统面板中重新选择参数。后者只在当前计划有效并且设备支持直打时可用。如果应用要求必须遵守预先指定的页码和参数，只提供能够执行该计划的路径。禁止失败后自动切换提交方。

`scoop.printing.ui` 是独立 Cone，依赖核心包以及直接使用的 `scoop.window`、`scoop.ui`、`scoop.ui.component`、`scoop.surface`、`scoop.graphics`、`scoop.pdf`、`scoop.pdf.reader`、`scoop.pdf.ui` 和基础库。原生面板不强制创建预览组件。采用同一个 PDFium 包，不复制一套后端。宿主按需要引入 writer 或排版引擎，两个打印包均不依赖文档编辑器或特定主题。

## 2. 公开入口

| 设计入口 | 职责与生命周期 |
| --- | --- |
| `ComponentScope.printController(service)` | 在发起窗口挂载一次，借用应用持有的 PrintService。通过 scope.resource 持有控制器，卸载时关闭 |
| `controller.capabilities` / `controller.supportsSystemDialog` | 前者反映核心服务的直打与跟踪能力，后者表示平台支持系统交互。显示时再核对文档权限、窗口与服务状态 |
| `controller.load(source, policy)` / `controller.useDocument(document)` | 异步读取新文档，或接管已检查的不可变快照。收到新版本时使旧计划失效 |
| `controller.state` | 可观察的不可变 UI 快照。组件用现有 State 和 Binding 更新，不把原生对象放进业务模型 |
| `controller.refreshPrinters()` / `controller.selectPrinter(id)` | 刷新或选定队列并异步取得设备能力。选中项以 PrinterId 保持 |
| `controller.updateDraft(draft)` | 用新的 PrintSettingsDraft 更新草稿。页码与份数保留原始文字，可选值区分沿用设备默认和显式指定 |
| `printPreview(controller, options)` | 返回可嵌入的 View，可单独使用。选项包含单页或连续模式、初始适宽、是否显示纸张边界 |
| `printSettings(controller)` / `printPanel(controller)` | 前者提供设置区域。后者组合预览、设置、提示和操作按钮。应用可自行放入窗口、侧栏或对话框 |
| `controller.openSystemDialog(options)` | 用当前文档请求系统交互，返回 `PrintSession?`。仅接受标题与可选锚点，无文档或已有在途交互时返回 `None` |
| `controller.prepare()` / `controller.submitPrepared()` | 前者启动预检并更新计划状态。后者返回 `PrintOperation<PrintReceipt>?`，仅对匹配当前文档与设置的就绪计划执行提交 |
| `printProgress(record)` / `printJobs(model)` | 分别显示本次交互和应用持有回执的作业列表。列表不自动枚举其他用户的作业 |
| `PrintSession.result`、`observe(callback)`、`requestCancel()` | 读取结果、订阅一次完成、请求取消本次交互。关闭订阅仅停止通知 |

服务由应用或上层作用域持有，允许多窗口共用。控制器卸载时只解除借用。应用先结束未完成的交互，再发起 `requestClose()`，原生端在非 UI、非服务线程等待 `close()`。Web 控制器调用 `load` 时通过 `ApplicationProxy.post` 提供调度回调，宿主结束时一并关闭未完成的加载。

只调系统面板可用 `ActiveApplication.showPrintDialog(window, document, options)`，直接返回 PrintSession，无需挂载组件或先枚举打印机。便捷入口与控制器共用平台会话。Windows 系统面板在需要接管 DC 时由会话持有临时服务，提交结束后请求关闭。控制器的自定义直打路径复用借入的服务。移动端绑定当前场景，Web 绑定当前挂载实例。

[ComponentScope](../../src/scoop.ui/src/lifecycle/scope.scoop) 提供 nativeWindow、application、resource、onDispose 和 observeWindow。操作只在点击、快捷键等显式命令中启动，render、measure、scene、状态恢复及组件重新挂载均无打印副作用。桌面应用可把 ⌘P 或 Ctrl+P 接到同一命令。浏览器仅在应用能处理时抑制默认快捷键。

## 3. 数据流与交互状态

### 3.1 状态和失效

| 状态域 | 内容 | 变化后影响 |
| --- | --- | --- |
| 文档 | Empty、Loading、Ready(document)、Failed，含文档修订 | 替换时取消旧加载、旧预检和预览任务，清空页码与几何，已提交作业仍保留旧回执 |
| 预览视口 | 当前页、缩放、滚动位置、单页或连续、查看旋转 | 只更新画面，不改变打印方向、比例或文档字节 |
| 设备 | 队列列表、当前 PrinterId、能力、加载和错误 | 换机时禁用确认，重新验证所有设备相关设置，不能把旧选项静默改成默认 |
| 设置草稿 | 页码输入原文、份数、逐份、纸型、方向、双面、颜色、分辨率、缩放和裁剪确认 | 编辑立即使旧计划失效。保留尚未完成的输入，失焦或确认时展示字段错误 |
| 打印计划 | Empty、Checking、Ready(plan)、Invalid(errors)、Stale | 用文档修订、目标和设置版本识别结果。过期成功和失败都不覆盖新状态 |
| 本次交互 | 空闲、等待展示、面板中、准备提交、提交中、收尾、已完成 | 每个窗口同时只有一个未结束的提交或面板会话。系统队列状态独立于面板 |

应用传入源数据，不将 UI 状态反写到打开的 PDF。设备能力查询、文件读取、预检和图像任务各有请求身份，切换目标或原稿后丢弃迟到结果并释放负载。更换源时先固定正在提交的旧快照，新的选择不影响在途提交。预检可以合并连续输入，确认操作必须核对当前版本，不能以定时器结束作为有效依据。

### 3.2 确认规则

1. 首次显示预览无需设备。打开自定义打印设置时才枚举设备。无默认设备时保留未选择，列举为空时显示“未找到打印机”，查询出错时提供重试。
2. 页码显示从 1 开始，支持全部页、当前页和形如 `1,3-5,8` 的范围。接受普通和全角逗号及分隔符周边空白。拒绝 0、倒序、空段、超出页数和整数溢出。预检前把当前页解析为明确的文档页，范围按[核心页码合同](https://github.com/scoop-lang/scoop-base-cones/blob/main/docs/printing/DESIGN.md)合并。若当前页随滚动切换，当前页模式下旧计划立即失效。
3. 设备默认值与用户显式值分别保存。例如用户选择两份后切到仅支持一份的设备，显示冲突和修正入口。份数不改变源文档页数。双面和设备拼版不明时只显示“选中 N 页，M 份”，不估算纸张数。
4. 默认打印固定版式。若宿主提供按纸张重排的回调，将纸张、可打印区、内容边距和文档版本交给宿主，返回新 PrintDocument 后重新校验总页数和范围。重排未完成或失败时保留可识别的旧预览并禁用确认。
5. 自定义面板确认时在同一 UI 事件内锁定 session ID、文档和计划，先禁用重复动作再调用后端。重复点击、快捷键重入和重复原生回调都不会创建第二个任务。PlanChanged 返回设置区域，明确标出发生变化的选项，再次确认前不提交。

## 4. 预览渲染

### 4.1 原稿预览

复用 [scoop.pdf.ui 的 PdfView](https://github.com/scoop-lang/scoop-pdf/blob/main/src/scoop.pdf.ui/README.md)。在 Element 挂载时由同一 scope 创建可聚焦的 area 和 focusTarget，再调用 `scope.pdfView`。打开快照时传递同一份字节和相同的读取限制。先 `context.place`，再 `view.present`，绘制后的 `visiblePages()` 用于页码和叠层。输入命中只使用已提交帧的几何。卸载时按 scope 合同释放视图。

工具栏用 `goTo`、`fitWidth`、`zoomAt`、`setDisplayMode` 和 `currentPage`。查看缩放、旋转、文本选区和搜索高亮都不能进入打印内容。原稿预览保持源页号，未选页做清晰标识。“仅看选中页”使用 SinglePage 模式，前后导航沿规范化范围调用 `goTo`。首版连续模式始终展示全部源页，不把显示序号作为提交页码。

原生端复用视图读取线程、可见区瓦片和缓存预算，Web 在宿主事件循环处理，避免一次栅格化全书。首版不用后台再生成一套全页缩略图。页加载失败可重试，整份失败保留错误。禁止提取或复制的内容继续由 reader 和 PdfView 控制，不能通过自制文字叠层或辅助功能泄露。

### 4.2 纸张预览

只有能确定纸张大小、可打印矩形、方向、内容放置和执行方时才显示“纸张预览”。若原生面板或驱动将决定最终缩放，明确显示“原稿预览，纸张效果由系统确定”。原稿视图的缩放和旋转不能代替打印计划。

1. 从 PrintPlan 取得每页以 pt 表示的纸张、可打印区和内容矩形。页面外框、不可打印区、裁剪警告分别绘制。保留原稿裁剪与固有旋转。几何换算只在核心计算，UI 增加视口平移和缩放。
2. 原稿按页嵌入纸张需要独立的页面放置。使用 `PdfPagePlacement` 与 reader 的 `renderTile` 计算可见范围和局部图像。只有纸张模式启用这条路径，不假设 PdfView 可以注入任意纸张布局。两个模式共享文档快照，切换时回收非活动模式的在途预算与图像。
3. 缓存键至少区分文档修订、源页号、裁剪、旋转、采样档、批注模式与瓦片区域。受限于统一的图像和在途字节预算。旧任务交付时检查版本，预算不足时降低预览采样率，不改打印 DPI。设备颜色转换、驱动字体替代和物理色差不作精确承诺。
4. 同一份几何用于命中和辅助功能页框。初次预检返回 `ClippingRequired` 时，根据核心提供的详情显示越界的页号、方向和距离。用户确认后将 `allowClipping` 设为 true 并重新预检。更换原稿、纸型、方向、比例或目标后清除该许可。打印预览中的边框、阴影、未选标志和警告均不得写入输出。

### 4.3 布局与无障碍

宽窗口采用预览区加设置侧栏，窄窗口改为可返回的设置页，保留当前页和草稿。焦点顺序覆盖文档导航、设备、页范围、参数、取消、打印。页码输入错误关联到字段，队列状态只在有意义的变化时播报。提供键盘、鼠标、触摸和读屏可访问的动作，支持 RTL、字号变化和减少动画。适宽仅调整视口，不能修改介质。

## 5. 原生面板和窗口生命周期

### 5.1 统一会话

`PrintSession` 保存取消意图和唯一的最终结果。各平台的展示对象管理窗口、文档和提交阶段。受理时统一检查文档的打印许可、路径能力及窗口是否已有活动会话。系统面板额外取得原生面板登记。自定义面板直打期间只禁用重复提交，窗口其余操作可继续。逻辑上依次经过等待展示、展示、提交、收尾与完成。直打跳过展示，取消或只预览可跳过提交。系统没有报告进入提交阶段时保持在已确认的阶段，不伪造进度。

| 结果 | 可证明的事实 |
| --- | --- |
| `Submitted(receipt)` | 核心或原生队列明确接收，只有提供了可用 job 引用才能继续跟踪 |
| `SystemCompleted` | 平台报告交互流程成功，但没有可复用的系统队列回执 |
| `Saved`、`Previewed`、`SettingsApplied` | 明确得知另存、预览或只更新了设置 |
| `HandedOff` | 只移交给浏览器或查看器，无法确认用户操作 |
| `Cancelled` | 已确认未提交或系统明确确认取消 |
| `Indeterminate(detail)` | 取消和错误无法区分、应答丢失或无法排除部分输出。显示核查队列的提示 |
| `Failed(error)` | 已确认的错误，保留阶段、原生域、代码和可重试条件 |

会话终态写一次，先保存结果再通知订阅者。`observe` 返回可关闭的订阅。窗口存活时订阅通知在所属 UI 线程交付，晚订阅也能读到终态。无法继续投递时保留结果并完成资源清理。面板关闭后无需继续占用窗口等待设备出纸。用户关闭设置面板不等于撤销系统作业。取消操作、请求撤销与已撤销要分别呈现。卸载只解除观察并终止仍属于本窗口的交互。已经提交或仍可能提交的任务，由应用级持有者保留结果，不能因视图消失而遗失回执。

### 5.2 桌面窗口协作

现有 [NativeApplicationLease](../../src/scoop.window/src/native/application_lease.scoop) 能保活应用、借用窗口并延迟原生命令。[窗口模态](../../src/scoop.window/src/modal/lifecycle.scoop)和[文件对话框](../../src/scoop.window/src/dialogs/lifecycle.scoop)还需要识别来自其他 Cone 的活动面板。`scoop.window` 0.1.6 在 `scoop.window.native` 提供通用的窗口级面板登记，内部和已有文件面板共享输入限制与冲突检查。窗口库不引入打印类型。

1. 受理前核对窗口与应用归属、可见性、交互资格及现有模态。已占用的同一窗口返回 ResourceBusy。不同窗口能否同时展示还要服从原生后端限制。首版要求窗口归属，应用级设备任务无须此登记。
2. 登记成功后阻止被覆盖窗口的菜单、快捷键与指针命令，保留其他已有模态的限制。在 `postNative` 中启动展示，等业务处理器和事件派发返回后再进入可能的原生模态循环。不能重入托管事件循环。
3. 处理隐藏、关闭、退出、展示失败及用户取消。登记的关闭请求优先于普通业务命令。只能通过该面板支持的方式关闭，不向不相关的对话框发送关闭消息。无法抢占的系统调用保留租约到真实返回。
4. 确认原生对象不再访问父窗口后，移除登记，恢复其他限制下的输入资格，按条件恢复焦点，释放租约。控制器通过 `ApplicationProxy.post` 接收后台业务结果。应用退出时业务投递可能被拒绝，原生释放必须由独立的清理路径完成。`NativeApplicationLease.postControl` 要在所属线程调用，不能当作跨线程代理。详见[退出流程](../../src/scoop.window/src/owner/shutdown.scoop)。
5. 应用级任务记录与面板登记分开持有。面板在移交 DC 后可以释放父窗口，Windows 工作线程只持独立的打印数据。视图卸载后，迟到完成只更新仍有效的应用级记录。

### 5.3 平台实现

#### macOS

在主线程用 PDFKit 创建 `PDFDocument`，复核 `allowsPrinting`、页数和解锁状态。采用独立 `NSPrintInfo`，由 `printOperation(for:scalingMode:autoRotate:)` 得到 `NSPrintOperation`。通过 `runModal(for:delegate:didRun:contextInfo:)` 与实际文档窗口关联。保留文档、操作和代理到回调结束。完成布尔值为假时若无进一步证据，交付 Indeterminate。成功时结合明确可得的 jobDisposition 区分存盘、预览或系统完成。直接导出保留原 PDF 字节。[PDFKit](https://developer.apple.com/documentation/pdfkit/pdfdocument/printoperation%28for%3Ascalingmode%3Aautorotate%3A%29) · [AppKit 回调](https://developer.apple.com/documentation/appkit/nsprintoperation/runmodal%28for%3Adelegate%3Adidrun%3Acontextinfo%3A%29)

#### Windows

使用窗口所属的 STA 和 HWND，调用 `PrintDlgExW`，按页数提供 `PRINTPAGERANGE` 缓冲。请求 `PD_RETURNDC` 和 `PD_USEDEVMODECOPIESANDCOLLATE`。仅当 HRESULT 为 S_OK 且 `dwResultAction == PD_RESULT_PRINT` 时才能提交。Apply 和 Cancel 分别返回，不执行绘制。没有对应语义的“选区”“当前页”要禁用。检查打印到文件的需求，必须在 UI 层取得明确目标或报告不支持，不能把会弹窗的 `FILE:` 参数交给无界面路径。

把选中范围转换为核心页索引，复制必要的队列标识，再将 HDC 独占转交给[核心 Windows 专用入口](https://github.com/scoop-lang/scoop-base-cones/blob/main/docs/printing/DESIGN.md)。受理失败时 UI 删除 DC。所有出口都按分配方式释放 DEVMODE、DEVNAMES、范围缓冲及 COM 资源。面板接管的份数和逐份设置不能再靠绘制循环执行。[微软接口](https://learn.microsoft.com/en-us/windows/win32/api/commdlg/ns-commdlg-printdlgexw) · [资源清理](https://learn.microsoft.com/en-us/windows/win32/dlgbox/using-common-dialog-boxes)

#### Linux GNU

0.1.0 在 GTK 主上下文中使用下述 `GtkPrintOperation` 路径。另一种候选方案是在现有 GTK 4.18 主上下文中绑定父窗口和 `GCancellable`。针对已验证能接收 PDF 且能确定选页执行方的路径，使用 `GtkPrintDialog.setup` 读取设置，携同一次 setup 调用 `print_file`。本地与 portal 分别验收。文件必须保留到 finish，用户关闭、应用请求取消与后端错误分别处理。[GTK 设置](https://docs.gtk.org/gtk4/method.PrintDialog.setup.html) · [文件打印](https://docs.gtk.org/gtk4/method.PrintDialog.print_file.html) · [portal 约定](https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.Print.html)

对无法保证格式和选页的环境，优先从一开始选用 `GtkPrintOperation`，提供页数，按 `draw-page` 的 0 起索引绘制到 Cairo。按打印用途渲染，限制条带内存，区分同步返回和异步 done。对已经弹出面板才发现不能满足的设置，明确报错，不自行再弹第二个面板或改走 CUPS 直打。只验证了全部页的路径不能宣称支持范围。[GTK 按页回调](https://docs.gtk.org/gtk4/signal.PrintOperation.draw-page.html) · [执行与完成](https://docs.gtk.org/gtk4/method.PrintOperation.run.html)

#### iOS／iPadOS

在当前 [UIKit 场景](../../src/scoop.window/platform/ios/scene.scoop)主线程检查打印可用性和 `canPrintData`。共享控制器在同一时刻只允许一个活动任务。用 `UIPrintInfo.jobName` 和单个多页 `printingItem`。iPhone 用 sheet，iPad 用所属内容视图与触发按钮矩形做锚点。快捷键发起时可用当前视图内的有效锚点。场景断开后请求 dismiss 并等待原生引用结束，不能借用其他 scene 的窗口。

检查 present 的返回值，回调优先保留 error，明确成功返回 SystemCompleted，无错误且未完成按确认的取消语义处理。已通过选择器获得 `UIPrinter` 时可提供 UI 库专属的定向打印能力，仍由 UIKit 管理，不在核心宣称无界面可用。[交互控制器](https://developer.apple.com/documentation/uikit/uiprintinteractioncontroller) · [指定打印机](https://developer.apple.com/documentation/uikit/uiprintinteractioncontroller/print%28to%3Acompletionhandler%3A%29)

#### Android

Android 的打印登记与窗口绑定同寿命，`scoop.jni` 在 Java 主线程为每个场景持有一个 [ScoopPrint](../../src/scoop.printing.ui/native/android/java/ScoopPrint.java) 全局引用。登记晚于首次 UI 挂载时，支持状态的变化使已显示的按钮更新。窗口断开即释放引用。每次交互独占一个适配器，回调先检查当前适配器，再由 Scoop 比对登记对象的 Java 身份，避免旧窗口或迟到回调改变新会话。

已校验的固定版式文档按原页数响应布局，写入在后台线程进行。每次写入关闭目标并只报告一次结果。报告完整原稿实际包含的全部页面，Android 将用户选页映射到输出文件。面板退出后查询 `PrintJob` 状态，仍为 `CREATED` 时保留结果不确定性。[PrintManager](https://developer.android.com/reference/android/print/PrintManager) · [写入契约](https://developer.android.com/reference/android/print/PrintDocumentAdapter) · [AOSP 页面映射](https://android.googlesource.com/platform/frameworks/base/+/refs/heads/main/packages/PrintSpooler/src/com/android/printspooler/util/PageRangeUtils.java)

#### HarmonyOS

`HarmonyApplication.bind` 接收的 [ArkUI 上下文](../../src/scoop.window/platform/hmos/scene.scoop)不能替代 ArkTS 的 `UIAbilityContext`。由宿主显式登记当前 Ability 的打印桥和有效期，桥按窗口及会话 ID 关联回调。准备私有 PDF，关闭写端，通过 `fileUri.getUriFromPath` 和 `print.print([uri], context)` 打开系统预览。宿主需要声明 `ohos.permission.PRINT`。绑定缺失、能力缺失和拒绝授权分别给出诊断。

取得 PrintTask 后监听阻塞、成功、失败和取消。阻塞允许恢复，不能当成完成。Promise 返回只说明得到了任务。回调解绑、文件清理和场景重新绑定均需核对会话身份。系统仍在读取时不得删除文件，应用重启后只清理已确认遗留的本库文件。[华为打印 API](https://developer.huawei.com/consumer/cn/doc/harmonyos-references/js-apis-print/)

#### Web／Wasm GC

浏览器没有通用的本机队列接口。根据宿主能力提供“打开 PDF 打印”“下载 PDF”或“打印此文档”。在用户操作前准备好 Blob 或同源分页视图。由明确的点击触发打开或打印，浏览器拒绝新窗口时保留可操作链接。下载与外部移交必须符合文档策略。释放临时 DOM、事件订阅和无人引用的 Blob URL，不能在新页面读取前立即撤销。

直接打印 HTML 时，每页独立布局，按物理单位设置 `@page` 和页间断点。字体及图片未就绪时禁用按钮。避免打印仅包含窗口可见内容的应用 Canvas。大文档如果超过浏览器视图预算，优先提供 PDF 查看入口，不静默截断页数。`afterprint` 只能触发界面收尾。用户取消、是否已提交和实际出纸均不能由它推断。受限 iframe 可能没有任何打印事件，应保留返回入口和销毁清理路径。[HTML 打印算法](https://html.spec.whatwg.org/multipage/timers-and-user-prompts.html#printing) · [CSS 分页](https://www.w3.org/TR/css-page-3/)

## 6. 任务列表和故障恢复

- `PrintJobsModel` 由应用作用域持有，按本地操作身份添加记录。取得回执后附加系统 job 引用。多个窗口可以观察同一记录，无须在每个窗口重复提交或查询。列表默认只显示本次应用持有的作业。
- 已提交且可查询时提供手动刷新。需要自动刷新时，仅在面板可见且仍有活动任务时调度，单个作业最多一次在途查询，错误时退避。隐藏、关闭、进入终态或队列记录消失即停止。不可查询的回执只显示最后确认的事实。
- 尚在本地阶段显示“取消”，已提交且允许撤销时显示“请求撤销”。确认收到撤销请求后显示“正在撤销”，等待系统结果。不能把队列记录消失显示为“已打印”或“已撤销”。
- 字段校验失败保留草稿和焦点。确定未提交的错误可给出修正或重新打开面板的入口。提交结果未知时保留队列名、任务名、时间和可用 ID，提示核对系统队列。再次打印必须由用户主动发起。
