# 准备原生 UI 依赖

普通应用使用 registry 中的 Cone 包，无需执行这里的脚本。维护者准备开发 sysroot 或打包时，使用 Python 3.12 及以上版本和 curl，按 [版本锁](ui-support.toml) 从 [scoop-ui-support](https://github.com/scoop-lang/scoop-ui-support/releases) 取得与目标匹配的预编译归档。

```sh
target=aarch64-apple-darwin
python3 scripts/build_skia.py --target "$target" --build-dir "target/skia/$target"
```

默认将 `libscoop_skia.a` 与 `include/skia/` 安装到 `BUILD_DIR/prefix`。可以通过 `--prefix "$SCOOP_SYSROOT/lib/$target"` 指定开发 sysroot 中的目标目录。安装会更新这两个路径，其他库与头文件保留。Scoop 工具链旧版本传入的 GN 和编译器参数仅用于兼容，安装不调用编译器。

- 默认缓存位于 `BUILD_DIR/downloads`。使用 `--download-dir` 或 `SCOOP_DOWNLOAD_DIR` 可以跨工作区复用。缓存命中也会对照仓库中的 SHA-256 校验。使用 `--offline` 时，缺包会直接失败。
- 只有 `wasm32-unknown-wasmgc` 支持 `--webgpu`，选择含 Graphite 和 Dawn 的 WebGL + WebGPU 版本。缺省为 WebGL。两者均需要 SIMD128。构建应用的参数见 [WebGPU 说明](../docs/wasm/web-ui/WEBGPU.md)。
- 测试自建版本时，使用 `--support-dir ../scoop-ui-support/dist` 或 `SCOOP_UI_SUPPORT_DIR`。该目录由维护者信任，允许试用未发布的包，不会回退到网络。如果目录含 `SHA256SUMS`，优先核对该本地清单。官方发布始终使用仓库的版本锁。
- 维护源码、补丁和平台配置请到 [scoop-ui-support 构建说明](https://github.com/scoop-lang/scoop-ui-support/blob/main/scripts/README.md)。HarfBuzz、SkParagraph 和 Skia 共用同一份 SDK。普通 UI 的准备过程只取选中的 Skia 归档。[scoop.pdf.reader](https://github.com/scoop-lang/scoop-pdf/tree/main/src/scoop.pdf.reader) 单独携带静态 PDFium。

## 更新版本

在上游完整矩阵发布后，运行 `python3 scripts/update_ui_support.py v0.1.1` 更新版本和所有目标的摘要。核对新增第三方许可并同步到 [vendor/skia](../vendor/skia/README.md)。检查已发布归档和版本锁的差异，再运行 `python3 -m unittest discover -s scripts/tests`。常规 CI 使用 Linux 和 Windows，并在 Linux 上用 MuPDF 检查 PDF 的文字、页面尺寸、路径和图像。发包时各目标的 Skia SDK 都能在 Linux 安装。macOS 开发机可另用下方命令验证原生绘制和 PDFKit。手动运行 Release 并传入 graphics 的标签可以预演全部目标的打包。

在有配套 Scoop 工具链的 macOS 开发机上，可从干净的工作区运行以下专项检查。脚本会复制 sysroot，在临时副本中安装锁定版本，并在测试结束后还原根清单。

```sh
DRIVER=scoop TARGET=aarch64-apple-darwin RUNNER_TEMP="$(mktemp -d)" python3 .github/scripts/check_graphics.py
```
