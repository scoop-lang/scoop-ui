# Markdown 编辑器 API 导航

`scoop.ui.markdown` 在 [Markdown 文档模型](https://github.com/scoop-lang/scoop-base-cones/blob/main/docs/markdown/README.md)的基础上提供编辑器和预览。公共接口见[编辑器规范](../../specs/SCOOP-UI-MARKDOWN-SPEC.md)，实现见[设计说明](DESIGN.md)。

| 任务 | 入口与材料 |
| --- | --- |
| 源码、预览、富文本与双栏 | `markdownSourceEditor`、`markdownPreview`、`markdownRichEditor`、`markdownEditor`；[组件配置与生命周期](../../../src/scoop.ui.markdown/README.md) |
| 主题与输入资格 | 视图配置 DSL、`markdownSourceStyle`／`markdownPreviewStyle`、`enabled`／`readOnly`、`ComponentSemantics`；组件文档 |
| 独立工具与自建 UI | 查找、导航、大纲、折叠、格式与块工具 View；`MarkdownEditorViewState` 的公开命令与稳定焦点 |
| 扩展与图像 | `MarkdownExtensionPresenter`、`MarkdownImageRenderer`、`MarkdownImageController`；[图像与扩展说明](../../../src/scoop.ui.markdown/IMAGES.md) |
| 自绘 Element | `MarkdownSourceHost`、`MarkdownPreviewHost`、`MarkdownRichHost`；`update` 返回失效类型，调用方管理 measurement／LayoutResult 所有权 |
| 写作应用 | [Markdown editor](../../../src/scoop.ui.markdown/examples/editor/README.md)，使用居中正文、按需大纲与格式工具 |
| 正确性与性能 | [交互验证](INTERACTIONS.md) · [性能记录](PERFORMANCE.md) |

所有位置使用原文稿的 UTF-8 字节坐标。保持 editor、ViewState、parser 和其他控制器稳定，用显式 ViewKey 标识会移动的正文子树。视图借用模型；自绘宿主管理自身资源。配置块只创建描述，挂载才启动后台解析与原生输入。
