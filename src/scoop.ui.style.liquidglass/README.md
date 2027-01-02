# scoop.ui.style.liquidglass

Liquid Glass 风格的完整自绘主题，提供按用途配置的模糊、折射、染色与边缘高光。操作、导航与浮动层采用玻璃，正文和输入保留稳定底色。

0.2.1 将默认和小号 Switch 的滑块改为直径 20 和 16 的圆形。轨道尺寸保持不变，滑块到轨道边缘的间距均为 2 个逻辑单位。

## 外观

![当前主题的按钮与状态示例](docs/images/theme-liquid-glass.png)

![浅色和深色主题下默认、小号、校验失败及禁用的 Switch](docs/images/switch-liquid-glass.png)

截图来自组件 Gallery，使用同一个 `ThemeSource` 切换外观。

## 主要 API

| 需求 | 入口 |
| --- | --- |
| 创建主题 | `liquidGlassTheme`、`ThemeMode.Light`／`Dark` |
| 独立配色 | `palette: ThemePalette?` |
| 配置或复制 | 主题工厂 configure、`theme.copy` |
| 发布变化 | `ThemeSource.current` |

## 依赖与入门

在应用的 `Cone.toml` 中声明直接使用的库：

```toml
[dependencies]
"scoop:scoop.ui.style" = "0.2.0"
"scoop:scoop.ui.style.liquidglass" = "0.2.1"
```

以下片段使用公开 API：

```scoop
import scoop.ui.style.*
import scoop.ui.style.liquidglass.liquidGlassTheme

fun main() {
    val source = ThemeSource(liquidGlassTheme())
    source.current.value = liquidGlassTheme(ThemeMode.Dark)
}
```

## 使用约定

tokens.glassSurfaces 为 Control、Navigation、Toolbar、Popover、Dialog 和 Notification 等用途保存材质。局部 glass(None) 清除材质；提高对比度与减少透明度改用实体底色，减少动态停止过渡。Link 和静止 Ghost 保留其语义外观。

主题是不可变的完整描述，不持有需要应用关闭的 native 状态。切换 ThemeSource 保留组件、文字草稿与焦点身份，实际使用者按新几何重新布局。

显式 palette 改变语义配色并保留风格的字体、形状和动效；configure 最后覆盖。系统配色、明暗、RTL 和根交互偏好沿公共 Theme 合同组合。

## 示例与参考

- [公共主题层](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.style/README.md)
- [主题规范](../../docs/specs/SCOOP-UI-THEME-SPEC.md)
- [可运行 Gallery](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.component/examples/shadcn/README.md)
