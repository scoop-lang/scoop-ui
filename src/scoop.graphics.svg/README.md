# scoop.graphics.svg

静态 SVG 图形库，提供不可变源码资产和可绘制的 SVG 文档。适合图标与静态矢量图，使用配套 Skia SVG DOM，在普通 Canvas 或 RasterSurface 中绘制。

## 主要 API

| 需求 | 入口 |
| --- | --- |
| 源码资产 | `SvgAsset` |
| 解析与资源 | `SvgDocument.parse`、`close` |
| 绘制与覆盖 | `Canvas.drawSvg`、`SvgDrawOptions` |
| 栅格视口 | `fitsRasterViewport` |

## 依赖与入门

在应用的 `Cone.toml` 中声明直接使用的库：

```toml
[dependencies]
"scoop:scoop.graphics" = "0.1.0"
"scoop:scoop.graphics.svg" = "0.1.0"
```

以下片段使用公开 API：

```scoop
import scoop.graphics.*
import scoop.graphics.svg.*

fun main() {
    SvgDocument
        .parse(
            """<svg viewBox="0 0 24 24"><circle cx="12" cy="12" r="8" fill="currentColor"/></svg>"""
        )
        .use { document ->
            RasterSurface(48, 48)
                .use { surface ->
                    surface
                        .draw { canvas ->
                            canvas.clear(Color.Transparent)
                            canvas
                                .drawSvg(
                                    document, Rect(0.0, 0.0, 48.0, 48.0),
                                    SvgDrawOptions(currentColor = Some(Color(0.2, 0.4, 0.8)))
                                )
                        }
                }
        }
}
```

## 使用约定

SvgAsset 只保存源码，读取它不解析文档或创建 native 对象。SvgDocument 按创建线程使用和关闭；改变 currentColor、根描边宽度或整体透明度不需要重新解析。

调用方选择目标矩形的等比展示策略，内部 viewBox 不应重复处理。已有 Drawing 保留它实际使用的资源。

本库面向静态 SVG，不执行脚本、加载外部资源或提供完整浏览器 SVG。字体装载和文字 shaping 由相应文字库与明确的绘制能力处理。

## 示例与参考

- [SVG 规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-GRAPHICS-SVG-SPEC.md)
- [Lucide 图标资产](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.icons.lucide/README.md)
