# scoop.ui.style.macos

macOS Sequoia 15 Aqua／Dark Aqua 风格的自绘主题。轮廓和尺寸使用固定视觉基准，系统配色可单独读取并传入；该主题也可在其他 GUI 平台使用。

## 外观

![当前主题的按钮与状态示例](docs/images/theme-macos.png)

截图来自组件 Gallery；风格通过同一个 ThemeSource 切换。

## 主要 API

| 需求 | 入口 |
| --- | --- |
| 创建主题 | `macosTheme`、`ThemeMode.Light`／`Dark` |
| 独立配色 | `palette: ThemePalette?` |
| 配置或复制 | 主题工厂 configure、`theme.copy` |
| 发布变化 | `ThemeSource.current` |

## 依赖与入门

在应用的 `Cone.toml` 中声明直接使用的库：

```toml
[dependencies]
"scoop:scoop.ui.style" = "0.1.0"
"scoop:scoop.ui.style.macos" = "0.1.0"
```

以下片段使用公开 API：

```scoop
import scoop.ui.style.*
import scoop.ui.style.macos.macosTheme

fun main() {
    val source = ThemeSource(macosTheme())
    source.current.value = macosTheme(ThemeMode.Dark)
}
```

## 使用约定

普通操作面紧凑，按钮带轻微投影，焦点环贴合外缘，滚动条为中性圆头滑块。在 macOS 主线程调用 macosSystemPalette(mode) 可取得当前系统语义色和强调色，应用自行观察变化并发布新的 ThemeSource。

主题是不可变的完整描述，不持有需要应用关闭的 native 状态。切换 ThemeSource 保留组件、文字草稿与焦点身份，实际使用者按新几何重新布局。

显式 palette 改变语义配色并保留风格的字体、形状和动效；configure 最后覆盖。系统配色、明暗、RTL 和根交互偏好沿公共 Theme 合同组合。

## 示例与参考

- [公共主题层](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.style/README.md)
- [主题规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-UI-THEME-SPEC.md)
- [可运行 Gallery](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.component/examples/shadcn/README.md)
