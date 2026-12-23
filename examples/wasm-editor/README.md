# 浏览器编辑器

Display name、Receive updates、Save 和保存结果由 Scoop 标准组件绘制。点击保存只更新页面内的状态。页面提供一张有明确 CSS 尺寸的画布，浏览器后端负责同步设备像素比、事件、编辑器和语义树。

使用支持 Wasm GC 的 Scoop 工具链、Emscripten 7.0.5 和提供本分支 0.1.4 库的 registry。以下命令在 UI 仓库根执行，把示例复制到独立目录，避免根工作区的源码选择。

```sh
out=$(mktemp -d)
cp -R examples/wasm-editor "$out/project"
mkdir "$out/site"
cp "$out/project/index.html" "$out/site/"
fonts=src/scoop.graphics.text/tests/data
scoop build "$out/project" --release --target wasm32-unknown-wasmgc \
  --web-resource "$fonts/Roboto-Regular.ttf" \
  --web-resource "$fonts/NotoSansCJK-VF-subset.otf.ttc" \
  -o "$out/site/editor.web"
mkdir "$out/site/licenses"
cp vendor/skia/*{LICENSE,NOTICE}* "$out/site/licenses/"
cp "$fonts/Roboto-LICENSE.txt" "$fonts/Noto-LICENSE.txt" "$out/site/licenses/"
python3 -m http.server 8080 --bind 127.0.0.1 --directory "$out/site"
```

在浏览器访问 [示例页面](http://127.0.0.1:8080/)。部署时一并保留整个 editor.web 目录，包括两个 Wasm、两个 JS 入口、资源列表和字体。静态服务器应为 .mjs 和 .wasm 分别提供 JavaScript 和 application/wasm 类型。浏览器端不需要安装 SDK。

这里使用[测试字体](../../src/scoop.graphics.text/tests/data/FONTS.md)，中文子集只供定向测试。完整的多语言输入需要随应用提供覆盖相应字符的字体。分发时附上实际使用的字体和[Skia 及相关第三方库](../../vendor/skia/README.md)的许可。剪贴板能力取决于浏览器权限和用户操作。
