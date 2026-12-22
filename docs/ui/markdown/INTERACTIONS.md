# Markdown 本机交互验证

源码、只读预览和富文本复用内置 UI 的原生输入、菜单、拖放、滚动视口与无障碍协议。文稿、方向选区和撤销共享；readOnly 阻止用户修改，enabled 控制真实输入与命令能力。

## 运行示例

更新内置库后按 [准备说明](https://github.com/scoop-lang/scoop/blob/main/scripts/README.md)显式准备开发 sysroot。准备好系统库后，从本仓库根目录运行示例。

```sh
scoop run src/scoop.ui.markdown/examples/editor --release -- /absolute/path/document.md
scoop run src/scoop.ui.markdown/examples/source-editor --release -- /absolute/path/document.md
scoop run src/scoop.ui.markdown/examples/preview --release -- /absolute/path/document.md
```

macOS 的标准 app 启动与独立测试命令见[应用说明](../../../src/scoop.ui.markdown/examples/editor/README.md)和[窗口测试](../../../src/scoop.ui.markdown/examples/editor/tests-cones/window/README.md)。每个窗口用例使用独立进程与新的事件目录，核对 begin、空 failures 的 end 和 complete；open 成功本身不证明用例通过。

## 自动覆盖

| 用例组 | 真实行为 |
| --- | --- |
| Source／SourceAssist | 大文稿输入、Unicode 组合、历史、行号、自动配对／围栏、字体与卸载 |
| Preview | 可见行虚拟化、宽度往返复用、居中正文列、试测／Discarded、链接、当前命中和重新绑定 |
| Viewport／Pointer／Interaction／DragPreview | 三宿主滚动条、系统光标、多击与方向拖选、菜单、无障碍动作、受控 Touch 与原生拖动图片 |
| Rich／Formatting／Block／LocalSource／InPlaceSource／Target | 原生富文本与源码岛、格式、块／列表／表格、链接及图片面板、单次历史 |
| Search／Navigation／Folding | 后台查找合并、跨样式正文、替换、位置字段、大纲、折叠与源锚点 |
| Image／Formula／Presentation | 实际 Mermaid／MathJax 图片、像素、基线、跨视图共享、旧快照、失败重试和关闭 |
| Editor／HtmlClipboard | 三模式、滚动同步、中文组合、Markdown／HTML／纯文本优先级与一次通知 |
| Application | 居中正文和贴边滚动条、留白滚轮、窄窗口、大纲、明暗外观、文件与附件、导出、格式及中断恢复 |

完整 editor 的写作用例从左侧留白发送真实滚轮输入，断言滚动发生而文稿选区保持；宽窗口、大纲展开和窄窗口均核对垂直滚动条位于编辑区末端。外观用例只改变自己的测试窗口，检查主题跟随、稳定 editor、原生输入和原有历史。

## 人工检查

本机实际查看 Typora 与改进后的写作应用，检查正文宽度、段落层级、轻量工具栏、大纲和滚动条位置。系统偏好沿普通窗口／UI 通知更新，不为了测试改变用户的全局外观或滚动条偏好。

硬件手感、跨应用拖动与屏幕阅读器朗读需要对应的实际操作；受控 Touch／Pen 事件不代表硬件验收。性能范围、结果与长段限制见[性能记录](PERFORMANCE.md)。本轮按用户要求只验证本机 macOS arm64 release，原始日志保存在仓库外。
