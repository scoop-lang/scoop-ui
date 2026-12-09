# Markdown rich 本机窗口验证

原生富文本、组合、统一历史和虚拟布局。Formatting、Block、Target、LocalSource、InPlaceSource、Search、SearchBackground、Navigation、NavigationState 和 Folding 各有独立测试类，覆盖对应命令、后台合并及源锚点。

消费已准备的系统库与仓库现有 native 测试支持。本机原生像素验证需配套 Skia 开发头。每个窗口用例分别启动，保持真实焦点、输入连接与 Accepted 帧要求。

从 Scoop 仓库根运行：

```sh
scoop check sysroot/src/scoop.ui.markdown/tests-cones/rich --tests --release
scoop test sysroot/src/scoop.ui.markdown/tests-cones/rich --release --no-run --target-dir /tmp/scoop-markdown-tests
scoop bundle \
  --executable /tmp/scoop-markdown-tests/aarch64-apple-darwin/release/scoop.tests/markdown-rich-window/tests/markdown-rich-window \
  --target aarch64-apple-darwin --config sysroot/src/scoop.ui.markdown/tests-cones/rich/Bundle.toml \
  --output-dir /tmp/scoop-markdown-rich-app --format app
mkdir /tmp/scoop-markdown-rich-events
open -n -W --env SCOOP_TEST_RUN_DIR=/tmp/scoop-markdown-rich-events \
  '/tmp/scoop-markdown-rich-app/aarch64-apple-darwin/prebuilt/org.scoop.tests.markdown-rich/app/Scoop Markdown Rich Verification.app' \
  --args --scoop-test-filter MarkdownRichWindowTests
cat /tmp/scoop-markdown-rich-events/events.jsonl
```

其他 filter 使用新的空事件目录，单独启动进程。必须核对 begin、空 failures 的 end 和 complete；open 的退出状态不能代替测试协议。原始日志与临时 app 保存在仓库外。普通验证使用 release，本轮只验证本机 macOS arm64。
