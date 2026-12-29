# scoop.graphics.tiff

识别经典 TIFF 文件，读取第一幅 8 位 RGB 图像。支持大小端字节序、无压缩、按像素交错的多条带数据，原点位于左上角。压缩、平面存储、调色板和其他方向不在支持范围内。

在 Cone.toml 中添加 `"scoop:scoop.graphics.tiff" = "0.1.0"`，使用 `isTiff(bytes)` 检查签名。解码返回的图像由调用方释放。

```scoop
import scoop.graphics.tiff.*

fun png(bytes: Array<Byte>): Array<Byte> =
    decodeTiff(bytes).use { image -> image.encodePng() }
```

每张图片最多 16,777,216 像素，单边最多 32,768 像素。损坏、超限或未支持的输入抛出 `GraphicsException`。
