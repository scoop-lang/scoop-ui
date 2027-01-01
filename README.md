# scoop-ui

本仓库维护 25 个 Scoop Cone。每个库的源码、原生胶水、测试和示例位于同一 `src/scoop.*` 目录。根 `Cone.toml` 列出工作区成员。

[UI 文档索引](docs/README.md)汇总框架、控件、图形、窗口和桌面规范，以及各平台的实现与性能验证记录。

## 在 React 中使用 Scoop UI

[在线体验 Orbit Press](https://scoop-lang.github.io/scoop-ui/) 的海报编辑器。用右侧的 React 面板调整图形、配色和标题，再拖动 Scoop UI 画布中的圆点，观察面板上的坐标同步变化。完成后可导出 PNG。

在[组件实验室](https://scoop-lang.github.io/scoop-ui/#lab)里，点击任意一行的星星，即可对照 React、Vue、Svelte 和原生 DOM 如何使用同一个 Scoop UI 评分组件。参阅 [JavaScript 绑定与本地运行说明](js-binding/README.md)。

## 开发

从仓库根运行以下命令。选择与源码配套的已准备 Scoop sysroot，内含系统库、公共 C 头及本目标的原生开发输入。

```sh
scoop pm members
scoop test src/scoop.input --release
scoop test src/scoop.graphics --release
scoop pm package -p scoop:scoop.graphics --list
```

[终端组件及多标签示例](src/scoop.ui.terminal/README.md)通过 registry 依赖 [终端模拟器](https://github.com/scoop-lang/scoop-base-cones/tree/main/src/scoop.terminal.emulator)。

## Android

[Android Gallery](src/scoop.ui.component/examples/shadcn/android/README.md) 在 API 30 及以上的 ARM64 设备上运行，与其他平台共用页面、状态和五套样式。构建目标为 `aarch64-linux-android`，使用 Android 原生窗口、Skia 和 OpenGL ES 3。可查看[适配范围与验收](docs/android/VALIDATION.md)。

[Android 打印与终端](examples/android/README.md) 演示生成两页 PDF、应用内预览、调用系统打印面板，以及在当前 Activity 中启动本地 PTY 会话。

## WebAssembly GC

使用 Emscripten 7.0.5 和支持 Wasm GC、SIMD128 与标准异常处理的浏览器。先看[离屏绘制](examples/wasm-graphics/README.md)和[可直接部署的编辑器](examples/wasm-editor/README.md)。浏览器应用通过一张 HTML 画布挂载。Skia 支持默认的 CPU 光栅化、WebGL 2 和[显式启用的 WebGPU](src/scoop.surface/README.md#选择-webgpu)。输入法和辅助功能使用与画布关联的 DOM 节点。字体需随应用部署。

[完整 Gallery](src/scoop.ui.component/examples/shadcn/web/README.md) 与桌面和移动端共用页面。它显式请求 `renderer: "auto"`，显示实际后端，也可另起画布在 CPU 上重启。[直接绘制示例](examples/wasm-webgl) 展示了如何用 Ganesh 绘制、提交和丢弃一帧。需要具备异步实例化和 WebGL 2 链接支持的配套工具链。

[在线体验 UI Gallery](https://registry.scoop-lang.org/artifacts/ui-gallery/index.html)。在 GitHub Actions 中手动运行 [Publish UI Gallery](.github/workflows/publish-ui-gallery.yml)，即可用所选分支的示例源码和 registry 已发布的 UI 库更新演示。工作流复用 Release 的 R2 配置，将页面、Wasm 包、字体和许可文件上传到 `registry` 桶的 `artifacts/ui-gallery/` 目录，再从公网下载页面和应用资源，逐一比对构建结果。

## Skia 与图标

[scoop-ui-support](https://github.com/scoop-lang/scoop-ui-support) 统一构建 Skia、HarfBuzz 和配套依赖。本仓库维护 [SDK 版本锁](scripts/ui-support.toml) 和[分发许可](vendor/skia/README.md)。按[准备说明](scripts/README.md)可直接安装对应平台的预编译库和头文件。

[打印与预览](src/scoop.printing.ui/README.md)支持独立预览、应用自绘面板和系统打印入口。后台提交和队列管理见 [scoop.printing](https://github.com/scoop-lang/scoop-base-cones/blob/main/src/scoop.printing/README.md)。Linux 编译打印 UI 需要 GTK 4.18 及以上和 CUPS 开发包。

[EMF 和 WMF](src/scoop.graphics.emf/README.md) 解码器支持嵌入位图、基础图形和文字。[TIFF](src/scoop.graphics.tiff/README.md) 解码器支持未压缩的 8 位 RGB 图像。两者均返回可交给画布绘制的图像。

图形规范包括 [GPU](docs/specs/SCOOP-GRAPHICS-GPU-SPEC.md)、[图形效果](docs/specs/SCOOP-GRAPHICS-EFFECTS-SPEC.md)、[文字](docs/specs/SCOOP-GRAPHICS-TEXT-SPEC.md) 和 [SVG](docs/specs/SCOOP-GRAPHICS-SVG-SPEC.md)。窗口呈现与帧生命周期见 [Surface](docs/specs/SCOOP-SURFACE-SPEC.md) 和 [原生窗口区域](docs/specs/SCOOP-SURFACE-FRAME-SPEC.md)。

图标更新入口是 `scripts/update_lucide.py`，以 `--check` 核对当前生成文件。

其他工具链组件的准备方式见 [Scoop 构建说明](https://github.com/scoop-lang/scoop/blob/main/scripts/README.md)。

## CI 与 registry 发布

PR 和 `main` 的 CI 在 Linux x86-64、macOS ARM64 和 Windows x64 检查当前平台的工作区源码，使用本次提交构建的 Skia 链接图形、文字、UI 测试及双页文档示例，另运行 Lucide 图标和终端组件测试。macOS 用 PDFKit 核对每页文字、尺寸、图像和路径。Linux ARM64 作业单独检查 `scoop.graphics`。Linux x86-64 作业还核对图标生成结果、打包所有工作区成员，并走一次 scoop.icons.lucide 的候选包流程。

每个 Cone 独立发版。先修改并合入对应 `Cone.toml` 的版本，再推送格式为 `<group>/<name>/v<version>` 的标签。下面以 `scoop.icons.lucide 0.1.2` 为例。

```sh
git tag scoop/scoop.icons.lucide/v0.2.0
git push origin refs/tags/scoop/scoop.icons.lucide/v0.2.0
```

标签触发的 Release 会查询同一提交在 `main` 上由 push 触发的 CI。已有成功记录时直接复用，未找到或查询失败时运行完整 CI。同一提交发布多个包时，可以等 `main` 的 CI 通过后再分别推送标签。

每个标签单独核对清单，按需校验并安装各目标的原生输入，用 Scoop PM 生成源码包、目标包和索引。工作区引用的本地测试辅助 Cone 也可用自己的坐标发版。先发布新依赖，再发布引用它的库。目标范围优先取清单的 `supported-targets`，旧库未声明时沿用 registry 记录的范围。Actions 中手动运行 **Release** 并输入同样格式的坐标，即可从所选 Git ref 生成可下载的 `registry-candidate` 预演产物。

在仓库 **Settings → Secrets and variables → Actions** 配置两个 secrets `R2_ACCESS_KEY_ID`、`R2_SECRET_ACCESS_KEY`，以及两个 variables `R2_ENDPOINT_URL`（R2 S3 API endpoint）和 `R2_BUCKET_NAME`（`registry`）。标签发布先写入 `archives/` 下的归档和 `metadata/<group>/<name>/<version>.json` 版本详情，再条件更新单包索引和 `packages.json` 搜索目录。上传中断可从 Actions 重跑失败作业。上传时若该版本已存在且元数据与归档相同，会跳过归档和单包索引的写入，保留撤回状态并重新同步目录。内容冲突时发布失败，不能覆盖已有版本。

CI 和 Release 每次运行都从[官网发行索引](https://release.scoop-lang.org/latest.toml)读取一次最新版本。各平台检查、打包和发布共用这一版 Scoop，Skia 使用本次发布的 UI 提交中锁定的预编译 SDK，准备各平台 SDK 的作业在 Linux 上运行。Wasm 同时启用 WebGL 2 与 WebGPU。目标清单、GTK 和托盘开发头及 registry 写入工具仍取自对应的 Scoop 版本标签。打包流程沿用固定版本的 scoop-base-cones 发布工具。发布任务保留手动部署的 `index.html`，页面按目录读取各包的版本和构建目标。
