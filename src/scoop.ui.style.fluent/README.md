# scoop.ui.style.fluent

WinUI 3／Fluent 风格的自绘主题，提供平面控件、强调色选择、输入焦点底线和分层浮动表面。名称表示视觉风格，不要求运行在 Windows。

## 外观

![当前主题的按钮与状态示例](docs/images/theme-fluent.png)

截图来自组件 Gallery；风格通过同一个 ThemeSource 切换。

## 主要 API

| 需求 | 入口 |
| --- | --- |
| 创建主题 | `fluentTheme`、`ThemeMode.Light`／`Dark` |
| 独立配色 | `palette: ThemePalette?` |
| 配置或复制 | 主题工厂 configure、`theme.copy` |
| 发布变化 | `ThemeSource.current` |

## 依赖与入门

在应用的 `Cone.toml` 中声明直接使用的库：

```toml
[dependencies]
"scoop:scoop.ui.style" = "0.1.0"
"scoop:scoop.ui.style.fluent" = "0.1.0"
```

以下片段使用公开 API：

```scoop
import scoop.ui.style.*
import scoop.ui.style.fluent.fluentTheme

fun main() {
    val source = ThemeSource(fluentTheme())
    source.current.value = fluentTheme(ThemeMode.Dark)
}
```

## 使用约定

复选框与单选标记使用强调色，Switch、Slider 和集合选择保留各自状态几何。输入聚焦显示强调底线，DocumentTabs 与 ColorPicker 采用独立的语义状态色；字体通过 Segoe UI 家族与通用回退选择。

主题是不可变的完整描述，不持有需要应用关闭的 native 状态。切换 ThemeSource 保留组件、文字草稿与焦点身份，实际使用者按新几何重新布局。

显式 palette 改变语义配色并保留风格的字体、形状和动效；configure 最后覆盖。系统配色、明暗、RTL 和根交互偏好沿公共 Theme 合同组合。

## 示例与参考

- [公共主题层](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.style/README.md)
- [主题规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-UI-THEME-SPEC.md)
- [可运行 Gallery](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.component/examples/shadcn/README.md)
