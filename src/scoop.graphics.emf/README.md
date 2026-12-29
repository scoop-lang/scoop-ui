# scoop.graphics.emf

`isEmf(bytes)` 检查 EMF 文件头。`decodeEmf` 解码单条 STRETCHDIBITS 记录中的 24 位和 32 位 BI_RGB 位图，也可以绘制简单 GDI 流程图。位图使用源像素，矢量图按边界框每单位两个像素绘制，返回值由调用方释放。

在 Cone.toml 中添加 `"scoop:scoop.graphics.emf" = "0.1.0"`。应用传入绘制文字的函数，可复用已有的字体和文本布局。

```scoop
import scoop.graphics.*
import scoop.graphics.emf.*

fun png(bytes: Array<Byte>, text: (Canvas, String, Point, Double, Color) -> Unit): Array<Byte> =
    decodeEmf(bytes, text).use { image -> image.encodePng() }
```

文字回调收到画布、Unicode 文本、基线起点、字号和颜色。矢量路径支持 POLYGON16、POLYLINE16、含直线和三次贝塞尔曲线的简单填充及描边路径、实色画刷、画笔、等比缩放及基础状态栈。字体替换、文字对齐、剪裁和阴影可能与原图不同。EMF+ 注释及未支持的绘图记录会跳过。解码器不执行嵌入的系统命令。没有可绘制内容、记录越界或像素总量超过 16,777,216 时抛出 `GraphicsException`。

## WMF

同一包还提供 `isWmf` 和 `decodeWmf`，用于传统 Windows 图元文件。文字回调和图像释放方式与 EMF 相同。支持标准文件头的单幅 DIBSTRETCHBLT 位图，实色画笔和画刷、矩形、多边形、折线、带旋转角度的 EXTTEXTOUT 文字和部分 Symbol 数学符号。未实现可放置文件头、完整字形映射和所有 GDI 指令。EMF 的混合图像支持整幅 STRETCHDIBITS 加文字标注。
