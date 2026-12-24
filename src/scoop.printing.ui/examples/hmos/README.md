# 将打印桥接到鸿蒙 UIAbility

示例适配仓库中 [Harmony 窗口宿主](../../../scoop.ui.component/examples/shadcn/hmos)的单场景调用约定。请用 `ui` 线程上当前窗口对应的 `napi_env` 和该 Ability 的 `common.UIAbilityContext`。桌面打印 API 和 ArkUI 的 `ArkUI_ContextHandle` 均不参与这里的打印。

## 接入

1. 在应用 `module.json5` 的 `module.requestPermissions` 数组增加 `{"name":"ohos.permission.PRINT"}`。用支持系统打印的 SDK 和设备，API 11 起提供带上下文的 `print.print(files, context)`。
2. 将 [PrintBridge.ets](PrintBridge.ets) 放进应用的 `ets` 目录。将 [PrintHost.h](PrintHost.h) 放进宿主的 C++ 代码，在定义 `send` 和 `undefined` 后引入它。NAPI 模块初始化时执行 `if (installPrintHandlers(env, object) != napi_ok) return nullptr;`。宿主必须同步转发事件，每个场景拥有独立的 `send` 目标。不能在异步回调中保存借入的 NAPI 参数。
3. 在 `libscoop_bridge` 的类型声明中加入下列函数。

```ts
export const registerPrinter: (send: (token: number, bytes?: ArrayBuffer) => void) => void;
export const reportPrinter: (token: number, status: number) => void;
export const unregisterPrinter: () => void;
```

4. 将 [PrintScene.scoop](PrintScene.scoop) 加入宿主 Scoop 源集，添加 `scoop:scoop.printing.ui` 和 `scoop:scoop.window` 依赖。在 `SceneState` 保存 `private val printing = PrintScene()`。在原有的 `@Unsafe` 消息分发函数中将操作 8、9、10 传给 `printing.receive(window, operation, input)`，并在 unbind、close 或销毁当前窗口之前调用 `printing.close()`。事件 8 只在当前窗口连接完成后处理。
5. 在 XComponent 所在的页面导入 `PrintBridge`、`common` 和 `bridge`。每次场景连接并取得窗口后调用 `attachPrinter`。在页面退出、组件销毁和 Ability 销毁时先调用 `detachPrinter`，再调用窗口桥的 `unbind` 或 `close`。同一场景不需重复登记。

```ts
private printer?: PrintBridge;

private attachPrinter(): void {
  this.detachPrinter();
  const context = this.getUIContext().getHostContext() as common.UIAbilityContext;
  const printer = new PrintBridge(context, (token: number, code: number) => {
    bridge.reportPrinter(token, code);
  });
  bridge.registerPrinter(printer.dispatch);
  this.printer = printer;
}

private detachPrinter(): void {
  if (!this.printer) { return; }
  this.printer.close();
  this.printer = undefined;
  bridge.unregisterPrinter();
}
```

6. 将按钮事件连接到 `scope.application.showPrintDialog(scope.nativeWindow, document)`，或者使用 `printPanel(controller)`。挂载页面本身不会发起打印。

## 文件、结果和取消

桥先完整写入应用私有目录并关闭文件，再通过 `fileUri.getUriFromPath` 交给系统。任务创建成功时仍然保留源文件。阻塞通知仅设置 `binding.blocked`，最终成功、失败、取消事件负责解除监听并删除文件。初始化失败和移交前取消也清理文件。

宿主取消请求在准备阶段可阻止调用系统。移交之后仍由用户在系统界面中操作。窗口断开后停止向旧场景发送消息，并保留清理当前系统任务所需的回调。无法判断系统是否已读取时保留文件并报告不确定结果。应用重启后需要先确认对应任务结束，再清理属于本应用的这些文件。示例没有定时或批量删除流程。

设置 `OHOS_SDK` 指向 SDK 的 `openharmony` 目录，执行 `node examples/hmos/test-bridge.cjs` 模拟部分写入、取消、无权限、能力缺失、事件注册失败、阻塞恢复和断开后清理。验证不连接设备。
