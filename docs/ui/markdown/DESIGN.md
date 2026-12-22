# Markdown UI 设计

`scoop.ui.markdown` 将同一文稿接入原生源码编辑、可选择预览、富文本和双栏。它是纯 Scoop 库，依赖已有 UI、窗口、Surface 和文字排版能力。公开合同以 [UI 规范](../../specs/SCOOP-UI-MARKDOWN-SPEC.md)和 [库文档](../../../src/scoop.ui.markdown/README.md)为准。

## 模型与所有权

| 对象 | 职责 |
| --- | --- |
| MarkdownEditorState | 借用文稿，管理方向选区、组合、保存 revision 与统一历史 |
| MarkdownParseController | 借用 editor／executor，后台解析，在应用 owner 上发布当前结果 |
| MarkdownEditorViewState | 管理模式、活动窗格、稳定焦点、滚动与分栏比例 |
| 查找、导航与折叠控制器 | 借用对应 ViewState／parser，组合公开命令与稳定索引 |
| MarkdownImageController | 在 worker 生成编码图片，在 owner 创建资源，由视口 lease 声明可见请求 |
| View／Host | 拥有自己的原生输入、订阅、虚拟布局与 Accepted 几何 |

View 不关闭借用的模型、字体和 renderer。配置 DSL 同步运行一次，保存完整快照；重复配置从当前值继续修改，空块保留当前值。移动的正文使用普通 ViewKey，模型在组件生命周期内保持稳定。

## 输入与帧

源码和富文本均使用现有 TextInputState、Unicode 导航、菜单、剪贴板、拖放和无障碍协议。富文本把显示位置映射到原始 Markdown，结构与文字只通过同一事务进入历史。源码岛继续使用同一文稿和输入连接。

测量结果独立持有段落、局部投影和图片。只有 Accepted 帧发布输入和命中几何，试测和 Discarded 不替换当前候选窗。正文／输入 revision 不匹配时撤销旧几何。只读保留选择与复制，禁用停止输入；语义能力来自真实组件状态。

## 视口与正文列

源码按物理行、预览按块虚拟化，保留可见区、overscan 和活动输入所需资源。未测行使用高度索引估值，实际测量修正局部位置。换宽、折叠及局部编辑保留源码锚点。

maximumContentWidth 限制提供给预览／富文本块的列宽，并在较宽视口内居中。滚动视口、滚动条与输入区域仍占满组件，左右留白能滚动；padding 和折叠 gutter 仍有效。contentBounds 固定当次正文起点，绘制、拖动、命中、caret 与折叠按钮共用这个坐标。

按实际文本、字体 revision、方向、宽度、投影和图像尺寸复用布局。最多保留两个实际宽度；离开可见区的行退休，独立测量继续保活资源。回调与装饰变化返回 Scene，排版变化返回 Layout；等值文本样式不重建原生段落。默认外观沿普通 ThemeSource 和根偏好解析。

## 应用与验证

[写作示例](../../../src/scoop.ui.markdown/examples/editor/README.md)参照 Typora，使用居中正文、紧凑标题与状态栏、按需大纲和格式工具；文件、附件、最近文件与恢复由应用管理。标题、状态和大纲局部观察，不因每次光标移动重建整页。

行为使用 release Cone 测试，原生输入、实际菜单、滚动、几何和资源收尾使用独立窗口 Cone。[交互说明](INTERACTIONS.md)列出复现入口，[性能记录](PERFORMANCE.md)区分 CPU 工作、实际分配与输入到 Accepted 帧的时间。
