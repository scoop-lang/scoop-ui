# 浏览器打印示例

示例使用内存中的两页 PDF。第一页为 300 × 440 pt 的红页，第二页为 280 × 400 pt 的蓝页，文件自带 90 度旋转。独立打印页应显示一页竖向红纸和一页横向蓝纸。

## 构建

在仓库根目录使用已安装 Wasm GC 目标和 Emscripten 的 Scoop 工具链。字体来自组件示例，发布页面时请保留相应的[字体许可](../../../scoop.ui.component/examples/shadcn/web/fonts/)。

```sh
site="$(mktemp -d)"
fonts="$PWD/src/scoop.ui.component/examples/shadcn/web/fonts"
scoop build src/scoop.printing.ui --example web \
    --target wasm32-unknown-wasmgc --release \
    --web-resource "$fonts/Gallery-DejaVuSans.ttf" \
    --web-resource "$fonts/Gallery-NotoSansCJKsc-Regular.otf" \
    -o "$site/printing.web"
cp src/scoop.printing.ui/examples/web/index.html "$site/"
```

用 HTTP 服务打开示例，例如执行 `python3 -m http.server 8080 --bind 127.0.0.1 --directory "$site"`，然后访问 [本机页面](http://127.0.0.1:8080/)。

## 交互

- “打开 PDF 打印”使用浏览器 PDF 阅读器。弹窗受阻或没有阅读器时，保留打开和下载链接。“下载 PDF”单独请求下载。
- “打印此文档”通过一次用户操作打开同源打印页。整份原稿准备完毕后，在该页再次点击同名按钮才请求浏览器打印。用户可在准备时取消，也可不打印直接返回。撤销或完成浏览器对话框后，应用只记录已交给浏览器。
- “禁止外传”和“禁止打印”分别演示策略限制。三个入口均应禁用。“超大页面”超出独立打印页的预算，点击后只显示提示，保留 PDF 入口。

在应用里挂载 `printSettings(controller)` 即可使用这些入口。自定义界面可从按钮处理函数直接调用 Web 专用的 `controller.printBrowserDocument()`。请勿将这次调用延后到异步回调，否则浏览器可能不再承认用户手势。

## 自动验证

在同一终端中使用已安装的 Node、Playwright、Chromium、Firefox 和 WebKit。脚本自行启动本地临时 HTTP 服务，无需手动打开浏览器。

```sh
SCOOP_PRINT_WEB_SITE="$site" node src/scoop.printing.ui/tests-web/browser.mjs
```

使用本机 Chrome 时增加 `CHROMIUM_CHANNEL=chrome`。设置 `SCOOP_PRINT_TEST_OUTPUT="$site/output.pdf"` 可留存 Chromium 的本地 PDF 输出。测试在三个引擎中检查每页独立像素、权限、取消和窗口清理，并在 Chromium 核对输出页数和纸张尺寸。最终的浏览器打印对话框用测试替身拦截，测试不会发送打印作业。

省略 `SCOOP_PRINT_WEB_SITE` 时，脚本单独编译浏览器桥并测试弹窗、受限 iframe、移交、分页和资源回收。要连同 Wasm GC 应用、控制器和 PDF reader 一起验证，需使用上面的示例构建产物。
