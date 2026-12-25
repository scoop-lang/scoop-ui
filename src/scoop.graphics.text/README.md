# scoop.graphics.text

字体、shaping 与段落排版库，提供中英混排、复杂文字、字体回退、文字命中、caret 和选区几何。它依赖 graphics 的几何与画布，离屏排版无需创建 Window 或 UiHost。

Android API 30 及以上通过 Skia 的 NDK 字体管理器查找系统字体，必要时回退到 Android 字体配置。支持 `sans-serif`、`serif` 与 `monospace` 通用字体族。可用文字覆盖由设备安装的字体决定。

## 主要 API

| 需求 | 入口 |
| --- | --- |
| 字体来源 | `FontCollection`、系统回退与应用字体 |
| 文字描述 | `textStyle`、`TextStyle`、段落样式 |
| 排版 | `Paragraph`、`layout`、`layoutUnwrapped` |
| 查询 | `TextLayout.hitTest`、`caret`、`selection` |
| 绘制 | `Canvas.drawText` |

## 依赖与入门

在应用的 `Cone.toml` 中声明直接使用的库：

```toml
[dependencies]
"scoop:scoop.graphics" = "0.1.7"
"scoop:scoop.graphics.text" = "0.1.7"
```

以下片段使用公开 API：

```scoop
import scoop.graphics.*
import scoop.graphics.text.*

fun main() {
    FontCollection()
        .use { fonts ->
            Paragraph(fonts, "Hello，世界。مرحبا", textStyle { fontSize = 20.0 })
                .use { paragraph ->
                    paragraph
                        .layout(280.0)
                        .use { layout ->
                            RasterSurface(320, 180)
                                .use { surface ->
                                    surface
                                        .draw { canvas ->
                                            canvas.clear(Color.White)
                                            canvas.drawText(layout, Point(12.0, 12.0))
                                        }
                                }
                        }
                }
        }
}
```

## 复用已排版的行

`layout.fitLines(first, maxHeight)` 返回完整行的半开范围。若 `endExclusive == first`，调用方应换页或处理超高行，避免原地重试。`layout.lineBounds(lines)` 在段落局部坐标中包含空行。

```scoop
val lines = layout.fitLines(0L, 460.0)
canvas.drawTextLines(layout, lines, Point(24.0, 24.0), TextDrawMode.WithSource)
```

绘制只提交所选行，首行框顶部对齐目标 y，水平对齐保留。行内对象由上层以同一平移量绘制。整段绘制可选 `drawText(layout, TextDrawMode.WithSource)`。此模式将本次可见簇附给 Skia，映射失败时抛错。实际提取结果仍取决于输出后端与阅读器。

`layout.glyphRuns(lines)` 返回按绘制顺序排列的独立快照。位置已包含基线、行偏移与塑形偏移。字体索引仅在当前布局内稳定。原文范围使用整段 UTF-8 字节，连字、组合字符和从右到左的文本不能按字形顺序拼接。省略号等合成文本独立标记。

## 使用约定

排版位置使用 UTF-8 字节偏移，区别于 String 的 Unicode 标量索引。hitTest、caret 和 selection 使用同一份布局，调用者不要按字符宽度自行推算几何。

FontCollection 在创建时取得系统字体快照，也可只使用显式登记的字体。Paragraph 与 TextLayout 是拥有资源的对象，按创建线程使用和关闭；字体比例、locale、方向及换行选项通过明确的样式传入。

从 0.1.6 起，同一别名下显式登记的多个字面可以互补。排版时先匹配字重、宽度和倾斜样式，缺字时按登记顺序尝试该别名下的其余字面，再继续查找 `TextStyle.families` 中的下一个字体族。这个过程在关闭系统回退时也有效，适用于将多份 Web 字体登记为 `sans-serif` 的应用。

shaping 与字体回退依照目标的 SkParagraph／HarfBuzz／SkUnicode 和系统后端。HMOS 使用公开系统字体配置与 FreeType，普通 FontCollection 可排版中文和 emoji。

## 示例与参考

- [文字排版规范](../../docs/specs/SCOOP-GRAPHICS-TEXT-SPEC.md)
- [UI 文本模型](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.ui/README.md)
- [绘图基础](https://github.com/scoop-lang/scoop-ui/blob/main/src/scoop.graphics/README.md)
