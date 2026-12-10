# scoop.ui.component.desktop

声明式桌面适配库，把 `scoop.desktop` 接到 UiHost 的应用挂载与组件 scope。应用图标、Dock／Taskbar 状态与系统通知沿已有 State、key、错误边界和卸载流程更新。

## 主要 API

| 需求 | 入口 |
| --- | --- |
| 应用控制器 | `ApplicationScope.desktopController` |
| 应用和窗口状态 | `nativeDesktop`、`nativeDesktopWindow` |
| 通知控制器 | `notificationController`、settings／post／observe |
| SVG 图标转换 | `SvgAsset.toDesktopImage`、`SvgDocument.toDesktopImage` |

## 依赖与入门

在应用的 `Cone.toml` 中声明直接使用的库：

```toml
[dependencies]
"scoop:scoop.ui" = "0.1.0"
"scoop:scoop.ui.component.desktop" = "0.1.0"
```

以下片段使用公开 API：

```scoop
import scoop.ui.ApplicationScope
import scoop.ui.component.desktop.*

fun installDesktop(scope: ApplicationScope) {
    val controller = scope.desktopController()
}
```

## 使用约定

控制器由 ApplicationScope 关闭，公开 application 和 notifications 是借用对象。声明式条目在 ApplicationComponent.render 中返回，原生资源按挂载和更新处理，业务窗口由原 owner 负责。

通知启动信息来自创建 Application 前的 prepareNotifications。发送、授权和撤回在显式动作中执行，不能放进 render；scope 卸载关闭本地操作和订阅，不擅自撤回系统通知。

菜单沿 NativeMenuSnapshot／NativeMenuTree 更新，tracking 退休后再应用新描述。SVG 转换生成独立 CPU RGBA 表示，应创建后复用，不逐帧转码。平台缺失能力继续返回底层状态。

## 示例与参考

- [原生桌面综合示例](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.component/examples/native-desktop/README.md)
- [桌面适配规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-UI-DESKTOP-INTEGRATION-SPEC.md)
- [原生桌面库](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.desktop/README.md)
