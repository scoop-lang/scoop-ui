# scoop-ui

本仓库维护 20 个 Scoop Cone。每个库的源码、原生胶水、测试和示例位于同一 `src/scoop.*` 目录。根 `Cone.toml` 列出工作区成员。

## 开发

从仓库根运行以下命令。选择与源码配套的已准备 Scoop sysroot，内含系统库、公共 C 头及本目标的原生开发输入。

```sh
scoop pm members
scoop test src/scoop.graphics --release
scoop pm package -p scoop:scoop.graphics --list
```

## WebAssembly GC

使用 Emscripten 7.0.5 和支持 Wasm GC 与标准异常处理的浏览器。先看[离屏绘制](examples/wasm-graphics/README.md)和[可直接部署的编辑器](examples/wasm-editor/README.md)。浏览器应用通过一张 HTML 画布挂载，Skia 负责绘制，Canvas 2D 负责呈现。输入法和辅助功能使用与这张画布关联的 DOM 节点。字体需随应用部署。

## 第三方输入

`skia` 位于 `vendor/`。固定版本、上游源码或数据以及第三方许可随各目录维护。

图标更新入口是 `scripts/update_lucide.py`，以 `--check` 核对当前生成文件。

跨目标原生库和兼容当前发行布局的构建入口见 [Scoop 构建说明](https://github.com/scoop-lang/scoop/blob/codex/release-components-registry/scripts/README.md)。
