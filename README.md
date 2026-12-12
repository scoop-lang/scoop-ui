# scoop-ui

本仓库维护 21 个 Scoop Cone。每个库的源码、原生胶水、测试和示例位于同一 `src/scoop.*` 目录。根 `Cone.toml` 列出工作区成员。

## 开发

从仓库根运行以下命令。选择与源码配套的已准备 Scoop sysroot，内含系统库、公共 C 头及本目标的原生开发输入。

```sh
scoop pm members
scoop test src/scoop.graphics --release
scoop pm package -p scoop:scoop.graphics --list
```

[终端组件及多标签示例](src/scoop.ui.terminal/README.md)通过 registry 依赖 [终端模拟器](https://github.com/scoop-lang/scoop-base-cones/tree/main/src/scoop.terminal.emulator)。

## 第三方输入

`skia` 位于 `vendor/`。固定版本、上游源码或数据以及第三方许可随各目录维护。

图标更新入口是 `scripts/update_lucide.py`，以 `--check` 核对当前生成文件。

跨目标原生库和兼容当前发行布局的构建入口见 [Scoop 构建说明](https://github.com/scoop-lang/scoop/blob/codex/release-components-registry/scripts/README.md)。

## CI 与 registry 发布

PR 和 `main` 的 CI 在 Linux x86-64、macOS ARM64 和 Windows x64 检查当前平台的工作区源码，运行 Lucide 图标和终端组件测试。Linux ARM64 作业单独检查 `scoop.graphics`。Linux x86-64 作业还核对图标生成结果、打包所有工作区成员，并走一次 scoop.icons.lucide 的候选包流程。

每个 Cone 独立发版。先修改并合入对应 `Cone.toml` 的版本，再推送格式为 `<group>/<name>/v<version>` 的标签。下面以 `scoop.icons.lucide 0.1.2` 为例。

```sh
git tag scoop/scoop.icons.lucide/v0.1.2
git push origin refs/tags/scoop/scoop.icons.lucide/v0.1.2
```

Release 会核对标签与清单，等待 CI 通过，按需从该提交的 vendor 源码构建各目标的原生输入，用 Scoop PM 生成源码包、目标包和索引。工作区引用的本地测试辅助 Cone 也可用自己的坐标发版。先发布新依赖，再发布引用它的库。目标范围优先取清单的 `supported-targets`，旧库未声明时沿用 registry 记录的范围。Actions 中手动运行 **Release** 并输入同样格式的坐标，即可从所选 Git ref 生成可下载的 `registry-candidate` 预演产物。

在仓库 **Settings → Secrets and variables → Actions** 配置两个 secrets `R2_ACCESS_KEY_ID`、`R2_SECRET_ACCESS_KEY`，以及两个 variables `R2_ENDPOINT_URL`（R2 S3 API endpoint）和 `R2_BUCKET_NAME`（`registry`）。标签发布先写 `archives/` 下的归档，再条件更新 `packages/<group>/<name>.json` 并刷新首页。同一版本的归档不可替换。上传中断可从 Actions 重跑失败作业。
