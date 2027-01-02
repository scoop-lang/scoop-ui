# 文件、会话与语音控件

从 `scoop.ui.component` 0.2.2 开始可直接组合这些控件。示例导入 `scoop.ui.*` 和 `scoop.ui.component.*`。将模型保存在组件实例上，在 `render()` 内读取模型并构造视图。完整页面见 [Gallery 的文件与会话示例](../../src/scoop.ui.component/examples/shadcn/src/extra_chat.scoop)和[录音示例](../../src/scoop.ui.component/examples/shadcn/web/audio/voice.scoop)。

## 文件选择

```scoop
val files = DropZoneState([".pdf", "image/*"], 5242880L, 3L)
val zone = dropZone(files) {
    this.label = "放入文件"
    this.description = "最多三个文件，每个不超过 5 MiB"
    this.choose = "浏览"
    this.preview = Some { file -> label(file.name) }
}
```

- `add` 按文件标识去重，逐个验证类型、大小与数量，返回新增文件数。已有条目和新条目共用数量限制。读取 `files` 和 `rejected` 查看结果。`remove(id)` 删除指定文件，`clear()` 同时清空错误。
- 桌面拖入文件时读取路径和元数据。类型规则可使用扩展名，使用媒体类型时由 `mediaType` 回调提供映射。接入宿主文件对话框时设置 `onChoose`，选定后调 `addPaths`。显示层的筛选不能替代服务端校验。
- Web 端默认提供浏览器文件选择和拖放。画布的 `scoopfiles` 事件包含 `detail` 数组，元素有 `id` 和浏览器 `File`。事件发生在筛选前，应用可以按同一标识暂存句柄，只处理被 `files` 接受的文件并及时释放引用。控件仅在 Scoop 端保留元数据，不读入整个文件，也不自动上传。
- `nativeSelect(label, binding, choices)` 的 Web 按钮打开浏览器 `<select>`。原生弹出选择列表不可用时，仍可操作对话框内的选择框。其他平台沿用 `select`。必填、禁用、描述和错误信息由构造块配置。

## 消息与队列

```scoop
val draft = PromptInputState(maximumQueue = 4L)
val composer = promptInput(draft, { request ->
    println(request.text)
    true
}) {
    this.placeholder = "输入消息"
    this.sendLabel = "发送"
    this.queueLabel = "加入队列"
}
```

`send` 返回成功后清空本次草稿。拒绝时保留内容。设置 `busy` 后，新的消息会连同文件、模型与推理强度一起排队。任务结束时由应用调用 `sendNext`，发送失败的队首消息继续保留。可通过 `cancel` 取消单项。输入法组字期间不会提交。用 `insertToken` 在选区插入文本，用 `promptSuggestion` 展示可选提示语。

`modelSelector` 通过 `ModelSelectorState` 维护搜索和每个模型独立的强度选项。模型列表来自应用。标题、提供方、标识和说明均可检索。提交前把所选模型和 `effort(model)` 的结果交给输入框。

| 用途 | 控件 |
| --- | --- |
| 切换会话、显示加载状态 | `chatListView`、`chatLoader` |
| 复制、重试、评价、追加命令 | `chatMessageActions` |
| 引用与展开 | `chatSource`、`chatSources` |
| 分步进度、问卷审批 | `agentProgress`、`approvalCard` |
| 工具参数、结果和错误 | `chatTool` |
| 过程说明与动态文字 | `reasoning`、`textShimmer` |
| 可选择、复制的代码 | `codeBlock`。内置轻量词法着色，可以用 `highlight` 提供着色结果，或用 `renderCode` 替换正文 |

审批的 `Denied` 回调不会提交问卷。工具调用、打开引用、执行操作和重试都由应用处理。任务或推理过程默认运行时展开、结束时折叠，用户手动切换后尊重其选择。

## 组合一轮对话

从 0.2.6 开始，消息组 `messageGroup` 的默认间距取主题的 `spacing.medium + spacing.small`，气泡组 `bubbleGroup` 取 `spacing.medium`。步骤组 `traceGroup` 的行首图标和竖线共用一列，行间默认不留空隙。显式设置的 `spacing` 在切换主题时保持不变。

