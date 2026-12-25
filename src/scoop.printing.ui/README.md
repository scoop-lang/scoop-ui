# scoop.printing.ui

在 Scoop UI 中挂载 PDF 预览、编辑打印设置并观察本应用的打印任务。CLI 与后台任务只需 `scoop.printing`。

在已有 Scoop UI 工程的 `Cone.toml` 中声明直接导入的打印库。两者共用同一份 PDF reader。

```toml
[dependencies]
"scoop:scoop.printing" = "0.1.1"
"scoop:scoop.printing.ui" = "0.1.1"
```

macOS、Windows 和 Linux 支持原生打印面板和自定义直打。Linux 编译时需要 GTK 4.18 及以上和 CUPS 开发包。Android 使用 Activity 的 PrintManager，iOS 使用 UIKit，Web 由浏览器接管，鸿蒙系统面板需宿主注册打印桥。各平台的实际测试范围见[验证记录](../../docs/printing/VALIDATION.md)。

## 桌面示例

在仓库根目录运行 [preview](examples/preview/src/main.scoop)。默认只打开 PDF，不查找打印机。附加 `--panel` 显示设置，附加 `--dialog` 仅显示系统面板按钮。只有用户点击才开始打印交互。

```sh
scoop run src/scoop.printing.ui --example preview --release -- document.pdf
scoop run src/scoop.printing.ui --example preview --release -- document.pdf --panel
scoop run src/scoop.printing.ui --example preview --release -- document.pdf --dialog
```

## 嵌入预览

由应用调用 `openPrintService()` 创建服务，并在应用退出后关闭。将服务与 `PrintSource` 传给组件。在原生窗口线程上等待服务结束会阻塞交互。Web 通过 `ApplicationProxy.post` 为 `loadScheduled` 提供调度。

```scoop
import scoop.printing.*
import scoop.printing.ui.*
import scoop.ui.*

private class Preview(
    service: PrintService,
    private val source: PrintSource,
    scope: ComponentScope
) : Component(scope) {
    private val controller = scope.printController(service)

    public override fun onMount() {
        controller.load(source)
    }

    public override fun render(): View = printPreview(controller)
}
```

已有 `PrintDocument` 时用 `controller.useDocument(document)`。如需自定义设置，把 `printPreview` 换成 `printPanel`，或在侧栏单独挂载 `printSettings(controller)`。页面缩放、查看旋转和连续滚动仅影响原稿预览。已知纸型与可打印区时可切换“查看纸张”。纸张几何来自预检计划，颜色、纸张输送和驱动端缩放仍由设备决定。

## 选择一条提交路径

- **系统面板** 使用 `controller.openSystemDialog()`，或在用户命令中直接调用 `app.showPrintDialog(window, document, PrintDialogOptions("报告"))`。后者不依赖控件或设备枚举。用 `session.observe` 订阅一次结果。即使会话已结束，订阅也会收到该结果。关闭订阅只停止通知。自定义面板草稿不会自动带入系统面板。
- **应用直打** 先看 `controller.capabilities.directSubmit`。显式调用 `refreshPrinters()` 后按 `PrinterId` 选择设备。用 `updateDraft` 更新草稿，`prepare()` 检查设置。用户确认且 `state.canSubmit` 为真时调用 `submitPrepared()`。它返回 `PrintOperation<PrintReceipt>?`，没有有效计划或已有交互时返回 `None`。每次提交都要重新检查并确认。
- **仅预览** 可在没有打印设备和系统面板的环境使用。文档权限不允许打印，或后端不能保证受限打印质量时，预览仍可用。

手动管理重排的宿主可读取 `state.plan` 与 `plan.placement(index)`，然后调用 `controller.reflow(plan, replacement)`，其中 `replacement` 是生成并加载新文档的 `PrintOperation<PrintDocument>`。返回 `false` 时由宿主处理未接管的操作。成功重排后必须再次预检。

## 跟踪作业

应用可创建 `PrintJobsModel(service, app.proxy())`，在同一应用的多个窗口调用 `scope.printController(service, Some(jobs))`。挂载 `printJobs(jobs)` 查看已登记的记录，或用 `printProgress(record)` 查看单项。可以显式启用 `autoRefresh = true`，此时窗口不可见或被遮挡会暂停查询。

用户可取消本地提交或请求队列撤销已接受的任务。卸载控制器不会撤回已接受的任务。队列记录消失、系统面板结束、浏览器接管和撤销请求被接受都不能证明实际出纸。若返回 `Indeterminate`，请先核查系统队列，避免重复打印。

## 宿主要求

