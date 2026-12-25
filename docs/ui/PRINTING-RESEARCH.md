# Scoop UI 跨平台打印调研

基线为 `scoop-ui` 的 `a3ad435` 和 [scoop.window 的 11 个目标](../../src/scoop.window/Cone.toml)。本文记录调研时的平台接口、限制和已有验证。当前实现见[版本记录](../printing/VALIDATION.md)。后续方案见[无界面打印设计](https://github.com/scoop-lang/scoop-base-cones/blob/main/docs/printing/DESIGN.md)、[交互打印与预览设计](../printing/UI-DESIGN.md)和[两库实施计划](../printing/PLAN.md)。

## 建议从已分页的 PDF 开始

无界面应用可以指定队列和参数直接提交。交互应用可提供自定义预览和设置，也可让用户在系统面板选择打印机和参数。已有 PDF 可直接作为输入。报表、图片和富文本先从完整业务数据排版，生成一次 PDF，供预览、导出和打印共用。截取窗口会漏掉滚动区外的内容和虚拟表格里尚未挂载的行。

| 平台 | 系统面板或交互路径 | 应用需要处理的部分 |
| --- | --- | --- |
| macOS | PDFKit → AppKit 打印面板 | 绑定文档窗口，区分打印、存盘与结果不明 |
| Windows | `PrintDlgExW` → PDFium → 打印机 HDC | 读取页码范围，按设备可打印区逐页绘制 |
| Linux GNU | GTK 4 `GtkPrintDialog` → 本地后端或 portal | 读取设置，确认目标接受 PDF，确认谁负责选页 |
| iOS／iPadOS | `UIPrintInteractionController` | 传单份多页 PDF，iPad 绑定发起操作的视图和位置 |
| HarmonyOS | ArkTS `print.print` → 系统预览 | 沙箱文件 URI、界面上下文、任务事件与文件清理 |
| Web／Wasm GC | PDF 查看器或独立分页 HTML | 提供明确的用户操作与下载入口，浏览器无法报告最终结果 |

## 文档与打印会话

### 生成文档

- [scoop.pdf.writer](https://github.com/scoop-lang/scoop-pdf/blob/main/src/scoop.pdf.writer/README.md) 0.1.2 已覆盖这些目标。`writePdf` 返回独立字节和页数，`writePdfFile` 生成文件。两者都会暂存完整输出。简单文章用 `planPdfPages` 按完整行分页，复杂段落可用 [scoop.pdf.layout](https://github.com/scoop-lang/scoop-pdf/blob/main/src/scoop.pdf.layout/README.md) 0.1.1 导出已有的分页结果。
- [现有双页测试](../../src/scoop.graphics.text/tests-cones/output/tests/output.scoop)展示了分行、路径、图片和复用绘图。生产代码可直接用 writer 的 `page.drawLines` 和 `page.canvas`。表格从同一版本的行列数据计算列宽、重复表头和断页点。Markdown 从文档模型按纸宽重新布局。页面画布只在同步回调内借用。
- 坐标以左上角为原点，1 英寸为 72 pt。纸张尺寸按 `毫米 × 72 / 25.4` 换算。区分纸张、硬件可打印区和应用内容边距。固定版式换纸时保持分页，建议默认只缩小过大的页面。原尺寸、自动旋转等选项按后端能力提供。若业务要求换纸后重新断行，再增加按纸张参数重新分页的入口，同时使旧页码范围失效。
- [scoop.pdf.reader](https://github.com/scoop-lang/scoop-pdf/blob/main/src/scoop.pdf.reader/README.md) 0.1.1 可检查外部 PDF 的页数、权限并做预览。保留文件及宿主的打印限制，防止在新线程重新打开字节时丢掉上层施加的限制。无法确认受限文档能否打印时，返回明确错误。

### 两个库与窗口层的分工

[scoop.printing](https://github.com/scoop-lang/scoop-base-cones/blob/main/docs/printing/DESIGN.md) 负责 PDF 快照、设置校验、队列直打和作业管理。macOS 与 Linux 共用 CUPS，Windows 走 Winspool 和 GDI，鸿蒙按能力接入原生服务。iOS 和 Web 保留公共模型与文档能力。[scoop.printing.ui](../printing/UI-DESIGN.md) 负责预览、自定义面板、原生交互和任务展示。依赖从 UI 指向核心，普通窗口和 UI 消费者按需引入打印库。

自定义面板用已校验的打印计划提交。系统面板按平台协议完成一次打印。Windows 面板交出的 DC 由核心接管，已经由系统提交的路径不再直打。内部使用从 0 起的半开页码范围，份数、排序、缩放和选页各由一方处理。

桌面可复用 [NativeApplicationLease](../../src/scoop.window/src/native/application_lease.scoop) 的 `acquireWindow`、`postNative` 和 `postControl`。窗口租约保护句柄寿命。[现有输入阻塞逻辑](../../src/scoop.window/src/modal/lifecycle.scoop)只遍历窗口模态和文件面板，需在窗口层补一个可供原生面板登记的作用域，接入[面板互斥、焦点与关闭流程](../specs/SCOOP-WINDOW-DIALOGS-SPEC.md)。等当前业务回调返回后再显示面板，原生结果回到窗口所属线程交付。面板结束且不再访问父窗口就解除输入限制，系统队列运行期间无需锁住窗口。移动端和 Web 走各自宿主生命周期。

核心用 `PrintOperation` 记录一次设备请求，UI 用 `PrintSession` 保存用户交互结果。两者都通过 `requestCancel()` 表达本地取消意图。已提交的作业按回执与平台能力另行请求撤销。

面板关闭、系统接收和设备出纸是三个时间点。取消请求与原生回调可能并发，只有能确认取消时才报告取消。提交后不能用迟到的取消覆盖结果。后端如提供队列跟踪，另行报告阻塞、成功或失败。状态不明时不要自动重试，以免多打。

## 桌面后端

### macOS

从 `NSData` 或文件 URL 构造 `PDFDocument`，检查解锁状态、`allowsPrinting` 和页数。用独立 `NSPrintInfo` 创建 `printOperation(for:scalingMode:autoRotate:)`，处理返回空值。普通文档可用 `.pageScaleDownToFit` 和自动旋转。启用 App Sandbox 的应用声明 `com.apple.security.print`。[PDFKit 打印入口](https://developer.apple.com/documentation/pdfkit/pdfdocument/printoperation%28for%3Ascalingmode%3Aautorotate%3A%29) · [打印权限](https://developer.apple.com/documentation/bundleresources/entitlements/com.apple.security.print)

用 `runModal(for:delegate:didRun:contextInfo:)` 绑定实际的 `NSWindow`，保留文档、操作和代理到完成回调。AppKit 的 `success == false` 同时涵盖取消和出错，缺少额外证据时应返回结果不明。成功时也要区分打印、预览和另存。需要保留原 PDF 文本、链接或签名的“导出”直接交付原始字节。[AppKit 完成回调](https://developer.apple.com/documentation/appkit/nsprintoperation/runmodal%28for%3Adelegate%3Adidrun%3Acontextinfo%3A%29) · [存盘目标](https://developer.apple.com/documentation/appkit/nsprintinfo/attributekey/jobsavingurl)

### Windows

1. 在当前窗口的 UI 线程调用 `PrintDlgExW`。设置有效的 `hwndOwner`、第 1 到 N 页、足够的 `PRINTPAGERANGE` 缓冲和 `PD_RETURNDC | PD_USEDEVMODECOPIESANDCOLLATE`。只有 `S_OK` 且 `dwResultAction == PD_RESULT_PRINT` 才提交。按 `PD_PAGENUMS` 读取选页，把闭区间 2–4 转成内部 `[1,4)`。份数和逐份排序由驱动处理，应用只绘制一遍。[微软结构定义](https://learn.microsoft.com/en-us/windows/win32/api/commdlg/ns-commdlg-printdlgexw) · [调用与清理示例](https://learn.microsoft.com/en-us/windows/win32/dlgbox/using-common-dialog-boxes)
2. 将打印机 HDC 的使用权独占交给工作线程。在该线程打开、使用和关闭 PDF。调用 `StartDocW` 后保留任务 ID，按选页执行 `StartPage → 绘制 → EndPage`，最后 `EndDoc`。逐步检查返回值，在尚未结束的任务上处理失败或取消时调用 `AbortDoc`。所有出口释放 HDC、`hDevMode`、`hDevNames` 和页码缓冲。驱动可能阻塞，不在 UI 线程提交。[GDI 打印](https://learn.microsoft.com/en-us/windows/win32/printdocs/how-to--print-using-the-gdi-print-api) · [StartDocW](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-startdocw) · [跨线程使用 GDI](https://learn.microsoft.com/en-us/windows/win32/procthread/multiple-threads-and-gdi-objects) · [AbortDoc](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-abortdoc)
3. 从 `GetDeviceCaps` 读取 `HORZRES/VERTRES` 和 `LOGPIXELSX/Y`。将可打印宽高分别换算成 pt 后求统一缩放比例，再按各轴 DPI 转为设备像素并居中。默认打印 DC 以可打印区为基准。只有按物理纸张定位时才用 `PHYSICALOFFSETX/Y` 修正原点，避免重复扣边距。[设备参数](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-getdevicecaps)
4. 首选在 reader 侧增加受控的 Windows 绘制入口，内部用 `FPDF_RenderPage(hdc, …, FPDF_PRINTING)`。复用文档权限、生命周期与全局调用锁，避免引入第二套 PDFium 初始化。上游在部分透明或遮罩页面会分配整页位图，应先做像素预算。高分辨率或驱动不兼容时，按条带绘制，再用 `StretchDIBits` 送到同一页。切换路径应在该页开始绘制前决定，失败后不要在已部分绘制的页上叠印。[PDFium 头文件](https://pdfium.googlesource.com/pdfium/+/refs/heads/main/public/fpdfview.h) · [渲染实现](https://pdfium.googlesource.com/pdfium/+/refs/heads/main/fpdfsdk/fpdf_view.cpp) · [StretchDIBits](https://learn.microsoft.com/en-us/windows/win32/api/wingdi/nf-wingdi-stretchdibits)

现有 [reader 渲染实现](https://github.com/scoop-lang/scoop-pdf/blob/main/src/scoop.pdf.reader/native/reader.cpp)只提供屏幕位图路径，`renderTile` 可先验证内存和拼接。正式条带路径也要传递打印标志，验证批注与表单的打印可见性。用统一像素网格计算相邻条带的边界，只输出 `tile.source` 对应的核心区域。直接把 PDF 当作 RAW 发送，只有设备明确理解这种数据时才可行。[WritePrinter 对数据格式的要求](https://learn.microsoft.com/en-us/windows/win32/printdocs/writeprinter)

### Linux GNU

项目的 [GTK 4.18 基线](../windowing/DESIGN.md)已覆盖 4.14 引入的 `GtkPrintDialog`。传真实 `GtkWindow` 和 `GCancellable`，复用现有 `GMainContext`。先异步 `setup` 取得 `GtkPrintSetup`，读取纸张和页码设置，再以同一个 setup 调用 `print_file` 提交本地 `GFile`，避免第二次弹窗。等 `print_file_finish` 再释放文件，区分用户关闭和系统失败。[GTK 设置](https://docs.gtk.org/gtk4/method.PrintDialog.setup.html) · [文件提交](https://docs.gtk.org/gtk4/method.PrintDialog.print_file.html) · [完成与取消](https://docs.gtk.org/gtk4/method.PrintDialog.print_file_finish.html)

**选页必须核对实际输出。** GTK 4.18.6 本地路径把文件描述符交给 `GtkPrintJob`，portal 路径传文件描述符和 token。CUPS 后端会把选页信息放入 job，仅凭这些步骤无法证明文件已按范围裁剪。portal 的页码从 0 开始。对可重新生成的文档，若由应用负责选页，只生成选中页面并防止后端二次过滤。无法保证范围或格式时，应在提交前明确拒绝这组设置，不能悄悄提交整份文档。[GTK 4.18.6 源码](https://github.com/GNOME/gtk/blob/4.18.6/gtk/gtkprintdialog.c#L1262-L1280) · [CUPS 后端](https://github.com/GNOME/gtk/blob/4.18.6/modules/printbackends/gtkprintbackendcups.c#L6130-L6141) · [Print portal 协议](https://flatpak.github.io/xdg-desktop-portal/docs/doc-org.freedesktop.portal.Print.html)

`GtkPrintSetup` 公开纸张和设置，没有公开取得 `GtkPrinter` 的方法。不能假定可以从 setup 直接查询 `accepts_pdf`。在无法保证 PDF 支持或必须逐页绘制的环境，可从一开始就选 `GtkPrintOperation`，在 `draw-page` 中把请求的页面渲染到 Cairo。队列直打另用 libcups 探测格式和选项，独立于交互面板。[GtkPrintSetup](https://docs.gtk.org/gtk4/struct.PrintSetup.html) · [文件格式限制](https://docs.gtk.org/gtk4/method.PrintJob.set_source_fd.html) · [按页绘制](https://docs.gtk.org/gtk4/signal.PrintOperation.draw-page.html) · [CUPS 编程手册](https://openprinting.github.io/cups/libcups/cupspm.html)

## 移动端和浏览器

### iOS／iPadOS

在 [UIKit 场景](IOS-PORT.md)的主线程检查 `isPrintingAvailable` 和 `canPrintData`。用共享 `UIPrintInteractionController`，设置 `UIPrintInfo.jobName`，将整份多页 PDF 的 `NSData` 或文件 URL 设为单个 `printingItem`。同一时刻只让一个任务使用该控制器。iPhone 用 `present`，iPad 从当前场景的内容视图与触发按钮矩形弹出，避免取其他场景的窗口。检查展示返回值，再按完成回调的 `completed` 和 `error` 区分成功、取消、错误。[UIKit 打印控制器](https://developer.apple.com/documentation/uikit/uiprintinteractioncontroller) · [单份文档](https://developer.apple.com/documentation/uikit/uiprintinteractioncontroller/printingitem) · [完成回调](https://developer.apple.com/documentation/uikit/uiprintinteractioncontroller/completionhandler)

若要求选纸后重排，可单独接入 `UIPrintPageRenderer`，按 `paperRect` 和 `printableRect` 排版。对已明确选择的 `UIPrinter`，可以另提供定向打印。[页面渲染器](https://developer.apple.com/documentation/uikit/uiprintpagerenderer) · [定向打印](https://developer.apple.com/documentation/uikit/uiprintinteractioncontroller/print%28to%3Acompletionhandler%3A%29)

### HarmonyOS

由[现有 ArkTS 宿主](../harmonyos/UI-IMPLEMENTATION.md)提供当前 `UIAbilityContext`，经 NAPI 桥接任务与结果。检查 `SystemCapability.Print.PrintFramework`，在 HAP 的 `module.json5` 声明 `ohos.permission.PRINT`。将 PDF 写入应用沙箱并关闭写入端，用 `fileUri.getUriFromPath` 取得 URI，通过 `@kit.BasicServicesKit` 的 `print.print([uri], context)` 打开系统预览。API 26 已弃用省略上下文的文件接口。[华为打印 API](https://developer.huawei.com/consumer/cn/doc/harmonyos-references/js-apis-print/) · [权限声明](https://developer.huawei.com/consumer/cn/doc/HarmonyOS-Guides/permissions-for-all/)

Promise 返回 `PrintTask` 后监听 `block`、`succeed`、`fail`、`cancel`。阻塞是中间状态。不要在刚取得任务时删除 PDF。待系统不再读取时解绑监听和清理文件，宿主销毁后隔离迟到回调。已有自定义预览且需要直接指定设备的应用，可另用原生打印服务。[OpenHarmony 类型声明](https://github.com/openharmony/interface_sdk-js/blob/master/api/%40ohos.print.d.ts) · [原生打印服务](https://developer.huawei.com/consumer/cn/doc/HarmonyOS-guides/native-print-file/)

### Web／Wasm GC

[浏览器宿主](../wasm/web-ui/DESIGN.md)只有一张应用画布。提供两条清晰的用户路径。

- 已有 PDF 时，生成 `application/pdf` 的 Blob，提供“打开 PDF 打印”和“下载 PDF”。在查看器中由用户执行打印。可用 `navigator.pdfViewerEnabled` 提示查看能力。等引用结束后释放 Blob URL。[HTML 的 PDF 查看能力](https://html.spec.whatwg.org/multipage/system-state.html#pdf-viewing-support) · [Blob URL](https://www.w3.org/TR/FileAPI/#dfn-revokeObjectURL)
- 需要从应用直接打开打印面板时，准备独立的同源 HTML 打印视图，一页一个块，按需放入可选择的文字和高分辨率页面内容。用 `@media print` 隐藏工具栏、`@page` 设置纸张与边距、相邻页面间用 `break-before: page`。等字体与图像就绪后对该文档调用 `window.print()`。受限 iframe 可能连打印事件都收不到。`afterprint` 仅用于恢复界面，无法判断是打印还是取消。[HTML 打印流程](https://html.spec.whatwg.org/multipage/timers-and-user-prompts.html#printing) · [CSS 分页媒体](https://www.w3.org/TR/css-page-3/) · [分页属性](https://www.w3.org/TR/css-break-3/#break-between)

### Android

前台 Activity 调用 `PrintManager.print`。`PrintDocumentAdapter.onLayout` 返回固定版式 PDF 的页数，`onWrite` 在后台写入完整快照，响应 `CancellationSignal`，关闭目标描述符后报告一次结果。适配器报告实际写入的 `ALL_PAGES`，由系统在这些页面中应用用户选择的页码。[Android 打印框架](https://developer.android.com/reference/android/print/PrintManager) · [写入回调](https://developer.android.com/reference/android/print/PrintDocumentAdapter.WriteResultCallback) · [AOSP 页码映射](https://android.googlesource.com/platform/frameworks/base/+/refs/heads/main/packages/PrintSpooler/src/com/android/printspooler/util/PageRangeUtils.java)

## 本次验证与下一步

在 macOS 27.3 ARM64、Scoop 0.1.10 上用临时程序验证。Scoop 包从 registry 取得，没有提交实体打印任务。

| 检查 | 结果与边界 |
| --- | --- |
| 生成与回读 | 用 writer 0.1.2、graphics 0.1.9 和 graphics.text 0.1.7 生成 300 × 180 和 350 × 180 pt 两页，使用[测试字体](../../src/scoop.graphics.text/tests/data)和双页测试的内容。通过[仓库 PDFKit 检查](../../.github/scripts/check_text_output.swift)，覆盖中文、组合字符、尺寸、路径和图片。 |
| macOS 系统打印到文件 | 用 `NSPrintSaveJob` 和明确的临时目标分别输出全部页和仅第 2 页，得到 2 页和 1 页。按位置和旋转对齐后，中文、黑方块和红图的像素检查通过。第 1 页的“是”在输出中变成路径，PDFKit 提取到的文本缺这个字。该样例的视觉输出和可提取文字应分开验收。未测试交互面板和物理队列。 |
| Windows 静态库 | 校验 reader 0.1.1 的 MSVC UCRT、LLVM MinGW MSVCRT 和 UCRT 三份[目标归档](https://registry.scoop-lang.org/packages/scoop/scoop.pdf.reader.json)摘要。用 `llvm-nm --defined-only --extern-only` 在三份库均找到 `FPDF_RenderPage`。仅确认符号存在，未在 Windows 链接或运行。 |
| 条带内存 | 在 macOS 用 writer 生成 A4，reader 回读为 595 × 842 pt。以 `600 / 72` 像素每 pt 输出得到 4959 × 7017 像素，BGRA8 整页约 132.7 MiB，实际触发 [reader 默认限额](https://github.com/scoop-lang/scoop-pdf/blob/main/src/scoop.pdf.reader/src/models.scoop)的 `LimitExceeded`。按 256 行、外扩 2 像素调用 `renderTile`，28 条覆盖全页，最大单条像素缓冲 5,157,360 字节，约 4.9 MiB。只量了输出缓冲，未测进程或驱动峰值。 |
| iOS／iPadOS | 以 iOS 17 为部署下限，Objective-C 的 PDF 预检、iPhone 和 iPad 展示入口通过设备和模拟器 SDK 的 `clang -fsyntax-only` 检查。未实际弹窗或连接 AirPrint。 |
| Web | Chrome 159 无头模式将独立 HTML 输出为两页 A4。PDFKit 核对了每页文字和 Canvas 色块，工具栏未输出。仅验证 CSS 分页，未验证 Wasm 桥、查看器、交互面板或其他浏览器。 |
| Linux／鸿蒙 | 仅核对平台接口、GTK 源码和现有宿主，未运行设备测试。 |

### 从调研进入实施

按[实施计划](../printing/PLAN.md)先验证无窗口直打和无设备预览，再验收自定义面板与各平台系统面板。重点检查 Windows 绘制内存、Linux 选页的实际输出、移动端场景和文件寿命，以及 Web 移交后的结果表达。标签原尺寸、热敏小票及切纸指令需要独立的设备验证。