消息标题和页脚默认与正文表面齐边，设置 `captionInset` 可增加缩进。静态内容和可点击内容为焦点框预留相同的空间。将自己的工具栏与会话内容并排对齐时，可用 `theme.surfaceMetrics(direction = scope.layoutDirection).focusOutset` 计算可见边缘。若列表使用覆盖式滚动条，还要给滚动条留出 `theme.scrollbarMetrics().thickness` 的空间。

问卷和代码块使用主题的 `SurfaceKind.Elevated` 卡片几何。问卷用普通表面、按钮和输入框三者中最大的焦点外扩量，保证题干、选项、输入框和操作区对齐。单选与复选标记分别使用 `radioMetrics()` 和 `checkboxMetrics()` 的建议尺寸。应用可以在 Gallery 的 **Conversation app** 中切换主题检查效果。

```scoop
val prompt = message({ align ->
    bubble("如何让预览只读？") {
        this.align = align
        this.variant = BubbleVariant.Muted
    }
}) { this.align = MessageAlignment.End }
val answer = bubble("将编辑器状态设为只读。") { this.variant = BubbleVariant.Ghost }
val code = codeBlock("editor.readOnly = true", "Scoop")
val file = attachment("review.scoop")
val turn = messageGroup {
    this.marker("今天") { this.variant = MarkerVariant.Separator }
    this.add(prompt)
    this.traceGroup {
        this.traceLine("已查看两个文件")
        this.traceLine("已核对编辑器配置")
    }
    this.message(answer)
    this.add(code)
    this.item(file) { this.align = Some(CrossAlignment.Start) }
}
```

`attachmentGroup` 负责多文件横向滚动。问卷可作为独立的 `TranscriptItem` 放在消息之后，使用稳定的键让 `scrollToMessage` 直接定位。标题、选项和操作区已包含内边距。完整示例见 [Conversation app](../../src/scoop.ui.component/examples/shadcn/src/app_conversation.scoop)。

### 自定义代码正文

`CodeBlockBuilder.renderCode` 接收原始字符串、语言和当前 `Theme`，返回一个 `View`。例如，桌面 Gallery 将正文交给应用提供的 `reviewCode` 函数。

```scoop
val preview = codeBlock("editor.readOnly = true", "Scoop") {
    this.renderCode = Some { source, _, theme -> reviewCode(source, theme) }
}
```

设置 `renderCode` 后，正文的选择、滚动、尺寸和资源释放由返回的视图负责，组件保留语言栏、复制按钮和背景。复制始终使用传给 `codeBlock` 的原文，包括空格和换行符。省略 `renderCode` 时，内置的可选中文本使用 `highlight` 或默认着色。两者同时提供时只调用 `renderCode`。

[桌面适配器](../../src/scoop.ui.component/examples/shadcn/platform/desktop/conversation_code.scoop) 使用 `scoop.ui.editor` 的只读编辑器。[回复示例](../../src/scoop.ui.component/examples/shadcn/src/conversation_answer.scoop) 在应用层解析 Markdown 段落和围栏代码块。组件库本身不依赖编辑器或 Markdown 解析器。

## 语音与播放

`waveformPeaks` 将指定 PCM 采样区间转换为归一化峰值。对交错双声道，采样数等于帧数的两倍。`waveform` 的 `position` 范围是 0 到 1，`audioPlayer` 的时长和播放位置单位是秒。绑定 `playing` 驱动播放器，周期性写回实际消费帧对应的位置，用户拖动后用 `onSeek` 更新音频流。

`micSelector` 接受设备、选中标识、静音状态和电平。`voiceVisualizer` 可传入实时峰值。桌面和浏览器 Gallery 通过 [scoop.audio](https://github.com/scoop-lang/scoop-base-cones/tree/main/src/scoop.audio) 0.2.1 演示输入、读取 PCM、回放和释放资源。浏览器录音需要 HTTPS 或 localhost，只有点击录音才请求权限。

`speechInput` 把录制、转写、取消和失败的状态交给应用。启动时获得本次录音的标识，转写完成后用同一标识调用 `complete` 或 `fail`。取消后迟到的旧回调会被忽略。应用负责关闭设备和取消识别任务。Gallery 只在内存中录音并回放，不连接语音识别服务。移动宿主提供控件预览。
