# scoop-ui

本仓库维护 20 个 Scoop Cone。每个库的源码、原生胶水、测试和示例位于同一 `src/scoop.*` 目录。根 `Cone.toml` 列出工作区成员。

## 开发

从仓库根运行以下命令。选择与源码配套的已准备 Scoop sysroot，内含系统库、公共 C 头及本目标的原生开发输入。

```sh
scoop pm members
scoop test src/scoop.graphics --release
scoop pm package -p scoop:scoop.graphics --list
```

## 第三方输入

`skia` 位于 `vendor/`。固定版本、上游源码或数据以及第三方许可随各目录维护。

图标更新入口是 `scripts/update_lucide.py`，以 `--check` 核对当前生成文件。

跨目标原生库和兼容当前发行布局的构建入口见 [Scoop 构建说明](https://github.com/scoop-lang/scoop/blob/codex/release-components-registry/scripts/README.md)。
