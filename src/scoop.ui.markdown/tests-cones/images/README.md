# Markdown images 本机窗口验证

原生图片像素、基线、跨视图共享、版本复用、失败重试、旧快照和异步关闭。MarkdownFormulaToolTests 与 MarkdownPresentationApiTests 分别覆盖实际公式布局和公开 presenter。

消费已准备的系统库与仓库现有 native 测试支持。本机原生像素验证需配套 Skia 开发头。每个窗口用例分别启动，保持真实焦点、输入连接与 Accepted 帧要求。

从 Scoop 仓库根运行：

```sh
scoop check sysroot/src/scoop.ui.markdown/tests-cones/images --tests --release
scoop test sysroot/src/scoop.ui.markdown/tests-cones/images --release --no-run --target-dir /tmp/scoop-markdown-tests
scoop bundle \
  --executable /tmp/scoop-markdown-tests/aarch64-apple-darwin/release/scoop.tests/markdown-images-window/tests/markdown-images-window \
  --target aarch64-apple-darwin --config sysroot/src/scoop.ui.markdown/tests-cones/images/Bundle.toml \
  --output-dir /tmp/scoop-markdown-images-app --format app
mkdir /tmp/scoop-markdown-images-events
open -n -W --env SCOOP_TEST_RUN_DIR=/tmp/scoop-markdown-images-events \
  '/tmp/scoop-markdown-images-app/aarch64-apple-darwin/prebuilt/org.scoop.tests.markdown-images/app/Scoop Markdown Images Verification.app' \
  --args --scoop-test-filter MarkdownImageWindowTests
cat /tmp/scoop-markdown-images-events/events.jsonl
```

其他 filter 使用新的空事件目录，单独启动进程。必须核对 begin、空 failures 的 end 和 complete；open 的退出状态不能代替测试协议。原始日志与临时 app 保存在仓库外。普通验证使用 release，本轮只验证本机 macOS arm64。

先明确准备 mmdc、Node、@mathjax/src 与 rsvg-convert，再通过 open 的 --env 传入 SCOOP_TEST_MMDC、SCOOP_TEST_NODE、SCOOP_TEST_MATHJAX 和 SCOOP_TEST_RSVG。mmdc 使用已有 Chrome 时同时传入 PUPPETEER_EXECUTABLE_PATH。测试和库不自动安装外部工具。本机使用 mmdc 12.2.0、MathJax 4.1.3、rsvg-convert 2.63.4。
