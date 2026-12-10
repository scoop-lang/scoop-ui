# scoop.ui.component.tray

声明式原生托盘组件库，提供应用级的 nativeTrayIcon 附属项。它复用 UiHost 的应用挂载、Props、State、key 和错误边界，无需为托盘创建业务窗口或 Surface。

## 主要 API

| 需求 | 入口 |
| --- | --- |
| 声明图标 | `nativeTrayIcon`、托盘配置 |
| 菜单描述 | `NativeMenuContent`、`nativeMenu` |
| 观察和操作 | `NativeTrayHandle`、availability、菜单状态 |
| 挂载 | `UiHost.attachApplication`、`ApplicationComponent` |

## 依赖与入门

在应用的 `Cone.toml` 中声明直接使用的库：

```toml
[dependencies]
"scoop:scoop.tray" = "0.1.0"
"scoop:scoop.window" = "0.1.0"
"scoop:scoop.ui" = "0.1.0"
"scoop:scoop.ui.component.tray" = "0.1.0"
```

以下片段使用公开 API：

```scoop
import scoop.window.DesktopImage
import scoop.ui.*
import scoop.ui.component.tray.*

fun trayContent(image: DesktopImage): ApplicationContent = ApplicationContent(
    [nativeTrayIcon(image, ViewKey.Text("status")) { tooltip = Some("Scoop desktop") }]
)
```

## 使用约定

在 ApplicationComponent.render 中返回应用附属描述，同 key 更新保留原生身份。图片、提示和菜单按变化发布，menu = None 请求关闭旧菜单，实际解绑后才应用最新内容。

NativeTrayHandle.icon 借用当前 TrayIcon，可以查询能力、锚点和位置；调用者不关闭它，也不替换组件拥有的图片和菜单。requestMenu 只在支持程序化菜单的后端可用，Linux SNI 由宿主展示菜单。

卸载先退订、取消 tracking，再关闭图标和菜单。激活保留真实 TrayAnchor，Wayland 位置和 Linux 服务可用性继续按底层合同报告。

## 示例与参考

- [原生桌面示例](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.component/examples/native-desktop/README.md)
- [托盘组件规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-UI-TRAY-SPEC.md)
- [原生托盘库](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.tray/README.md)
