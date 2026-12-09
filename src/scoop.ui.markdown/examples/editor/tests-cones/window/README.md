# 写作应用本机窗口回归

application／platform 使用相对符号链接编译当前应用，不维护另一份应用逻辑。测试只使用自己的临时文稿、附件和最近文件记录。

每个方法在独立进程启动，核对 begin、空 failures 的 end 和 complete。方法包括 writingAndExportingInTheCenteredWorkspace（居中正文、贴边滚动条、留白滚轮、大纲、窄窗与导出）、nativeAppearanceChangesKeepTheMountedEditorAndItsInputHistory（本窗口明暗切换、稳定编辑器和原生输入）、openingRelativeLinksReusesDocumentsAndPositionsChineseAnchors、openingFilesReusesOnlyUnchangedUntitledWindows、droppingFilesAndPastingASystemImageInsertsSavedAttachments、typingMarkdownThroughAppKitAndChineseComposition、formattingMenusToolbarAndWrappingFollowTheActivePane 和 twoUnsavedWindowsRecoverAfterForcedExit。

outlineTreeKeepsExpansionAndTracksOnlyCurrentHeadings 验证实际窗口中的内建 Tree、标题跳转与高亮、光标移动复用树投影、隐藏／显示保留折叠、解析期间旧索引禁止跳转，以及新分支、叶标题新增子标题和无标题文稿的更新。

从 Scoop 仓库根执行：

```sh
scoop check sysroot/src/scoop.ui.markdown/examples/editor/tests-cones/window --tests --release
scoop test sysroot/src/scoop.ui.markdown/examples/editor/tests-cones/window --release --no-run --target-dir /tmp/scoop-markdown-tests
scoop bundle \
  --executable /tmp/scoop-markdown-tests/aarch64-apple-darwin/release/scoop.examples/markdown-application-window/tests/markdown-application-window \
  --target aarch64-apple-darwin \
  --config sysroot/src/scoop.ui.markdown/examples/editor/tests-cones/window/Bundle.toml \
  --output-dir /tmp/scoop-markdown-application-app --format app
mkdir /tmp/scoop-markdown-application-events
open -n -W --env SCOOP_TEST_RUN_DIR=/tmp/scoop-markdown-application-events \
  '/tmp/scoop-markdown-application-app/aarch64-apple-darwin/prebuilt/org.scoop.tests.markdown-application/app/Scoop Markdown Application Verification.app' \
  --args --scoop-test-filter writingAndExportingInTheCenteredWorkspace
cat /tmp/scoop-markdown-application-events/events.jsonl
```

用新目录和相应 filter 运行其余方法。外观测试只改自己的测试窗口，保留用户系统偏好；中断恢复只终止测试拥有的子进程。该 Cone 是本机 macOS release 验证，原始日志保存在仓库外。
