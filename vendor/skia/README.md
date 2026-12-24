# Skia 及依赖许可

这里保留 registry 打包和 Web 示例分发需要的许可与声明。Skia、HarfBuzz、SkParagraph、ICU、FreeType、图像编解码库及相关补丁由 [scoop-ui-support](https://github.com/scoop-lang/scoop-ui-support) 统一维护。

- [固定来源与平台补丁](https://github.com/scoop-lang/scoop-ui-support/tree/v0.1.1/vendor/skia)
- [原生 SDK 版本及各目标 SHA-256](../../scripts/ui-support.toml)
- [开发与离线安装](../../scripts/README.md)

当前 Skia 基线为 `f326a1e25fc736704063922b9ce76b527b1c5efe`。公开图形库使用 PNG、JPEG、WebP 编解码和单独的 GIF 解码入口。SkPDF 支持输出与 HarfBuzz 字体子集，JPEG 图像压缩仍需显式选择品质。Wasm 与鸿蒙内置 FreeType 时启用 Brotli 解码 WOFF2。Skia 内部的 Brotli 符号使用独立前缀，应用可以同时使用依赖 `scoop.compression` 的 HTTP 客户端。

升级时同步上游许可文件。为适配 registry 的许可收集规则，上游 `PATENTS-libwebp` 在此命名为 `NOTICE-patents-libwebp`。
