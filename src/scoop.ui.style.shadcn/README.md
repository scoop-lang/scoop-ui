# scoop.ui.style.shadcn

shadcn 风格的完整自绘主题，提供明暗模式、中性色表面、语义变体和清晰的边框／焦点。与其他主题共用 ShapeTheme 绘图协议，可用于所有配套 GUI 目标。

## 外观

![当前主题的按钮与状态示例](docs/images/theme-shadcn.png)

截图来自组件 Gallery；风格通过同一个 ThemeSource 切换。

## 主要 API

| 需求 | 入口 |
| --- | --- |
| 创建主题 | `shadcnTheme`、`ThemeMode.Light`／`Dark` |
| 独立配色 | `palette: ThemePalette?` |
| 配置或复制 | 主题工厂 configure、`theme.copy` |
| 发布变化 | `ThemeSource.current` |

## 依赖与入门

在应用的 `Cone.toml` 中声明直接使用的库：

```toml
[dependencies]
"scoop:scoop.ui.style" = "0.1.0"
"scoop:scoop.ui.style.shadcn" = "0.1.0"
```

以下片段使用公开 API：

```scoop
import scoop.ui.style.*
import scoop.ui.style.shadcn.shadcnTheme

fun main() {
    val source = ThemeSource(shadcnTheme())
    source.current.value = shadcnTheme(ThemeMode.Dark)
}
```

## 使用约定

按钮、表单、卡片和弹层采用一致的中性色层级，Default／Outline／Secondary／Ghost／Destructive 等语义变体由控件选择，主题提供相应颜色和几何。

主题是不可变的完整描述，不持有需要应用关闭的 native 状态。切换 ThemeSource 保留组件、文字草稿与焦点身份，实际使用者按新几何重新布局。

显式 palette 改变语义配色并保留风格的字体、形状和动效；configure 最后覆盖。系统配色、明暗、RTL 和根交互偏好沿公共 Theme 合同组合。

## 示例与参考

- [公共主题层](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.style/README.md)
- [主题规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-UI-THEME-SPEC.md)
- [可运行 Gallery](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.component/examples/shadcn/README.md)
