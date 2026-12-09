# Markdown source 本机窗口验证

源码大文稿、原生输入、组合、历史与卸载。其余 filters 为 MarkdownSourceAssistWindowTests、MarkdownViewportWindowTests、MarkdownInteractionWindowTests、MarkdownPointerWindowTests 和 MarkdownDragPreviewWindowTests，分别覆盖补全、滚动条、菜单／无障碍／受控 Touch、多击选择及拖动预览。

消费已准备的系统库与仓库现有 native 测试支持。本机原生像素验证需配套 Skia 开发头。每个窗口用例分别启动，保持真实焦点、输入连接与 Accepted 帧要求。

从 Scoop 仓库根运行：

```sh
scoop check sysroot/src/scoop.ui.markdown/tests-cones/source --tests --release
scoop test sysroot/src/scoop.ui.markdown/tests-cones/source --release --no-run --target-dir /tmp/scoop-markdown-tests
scoop bundle \
  --executable /tmp/scoop-markdown-tests/aarch64-apple-darwin/release/scoop.tests/markdown-source-window/tests/markdown-source-window \
  --target aarch64-apple-darwin --config sysroot/src/scoop.ui.markdown/tests-cones/source/Bundle.toml \
  --output-dir /tmp/scoop-markdown-source-app --format app
mkdir /tmp/scoop-markdown-source-events
open -n -W --env SCOOP_TEST_RUN_DIR=/tmp/scoop-markdown-source-events \
  '/tmp/scoop-markdown-source-app/aarch64-apple-darwin/prebuilt/org.scoop.tests.markdown-source/app/Scoop Markdown Source Verification.app' \
  --args --scoop-test-filter MarkdownSourceWindowTests
cat /tmp/scoop-markdown-source-events/events.jsonl
```

其他 filter 使用新的空事件目录，单独启动进程。必须核对 begin、空 failures 的 end 和 complete；open 的退出状态不能代替测试协议。原始日志与临时 app 保存在仓库外。普通验证使用 release，本轮只验证本机 macOS arm64。
