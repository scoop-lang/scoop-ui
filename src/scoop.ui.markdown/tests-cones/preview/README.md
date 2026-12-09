# Markdown preview 本机窗口验证

真实预览虚拟化、双宽度往返、限宽居中列、旧 Accepted 几何、Discarded、链接及重新绑定。未呈现的独立宿主也在卸载时关闭，验证首次 scene 前的资源释放。

消费已准备的系统库与仓库现有 native 测试支持。本机原生像素验证需配套 Skia 开发头。每个窗口用例分别启动，保持真实焦点、输入连接与 Accepted 帧要求。

从 Scoop 仓库根运行：

```sh
scoop check sysroot/src/scoop.ui.markdown/tests-cones/preview --tests --release
scoop test sysroot/src/scoop.ui.markdown/tests-cones/preview --release --no-run --target-dir /tmp/scoop-markdown-tests
scoop bundle \
  --executable /tmp/scoop-markdown-tests/aarch64-apple-darwin/release/scoop.tests/markdown-preview-window/tests/markdown-preview-window \
  --target aarch64-apple-darwin --config sysroot/src/scoop.ui.markdown/tests-cones/preview/Bundle.toml \
  --output-dir /tmp/scoop-markdown-preview-app --format app
mkdir /tmp/scoop-markdown-preview-events
open -n -W --env SCOOP_TEST_RUN_DIR=/tmp/scoop-markdown-preview-events \
  '/tmp/scoop-markdown-preview-app/aarch64-apple-darwin/prebuilt/org.scoop.tests.markdown-preview/app/Scoop Markdown Preview Verification.app' \
  --args --scoop-test-filter MarkdownPreviewWindowTests
cat /tmp/scoop-markdown-preview-events/events.jsonl
```

其他 filter 使用新的空事件目录，单独启动进程。必须核对 begin、空 failures 的 end 和 complete；open 的退出状态不能代替测试协议。原始日志与临时 app 保存在仓库外。普通验证使用 release，本轮只验证本机 macOS arm64。
