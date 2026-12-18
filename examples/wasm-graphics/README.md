# Wasm GC 离屏绘图

在此目录使用支持 Wasm 的库版本、Emscripten 7.0.5 及 Node 26。测试字体见[授权说明](../../src/scoop.graphics.text/tests/data/FONTS.md)。程序按文件名加载字体，以下命令在临时目录准备别名。

```sh
fonts=../../src/scoop.graphics.text/tests/data
tmp=$(mktemp -d)
cp "$fonts/Roboto-Regular.ttf" "$tmp/font.ttf"
scoop run . --release --target wasm32-unknown-wasmgc \
  --web-resource "$tmp/font.ttf" --web-resource "$fonts/NotoSansCJK-VF-subset.otf.ttc"
```

输出依次为基线是否为正、末尾 UTF-8 偏移 9、选区矩形数 1，接着每帧输出 SVG 红色圆心的绿通道、底部色块的红通道及文字区的非白色统计。两帧底部色块依次为黑和白，文字统计相等且非零。用 `Variable.ttf` 替换 `font.ttf` 时文字统计应改变。

浏览器部署保留整个 `.web` 目录，使用 HTTP 导入 `app.mjs` 并调用其默认导出。示例只回读像素，不需要 DOM。
