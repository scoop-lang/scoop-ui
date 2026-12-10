# scoop.ui.style

公共主题与样式层，定义语义配色、字体、尺寸、几何、交互状态、焦点、动画和玻璃材质。控件和自绘内容通过同一 Theme 协议测量与绘制，具体风格由独立主题 Cone 提供。

## 主要 API

| 需求 | 入口 |
| --- | --- |
| 主题与整体更新 | `Theme`、`ShapeTheme`、`ThemeSource`、`ThemeTokens` |
| 交互样式 | `InteractionVisual`、`interactionStyles`、StateColors |
| 绘图部件 | surface、checkbox、radio、scrollbar 的 metrics／geometry／painter |
| 装饰与内容效果 | `Style`、`styled`、`StylePainter`、阴影、Blur、DropShadow、Glow |
| 材质 | `glassMaterial`、`GlassEffectContainer`、用途材质 |
| 解析与资源 | `ThemePainterCache`、根偏好和局部覆盖 |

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
    val dark = shadcnTheme(ThemeMode.Dark)
    source.current.value = dark
}
```

## 使用约定

Theme 是不可变描述，ThemeSource.current 是整体切换入口。风格与配色独立：工厂的 palette 参数决定语义色，几何、字体和动画仍由风格选择。嵌套配置保留未修改字段，完整赋值替换该字段。

样式优先级结合主题、控件配置和局部覆盖。focused 表示实际活动焦点，focusVisible 单独控制提示；根的高对比度、减少透明度、文字缩放和减少动态由公共解析处理。

styled 保留内容实例，装饰不隐式改变约束、尺寸或输入区域。逻辑边框与圆角随 RTL 解析，绘制和命中共享轮廓。有序效果按声明顺序合成，玻璃读取当前实际背景。

描述不需要关闭，native painter／滤镜由 scope 中的缓存管理。自绘 Element 通过 scope.resource 创建 StylePainter，更新时替换资源，卸载时收尾。

## 示例与参考

- [主题规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-UI-THEME-SPEC.md)
- [样式规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-UI-STYLE-SPEC.md)
- [组件与主题 Gallery](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.component/examples/shadcn/README.md)
- [shadcn 风格](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.style.shadcn/README.md)
- [macOS 风格](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.style.macos/README.md)
- [Material 风格](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.style.material/README.md)
- [Fluent 风格](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.style.fluent/README.md)
- [Liquid Glass 风格](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui.style.liquidglass/README.md)