当 `PrintPolicy.allowExternal = false` 时，macOS、iOS、Android、鸿蒙和 Web 禁用会导出或转发 PDF 原稿的系统入口。`state.panelAllowed` 同时反映打印权限和该平台的移交限制。Windows 仍可向设备输出，拒绝文件端口。Linux 保留内存绘制，禁用外部预览。应用直打以核心预检结果为准。

- **Web** 需要绑定到当前应用的 Canvas、可用的 Blob URL 和用户手势。“打开 PDF 打印”把完整原稿交给浏览器的 PDF 阅读器。弹窗受阻或缺少内建阅读器时，在当前页面提供打开、下载和返回入口。“下载 PDF”仅触发浏览器下载。支持独立分页的浏览器还提供“打印此文档”。三个入口都要求允许外传和高质量打印。
- **鸿蒙** 由应用显式为每个场景注册打印桥。见 [UIAbility 接入示例](examples/hmos/README.md)。离开场景时关闭 ArkTS 与 Scoop 两端的登记。
- **iPad** 可用 `PrintDialogOptions.anchor` 指定窗口内容坐标中的弹出框锚点。

### Android

使用 API 30 及以上的 ARM64 目标和 `scoop.window` 0.1.8。把发布包中的 [ScoopPrint.java](native/android/java/ScoopPrint.java) 与 `scoop.window/native/android/java` 下的源码一起交给 Java 编译器。若应用启用代码收缩，请保留 JNI 使用的 `org.scooplang.printing.ScoopPrint` 类名、构造器及公开方法和 `ScoopView` 类名。

在 [场景的 invoke 方法](../../examples/android/src/app.scoop) 中，JNI 输入只在当前调用内有效。绑定和关闭均在 Activity 主线程进行。

1. 操作 1 经 `AndroidApplication.dispatch` 成功绑定视图后调用 `window.bindAndroidPrinting(input)`，保存返回的 `AndroidPrintBinding`。
2. 将操作 16 直接交给 `binding.dispatch(input)`。其他窗口操作仍走原来的分发路径。
3. 操作 9 解绑前以及场景异常关闭时调用 `binding.close()`。面板导致 Activity 暂停或 Surface 销毁时仍保留登记。

用户点击后调用 `controller.openSystemDialog()`。打印服务收到完整 PDF，由用户在系统面板中选页。预览页码和自定义设置不会进入系统。没有系统打印功能或宿主未登记时仍可使用应用内预览。Android 无应用直打入口。请求取消不会强制关闭系统面板，仍在预览时请用系统返回键。保存文件或退出面板后，若系统没有可确认的任务状态，会话返回 `Indeterminate`。请先检查保存目标或打印队列，再决定是否重试。参见[可运行示例](../../examples/android/README.md)。

## 浏览器独立打印页

“打印此文档”打开同源窗口，以 144 dpi 渲染完整原稿。每页按原始物理尺寸排版，包括文件内的旋转。全部页面就绪后，用户在新窗口中再次点击“打印此文档”才会调出浏览器打印界面。原稿预览的缩放、页码草稿和应用 Canvas 都不参与输出。浏览器和驱动仍可能调整纸型、边距或缩放。需要保留矢量内容时可选“打开 PDF 打印”。

自定义按钮在 Web 目标上直接从用户手势调用 `controller.printBrowserDocument()`。没有文档或已有交互时返回 `None`，否则可订阅返回的 `PrintSession`。准备期间允许取消。调用浏览器后结果为 `HandedOff`，用户可直接返回。是否触发 `afterprint` 都不能证明已提交。

独立页的输入上限为 32 MiB、64 页和合计 2400 万像素。单页每边至少 1 pt，光栅每边至多 8192 像素、整页至多 800 万像素。更严格的读取策略仍然生效。超限时保留打开 PDF 和下载入口，不截断输出。见[浏览器示例和验证步骤](examples/web/README.md)。

## 验证

```sh
scoop test src/scoop.printing.ui --release
scoop test src/scoop.printing.ui --test-cone preview --release
SCOOP_PRINT_PREVIEW_WINDOW=1 scoop test src/scoop.printing.ui --test-cone preview --release
scoop test src/scoop.printing.ui --target wasm32-unknown-wasmgc --release
```

窗口测试会自行关闭，不创建打印作业。安装 Node、Emscripten 和 Playwright 浏览器后，执行 `node src/scoop.printing.ui/tests-web/browser.mjs` 验证浏览器移交、独立分页与资源清理。本机使用已安装的 Chrome 时可设置 `CHROMIUM_CHANNEL=chrome`。浏览器测试只使用本地临时页面，拦截下载和实际打印对话框。

另见[交互规范](../../docs/specs/SCOOP-PRINTING-UI-SPEC.md)和[分平台设计](../../docs/printing/UI-DESIGN.md)。
