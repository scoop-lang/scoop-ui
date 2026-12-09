# Markdown editor 本机窗口验证

三模式、共享输入／历史、分栏与源锚点滚动。MarkdownHtmlClipboardWindowTests 覆盖 Markdown／HTML／普通文本优先级、组合与一次通知；MarkdownPerformanceWindowTests 使用固定真实文档测输入到 Accepted、收敛、滚动、换宽及 120 次静态重绘。

消费已准备的系统库与仓库现有 native 测试支持。本机原生像素验证需配套 Skia 开发头。每个窗口用例分别启动，保持真实焦点、输入连接与 Accepted 帧要求。

从 Scoop 仓库根运行：

```sh
scoop check src/scoop.ui.markdown/tests-cones/editor --tests --release
scoop test src/scoop.ui.markdown/tests-cones/editor --release --no-run --target-dir /tmp/scoop-markdown-tests
scoop bundle \
  --executable /tmp/scoop-markdown-tests/aarch64-apple-darwin/release/scoop.tests/markdown-editor-window/tests/markdown-editor-window \
  --target aarch64-apple-darwin --config src/scoop.ui.markdown/tests-cones/editor/Bundle.toml \
  --output-dir /tmp/scoop-markdown-editor-app --format app
mkdir /tmp/scoop-markdown-editor-events
open -n -W --env SCOOP_TEST_RUN_DIR=/tmp/scoop-markdown-editor-events \
  '/tmp/scoop-markdown-editor-app/aarch64-apple-darwin/prebuilt/org.scoop.tests.markdown-editor/app/Scoop Markdown Editor Verification.app' \
  --args --scoop-test-filter MarkdownEditorWindowTests
cat /tmp/scoop-markdown-editor-events/events.jsonl
```

其他 filter 使用新的空事件目录，单独启动进程。必须核对 begin、空 failures 的 end 和 complete；open 的退出状态不能代替测试协议。原始日志与临时 app 保存在仓库外。普通验证使用 release，本轮只验证本机 macOS arm64。

性能程序默认嵌入 data 中两份原始规范语料。显式设置 SCOOP_MARKDOWN_PERF_CORPUS 可从目录读取同名文件，SCOOP_MARKDOWN_PERF_CASE 选择单场景。完整指标与结果见 [性能记录](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/ui/markdown/PERFORMANCE.md)。
