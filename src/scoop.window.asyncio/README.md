# scoop.window.asyncio

窗口与异步 I/O 的桥接库，将应用事件回调和结构化协程接在同一个 owner 线程上。适合窗口内的网络、定时、文件任务和移动端场景生命周期。

## 主要 API

| 需求 | 入口 |
| --- | --- |
| 桌面主循环 | `Application.runWithAsyncio` |
| 应用任务 | `currentApplicationScope` |
| iOS 场景 | `attachUIKitScene` |
| Android 主线程 | `attachAndroidWindow`、`AndroidEventLoopHost` |
| HMOS 宿主 | `attachHarmonyWindow`、`HarmonyEventLoopHost` |

## 依赖与入门

在应用的 `Cone.toml` 中声明直接使用的库：

```toml
[dependencies]
"scoop:scoop.window" = "0.1.7"
"scoop:scoop.window.asyncio" = "0.1.1"
```

以下片段使用公开 API：

```scoop
import scoop.window.*
import scoop.window.asyncio.runWithAsyncio

fun runApplication(handler: ApplicationHandler) {
    Application().runWithAsyncio(handler)
}
```

## 使用约定

业务回调中通过 currentApplicationScope 启动任务，真正挂起后的恢复回到所属 executor。后台线程仍通过 ApplicationProxy.post 进入 owner，仅捕获 scope 不会补充调用线程缺少的 Context。

iOS 主线程使用 attachUIKitScene，并在场景断开时关闭连接。HMOS 使用 NAPI 主线程的 uv_loop_t，异步接入窗口及 XComponent 生命周期；宿主在完成回调前保留实际原生对象并继续运行事件循环。

前后台或 Surface 重建保留业务窗口与任务状态，真正断开才取消和收尾。关闭完成等待 Window.Destroyed、子任务、I/O 与宿主 watch 的实际结束。

## 示例与参考

- [窗口标题与应用任务示例](examples/README.md)
- [异步 I/O 规范](https://github.com/scoop-lang/scoop-base-cones/blob/main/docs/specs/SCOOP-ASYNCIO-SPEC.md)
- [Android Gallery](../scoop.ui.component/examples/shadcn/android/README.md)
- [HMOS 宿主用例](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/tests/hmos-native-app/asyncio/README.md)
- [窗口库](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.window/README.md)
