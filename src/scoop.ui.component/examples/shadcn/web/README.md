# 浏览器里的 Scoop UI Gallery

这个入口与桌面、iOS、HarmonyOS 共用 [Gallery 源码](../src)。页面只管理画布、加载、重启和错误。搜索、导航、五套主题、中文问卷和其他演示由 Scoop UI 绘制。示例数据只存于当前实例。

## 新增示例

当前共 99 页。输入 `PromptInput`、`DataGrid`、`ColorSwatchPicker`、`SpeechInput` 等组件名可直接找到分组页面。文件页支持拖入和选择本地文件，示例只读取文件名、类型及大小。

语音页用 `scoop.audio` 录制最多 10 秒。点击 Record 后浏览器才会请求权限。使用 HTTPS 或 localhost 打开。点击 Finish 并播放即可试听，拖动波形可跳转。离开页面会关闭设备，录音不会上传或保存。第一次获取设备列表时可能只显示默认设备，授权后可刷新列表。

## 本地构建

使用支持异步实例化和 WebGL 2 的 Scoop 工具链，安装 `wasm32-unknown-wasmgc` 系统库并激活 Emscripten 7.0.5。需要包含 Web 选源的 UI 库和与之配套的 Skia 目标归档。当前分支联调可在配套的 Scoop 仓库使用 `tests/web/prepare.py` 的 `--ui-root` 和 `--base-root` 指定两个源码根，它会在隔离的本地 registry 里准备依赖。该脚本的输出入口是 `gallery.html`。

已具备对应依赖时，在本目录运行以下命令。

```sh
out="$(mktemp -d)"
scoop build . --target wasm32-unknown-wasmgc --release \
  --web-resource fonts/Gallery-DejaVuSans.ttf \
  --web-resource fonts/Gallery-DejaVuSansMono.ttf \
  --web-resource fonts/Gallery-NotoSansCJKsc-Regular.otf \
  --web-resource fonts/Gallery-Noto-COLRv1.ttf \
  -o "$out/gallery.web"
cp index.html "$out/"
mkdir "$out/licenses"
cp LICENSE-miniaudio fonts/*-LICENSE.txt ../../../../../vendor/skia/*{LICENSE,NOTICE}* "$out/licenses/"
python3 -m http.server 8000 --bind 127.0.0.1 --directory "$out"
```

用支持 Wasm GC 和标准异常处理的浏览器打开 [本地页面](http://127.0.0.1:8000/)。发布时原样复制输出目录，确认服务器按 JavaScript 模块和 WebAssembly 的 MIME 类型返回 `.mjs` 与 `.wasm`。支持部署在子路径。正式站点用 HTTPS，以便使用浏览器剪贴板。不要直接双击 HTML。

## 浏览器回归测试

启动本地 Gallery 后，在本目录运行以下命令。需要 Node.js、`playwright-core` 和 Chrome。第一个脚本检查设置行和行内选择器。第二个脚本验证等宽字体加载、展开工具步骤、提交问卷、中文输入和流式回复。也可将本地 URL 换成已部署的 Gallery 地址。

```sh
node settings.test.mjs http://127.0.0.1:8000/
node conversation.test.mjs http://127.0.0.1:8000/
```

## 使用和排障

- 页面显式选择 `auto`。底栏显示实际后端。画布尚未绑定 GL 且设备不可用时使用 `raster`。GL 丢失期间等待恢复，成功后保留原来的示例、输入和主题。
- **Restart on CPU** 会关闭旧实例、替换画布并清空本次编辑。**Restart** 同样会清空编辑，再次自动选择。**Close** 关闭实例及其待处理任务。
- 宽度小于 720 个 CSS 像素时使用单栏的 **Examples** 返回目录。通过 **Appearance** 修改主题、明暗、文本方向和动画。宽屏直接显示左右两栏。
- 加载前会读取资源清单中的每个文件。出现 HTTP 错误时检查相对路径、大小写及完整部署情况。图标、GIF 和精灵图来自共享示例的内嵌资源，无需远程业务服务。
- 每个窗口都有自己的协程作用域。浏览器入口借用窗口截止时间唤醒任务，关闭时取消父任务。桌面和移动入口继续使用原生事件循环。

## 字体

浏览器启动时加载四份未经裁剪的上游字体，未压缩合计约 22.5 MB。DejaVu Sans 用于西文正文。DejaVu Sans Mono 注册为 `monospace`，用于行内代码和代码块。Noto Sans CJK SC 使用简体中文默认字形，保留完整的中日韩字符覆盖。更新 Noto 时选用上游 [Language-specific OTFs](https://github.com/notofonts/noto-cjk/blob/f8d157532fbfaeda587e826d4cd5b21a49186f7c/Sans/README.md#language-specific-otfs)，以便输入“𠮷”等扩展汉字和韩文。`scoop.graphics.text` 0.1.6 起支持同一 `sans-serif` 别名下的字形回退。表情选择器和回应按钮优先使用 `emoji` 字体族，避免表情字体改变正文空格和数字的宽度。

- [DejaVu Sans](https://raw.githubusercontent.com/matplotlib/matplotlib/3455bfaeaf50e26c1dc6a1fa2c62017352f222a5/lib/matplotlib/mpl-data/fonts/ttf/DejaVuSans.ttf) 和 [DejaVu Sans Mono](https://raw.githubusercontent.com/matplotlib/matplotlib/3455bfaeaf50e26c1dc6a1fa2c62017352f222a5/lib/matplotlib/mpl-data/fonts/ttf/DejaVuSansMono.ttf) 由 Bitstream、Tavmjong Bah 和 DejaVu 贡献者提供。见 [许可及版权声明](fonts/DejaVu-LICENSE.txt)。
- [Noto Sans CJK SC Regular](https://raw.githubusercontent.com/notofonts/noto-cjk/f8d157532fbfaeda587e826d4cd5b21a49186f7c/Sans/OTF/SimplifiedChinese/NotoSansCJKsc-Regular.otf) © 2014–2021 Adobe，使用 [SIL OFL 1.1](fonts/Noto-LICENSE.txt)。
- [Noto COLRv1](https://raw.githubusercontent.com/googlefonts/noto-emoji/v2.051/fonts/Noto-COLRv1.ttf) 来自 [Noto Emoji v2.051](https://github.com/googlefonts/noto-emoji/tree/v2.051/fonts)，使用 [SIL OFL 1.1](fonts/Emoji-LICENSE.txt)。

如需还原字体，下载上述文件，在文件名前加 `Gallery-` 并放入 `fonts/`。在该目录运行 `shasum -a 256 -c SHA256SUMS` 可核对原始文件。分发页面时保留三份字体许可及所用图形依赖的许可。
