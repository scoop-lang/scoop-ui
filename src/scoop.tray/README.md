# scoop.tray

原生托盘与状态栏图标库，复用 `scoop.window` 的应用、菜单和桌面坐标合同。应用可在没有业务窗口时保持托盘资源，并通过事件与原生菜单提供入口。

## 主要 API

| 需求 | 入口 |
| --- | --- |
| 创建图标 | `TrayIcon.create`、`TrayOptions` |
| 图片与提示 | 图像更新、`setTooltip` |
| 菜单与事件 | 原生 Menu、激活事件、菜单 session |
| 能力与定位 | `capabilities`、`geometry`、`TrayAnchor`、`placeWindow` |
| 生命周期 | availability、关闭与宿主恢复 |

## 依赖与入门

在应用的 `Cone.toml` 中声明直接使用的库：

```toml
[dependencies]
"scoop:scoop.window" = "0.1.0"
"scoop:scoop.tray" = "0.1.0"
```

以下片段使用公开 API：

```scoop
import scoop.tray.*
import scoop.window.ActiveApplication

fun createTray(application: ActiveApplication, options: TrayOptions): TrayIcon = TrayIcon
    .create(application, options)
```

## 使用约定

创建和操作在 Application owner 上进行，返回的 TrayIcon 由应用关闭。图像与菜单使用明确的拥有或借用合同，实际 tracking 结束后才替换相应资源。

macOS／Windows 可查询当前图标矩形，暂时不可定位时为 None；Linux 的 geometry 为 Unsupported。PointHint 是宿主提示，邻近窗口定位需要显式允许降级。

Linux GNU 使用 StatusNotifierItem 与 DBusMenu，需要桌面会话服务和 libdbusmenu-glib。服务不可用时保留当前内容，恢复后重新注册。Wayland 的全局窗口位置仍由底层能力决定。

## 示例与参考

- [托盘规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-TRAY-SPEC.md)
- [声明式托盘组件](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.component.tray/README.md)
- [原生桌面示例](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.component/examples/native-desktop/README.md)
