# Markdown editor

使用 Scoop 内置 Markdown 库构建的桌面写作示例。界面参照 Typora：默认所见即所得，正文在宽窗口中居中，最大宽度 860 个逻辑单位，滚动视口占满编辑区，滚动条位于编辑区右边缘；顶部保留文稿名、修改状态和必要操作，大纲与格式栏按需展开。底部的轻量模式菜单可切换源码、所见即所得和双栏。

## 运行

安装包含 GUI 与 Markdown 内置库的工具链后，从 Scoop 仓库根目录运行：

```sh
scoop run src/scoop.ui.markdown/examples/editor --release
scoop run src/scoop.ui.markdown/examples/editor --release -- /absolute/path/document.md
```

维护者更新内置库后，按 [sysroot 准备说明](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/scripts/README.md)显式准备当前开发 sysroot，并让 `SCOOP_SYSROOT` 指向该目录。普通应用消费已经准备的库，不在启动时重建系统库。

文件对话框和菜单遵循系统窗口行为。应用跟随窗口报告的明暗外观，并通过普通 ThemeSource 与 UI 偏好更新样式；改变主题或宽度保持编辑器、选区、滚动与历史。标题栏、状态栏和大纲分别观察自身状态，光标移动和后台标题更新不重建整个页面描述。

## 写作操作

| 入口 | 操作 |
| --- | --- |
| 顶部大纲按钮 | 显示内建 Tree 标题大纲，按真实层级展开／折叠和导航 |
| 顶部查找与更多菜单 | 全文查找／替换、行列定位、自动换行、折叠、格式化与 HTML 导出 |
| 底部模式菜单 | 源码、所见即所得、双栏；模式切换保留当前文稿与历史 |
| 显示格式工具 | 显示标题、粗体、斜体、删除线、代码和更多结构操作 |
| 原生正文菜单 | 文字格式、标题、引用、列表、代码和标准剪贴板操作 |
| 文件与窗口菜单 | 新建、打开、最近文件、保存／另存、关闭和文稿窗口切换 |

macOS 常用快捷键为 Cmd-N／O／S／Shift-S／W／Q；Cmd-F 查找，Cmd-Alt-F 替换，Cmd-G／Shift-G 前后匹配，Cmd-L 定位。Cmd-B／I／Shift-X／E 控制粗体、斜体、删除线和行内代码，Cmd-0／1…6 转换段落／标题。Cmd-Alt-1／2／3 切换模式。其他桌面目标使用对应的主修饰键。

大纲初次显示展开全部标题分支，展开器可单独折叠，点击标题跳转并恢复正文焦点。大纲使用 Tree 的虚拟化与键盘导航，窗口保留滚动和展开状态；移动光标只更新当前标题高亮，标题索引未变化时复用树数据。后台解析期间旧标题继续显示，当前索引就绪前停用跳转。

富文本支持原生组合输入、方向选区、跨样式与跨块编辑。Enter 延续列表或拆分段落，列表 Tab 调整层级，表格 Tab 导航并按需新增行；结构和格式操作与原生文字输入共享撤销历史。启用写作快捷方式后，段首标题／列表／引用前缀和闭合行内强调／代码立即转换，撤销可以恢复触发前状态。

源码显示物理行号与 Markdown、代码高亮，可开关折行，并保留原始文件的换行和语法拼写。代码、公式、图片与扩展可原位展开源码，修复临时损坏的语法后继续显示。双栏按原文稿位置同步滚动，可将右侧设为只读。

## 文稿、链接和附件

每个窗口持有独立文稿。打开文件优先复用未修改的空白窗口，相同文件会定位已有窗口。保存冲突和未保存关闭使用原生确认；另存、取消和读取失败保留当前内容。定时恢复草稿用于恢复实际未保存的编辑。

最近文件位于 macOS 的 `~/Library/Application Support/Scoop Markdown Editor/`、Windows 的 `%LOCALAPPDATA%/Scoop Markdown Editor/` 或 Linux 的 `$XDG_STATE_HOME/scoop-markdown-editor/`。窗口关闭及清理失败沿正常应用退出流程报告，排查时可在 Scoop 构建／运行命令中启用 `--enable-stack-trace`。

预览激活链接或富文本主修饰键点击链接使用该处真实源文稿 URI；相对 Markdown 文稿在应用中打开，内部锚点使用导航，普通外部链接交给系统。拖入图片或粘贴截图由示例的附件逻辑写入资源目录，再用同一事务插入目标。链接／图片面板提供标签或替代文字、地址和标题，取消不改变文稿。

富文本粘贴按存在性优先 Markdown、HTML、普通文本，空的高优先级内容不回退；HTML 转换不重建网页布局，无法表示的结构保留原 HTML。源码默认原样插入。HTML 导出使用 `ParsedMarkdown.toHtml()`／`writeHtmlTo()`。

可选图像工具由调用方配置：

```sh
scoop run src/scoop.ui.markdown/examples/editor --release -- \
  /absolute/path/document.md --mermaid /path/to/mmdc
scoop run src/scoop.ui.markdown/examples/editor --release -- \
  /absolute/path/document.md --mathjax /path/to/node /path/to/@mathjax/src /path/to/rsvg-convert
```

普通 PNG／JPEG 使用本地文件适配；Mermaid 和数学适配的输入、更新与基线合同见[图像说明](../../IMAGES.md)。工具不在普通应用构建时安装或探测。

## 打包和验证

应用的包标识、图标与许可由 `Bundle.toml` 管理。可以先 release 构建，再对得到的可执行文件运行 `scoop bundle`；macOS 本地示例使用 `--format app`。完整包命令见[Bundle 工具](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/tooling/scoop-bundle/README.md)。

同 Cone 测试验证参数、文稿、最近文件和保存事务；`tests-cones/window` 使用公开组件和实际 macOS 窗口验证写作、模式切换、稳定挂载、文件链接、附件、格式和异常退出。原生像素检查需要维护 sysroot 中配套的 Skia 开发头。验证过程保留真实输入和工具，使用 release；本轮只要求本机验证。

Markdown 组件的公共配置与生命周期见[库文档](../../README.md)，接口合同与性能结果见[UI 规范](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/specs/SCOOP-UI-MARKDOWN-SPEC.md)和[性能记录](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/ui/markdown/PERFORMANCE.md)。
