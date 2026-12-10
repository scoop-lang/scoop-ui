# scoop.desktop

Taskbar／Dock 与系统桌面通知库。应用显式取得原生桌面资源，分别发布应用状态、窗口状态和通知；该 Cone 不依赖自绘 UI 或 Skia。

## 主要 API

| 需求 | 入口 |
| --- | --- |
| 应用资源 | `ActiveApplication.openDesktop`、`DesktopApplication` |
| 窗口状态 | `attachWindow`、图标、overlay、`DesktopProgress` |
| Shell 入口 | Dock 菜单、Windows Jump List tasks |
| 系统通知 | `scoop.desktop.notification`、`prepareNotifications`、通知中心 |
| 能力和结果 | `capabilities`、`RequestStatus` |

## 依赖与入门

在应用的 `Cone.toml` 中声明直接使用的库：

```toml
[dependencies]
"scoop:scoop.window" = "0.1.0"
"scoop:scoop.desktop" = "0.1.0"
```

以下片段使用公开 API：

```scoop
import scoop.desktop.*
import scoop.window.*

fun inspectDesktop(application: ActiveApplication, window: Window) {
    application
        .openDesktop()
        .use { desktop ->
            val applicationCapabilities = desktop.capabilities()
            desktop
                .attachWindow(window)
                .use { binding -> val windowCapabilities = binding.capabilities() }
        }
}
```

## 使用约定

所有操作和关闭都在应用 owner 线程进行。先查询 capabilities，缺失能力返回 Unsupported；Applied／Requested 表示原生 API 接受或正在等待 Shell 条件，不承诺系统当前正在展示。

macOS 提供应用图标、Dock 文字角标与菜单；Windows 提供窗口图标、overlay、任务栏进度与 Jump List；Linux 的窗口图标和安装期 desktop actions 按协议能力提供。绑定关闭不关闭业务窗口。

通知启动信息在创建 Application 前准备，之后接管通知中心。应用标识应与发行配置一致。系统授权、部署和通知服务决定可用性；关闭本地回调不自动撤回 OS 通知。发送放在明确业务动作中。

## 示例与参考

- [系统通知示例](examples/notifications/README.md)
- [Taskbar 与 Dock 规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-DESKTOP-SPEC.md)
- [系统通知规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-DESKTOP-NOTIFICATION-SPEC.md)
- [声明式桌面适配](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.component.desktop/README.md)
