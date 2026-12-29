# Scoop 终端模拟器

Android 11（API 30）及以上的 ARM64 应用可将 `terminalView(session)` 嵌入 Activity。通过 `attachAndroidWindow` 接入窗口循环后，在 `currentApplicationScope()` 中调用 `TerminalEmulatorSession.start(command)`。[Android 示例](../../examples/android/README.md) 使用 `command(Path.fromString("/system/bin/sh"))` 启动设备上的 shell，并将工作目录设为应用缓存目录。子进程继承应用自身的权限和沙箱限制。关闭窗口时关闭会话。仓库的多标签 demo 和原生剪贴板手动测试使用桌面窗口入口。

`scoop.terminal.emulator` 是纯 Scoop 的 VT 核心。`Terminal.feed()` 接收输出字节并更新屏幕和历史，`encodeInput()` 根据当前模式编码文本、按键、鼠标和粘贴。回包、标题和响铃以值返回，可以在无窗口环境回放测试。

`scoop.ui.terminal` 提供桌面会话和 `terminalView(session)`。在 `Application.runWithAsyncio` 的作用域中调用 `TerminalEmulatorSession.start(command)`，把视图挂到 UI 树。会话通过 `EventLoop.spawnPty()` 启动子进程，按序写入用户输入和 VT 回包。demo 在窗口循环外使用 `withTerminalPtyLoop { application.runWithAsyncio(host) }`，让同一应用的所有会话共用独立的 PTY 线程。嵌入方也可以这样接入。省略外层调用时仍由窗口循环驱动 PTY。视图处理已接受的尺寸、历史浏览、选择、剪贴板和输入法。通过 `session.reading` 读取已提交的不可变画面；需要跨更新保留内容时取得 `session.snapshot()` 并在使用结束后关闭。嵌入方负责调用 `session.close()`，自然退出后可以继续展示最后的屏幕和状态。

会话的公开调用和宿主回调在窗口线程上执行。模型工作线程按队列顺序执行 VT 解析、输入编码、尺寸、主题和宽度切换。窗口发布结果时，工作线程可以继续解析后续输出，最多再保留一个待发布结果和一个执行中的批次。`send`、`setColors`、`setAmbiguousWidth` 都是排队操作，`reading` 反映最近一次已交付的结果。普通操作默认最多保留 1024 项／8 MiB 输入负载，包含正在执行的一项，超出时调用明确失败。PTY 输出单独限制在 128 KiB 和 256 块以内，包括正在处理和发布的批次。每次读取最多 8 KiB，只合并队首连续的输出，单批最多 64 KiB 或 64 块。按键、粘贴和 resize 与输出按同一个队列的顺序执行。选择跟踪也通过队列注册和释放，不等待后台完成一次手势。

会话的 PTY 写入也有独立的字节和条目上限。传入 `writeLimits = TerminalWriteLimits(...)` 可覆盖默认的 8 MiB、1024 个写入位置和最多 8 个共 64 MiB 的粘贴源。慢读子进程会使写入发布等待空间。`session.paste(text)` 预留有序位置，按最多 8 KiB 的块编码 UTF-8，返回句柄可调用 `cancel()`。终端视图中按 Esc 会取消本会话待发送的粘贴。已打开的 bracketed paste 会先写结束标记，再发送后续按键。`session.awaitExit()` 等到尾部输出提交并返回最终状态。

组件支持 Kitty 键盘协议的消歧（标志 1）与重复、释放事件（标志 2），包括按主备屏独立保存、恢复和查询标志。普通文本继续走输入法提交。备用屏的程序可以开启 DEC 1007，将滚轮转换为方向键，启用鼠标报告时优先交给程序。

单次不足 1 KiB 且无积压的小回显立即请求下一帧。大块或连续输出按首批起算的 40 ms 截止时间合并中间排版，队列暂时排空时最多再等 3 ms，最晚仍在原截止时间请求刷新。用户主动滚动、选择和输入法反馈仍请求下一帧。同步输出仍保持其提交边界。闪烁只在有焦点、可见且运行中的视图按需计时，隐藏、遮挡、退出和卸载会取消。辅助功能内容随已接受帧更新。

组件的实现范围和兼容性取舍见 [Terminal 组件改进设计](https://github.com/scoop-lang/scoop-terminal/blob/712f9345cb9491f75777f6af5c62e1258f18cf96/docs/terminal-component-design.md)，验证证据见 [兼容性报告](https://github.com/scoop-lang/scoop-terminal/blob/712f9345cb9491f75777f6af5c62e1258f18cf96/docs/compatibility.md) 和 [实现进度](https://github.com/scoop-lang/scoop-terminal/blob/712f9345cb9491f75777f6af5c62e1258f18cf96/docs/implementation-progress.md)。demo 通过公开的会话和控制器接口组合多标签窗口、历史查找及命令导航。

组件提供 [scoop-terminal terminfo](https://github.com/scoop-lang/scoop-base-cones/blob/main/src/scoop.terminal.emulator/terminfo/README.md)，与 XTGETTCAP 使用同一份能力表。核心也支持 DECRQM、DECRQSS 和字符/设备像素尺寸查询；无窗口使用者通过 `resize(..., pixels = ...)` 提供已接受的像素尺寸，未提供时像素查询报告 0。

Unicode ambiguous 字符默认占一列；创建核心／会话时可传 `ambiguousWidth = TerminalAmbiguousWidth.Wide`，运行中可调用 `setAmbiguousWidth(...)`。切换会提交同步输出并重排主备屏正文及历史，锚点继续指向原文，旧快照保留原策略；备用屏不产生历史，溢出仍按保留范围淘汰。视图接受新布局前，命中和高亮坐标继续使用旧帧。

OSC 52 默认允许写入、拒绝读取，文本上限为 1 MiB。可在创建核心或会话时传入 `TerminalClipboardPolicy(read = true)`，也可禁用写入；这不影响用户主动复制/粘贴。挂载的视图提供本机剪贴板及实际可用的 PRIMARY selection，未挂载时可通过 `start(clipboard = Some(adapter))` 注入 `TerminalClipboardAdapter`。异步读取的完成回调必须回到会话 owner，返回的 `Disposable` 用于取消；默认一秒期限、拒绝或服务不可用都会完成空回复。PTY 写队列为每个读取预留位置，后续回复和用户输入保持顺序。宿主服务错误可通过 `onHostServiceError` 观察。

实现 `TerminalClipboardAdapter.read` 时，完成回调的类型为 `(TerminalClipboardContent?) -> Unit !{Throw<Throwable>}`。`read` 和 `write` 允许抛出异常。适配器需要的其他绑定应由实现自行提供。

`TerminalLine.cells` 是不可变 `List<TerminalCell>`，索引与 `size` 仍描述完整物理网格，尾部空单元按需表示。需要具体数组的调用者使用 `.toArray()`；历史和快照共享冻结内容，编辑时复制受影响行。

OSC 8 通过 `TerminalViewOptions(onLinkActivated = ..., onLinkHovered = ...)` 暴露宿主回调，默认使用 Ctrl+点击（macOS 为 Command+点击）激活。组件保留完整 URI，由宿主决定如何打开。

OSC 133 的 A/B/C/D 标记生成命令块，可从 `reading.commands(start, count)`、`commandAt(anchor)`、`commandsIn(range)` 读取；`reading.text(range)` 读取原文。`TerminalViewOptions(commandSeparators = true)` 开启提示符行顶部的分割线，默认关闭。组件不修改 shell 配置，标记由 shell 或程序发送。

`snapshot.search(query, TerminalSearchOptions(...))` 返回可关闭的分页字面量搜索；调用 `nextPage(maxMatches, scanBudget)`，并检查每个结果的 `status(reading)` 后定位。大小写不敏感使用完整 Unicode casefold；搜索对象拥有独立快照，关闭原快照不会取消查询。组件不包含搜索框。

`session.search(...)` 返回 `TerminalAsyncSearch`，在窗口 owner 的协程中调用挂起的 `nextPage()`；实际扫描在独立 worker 上进行，每页最多 65536 个步骤／1024 个结果，每 4096 步检查取消。取消协程或查询会释放其快照，迟到结果不交付；会话关闭等待查询退出并回收 worker。控制器的 `reveal(match, alignment)` 检查结果版本，等待相应的 Accepted 帧后完成；`rectsFor(match)` 返回可见矩形及帧版本。`setSearchHighlights(matches, active)` / `clearSearchHighlights()` 只更新绘制层，不改变文本样式或创建外围 UI。`SearchContentChanged` 通知已提交文本变化，宿主可检查旧结果或重新查询；它不表示全部旧结果已经失效。

可创建 `TerminalViewController(session)`，用 `terminalView(session, controller = Some(controller))` 挂载。控制器提供 `select(range)`、`selectAll()`、`clearSelection()`、`scroll(lines)` 和 `copySelection(options)`；`onChanged` 通知滚动、选择变化及覆盖失效。显式控制器在视图卸载后由应用关闭，未传控制器时由视图管理。所有调用仍在会话 owner 上执行。

视图支持双击按 Unicode 词选择、三击按逻辑行选择、Shift 扩展、Alt 矩形选择和越界拖动自动滚动。`TerminalViewOptions.additionalWordCharacters` 可增加路径／标识符字符。主备屏分别保留滚动与选择；矩形在重排后仍按原各行文字范围复制。`TerminalCopyOptions(trimPadding = false)` 可保留网格补齐空白，默认只去掉这些补齐格，始终保留显式输出的空格。

视图收到文字提交、输入法预编辑、终端按键或粘贴时清除当前选区，并停止选区拖动及自动滚动。复制快捷键和单纯修饰键保留选区；后台输出不触发这项输入行为。

文字缓存持有独立字体副本，按 LRU 局部淘汰；默认最多 1024 项、16 MiB 估算权重。正在展示的帧独立持有其排版引用，淘汰不会关闭帧仍需使用的资源；字体来源更新或关闭后，旧帧的延迟光标排版仍使用原字体。

`TerminalAppearance.ligatures` 默认为 `TerminalLigatures.Enabled`，也可设为 `Disabled` 或 `AtCursor`。后者将光标所在字素与相邻文字分开排版，其他 run 继续复用。`fontFeatures` 接受 OpenType 特性；Disabled 会覆盖 `liga`、`clig`、`calt`、`dlig` 为 0，其他显式特性仍保留。连字只改变字形，复制、搜索、命中和光标继续使用终端列；不满足逐列 caret 校验的文本退回逐字素绘制。

桌面 session 默认启用 Sixel 和 Kitty 静态图片，PNG 使用后台 CPU decoder；可通过 `start(graphics = TerminalGraphicsSupport())` 关闭图形。无窗口核心默认关闭图形，嵌入方具备图片绘制能力时显式开启，并提供已接受的设备像素尺寸，PNG 另需注入 `TerminalImageDecoder`。

Sixel 支持私有／共享调色板、透明背景、像素比例、80／1070／8452 模式和能力查询。Kitty 支持 direct mode 的 RGB／RGBA／PNG、Base64 分块、Zlib、静态放置／删除／查询、源裁剪及 z 图层；图像后的文字与光标查询按同一 VT 流处理。`U=1` 虚拟放置支持用 U+10EEEE 单元格显示图片，前景色、下划线色和附加符号编码图像 ID、放置和行列。来自 tmux 的文字重绘使用同一渲染路径。文件和共享内存 transport、动画、relative placements 与 f=8/16 仍超出静态图形范围。PNG 只向 codec 传递像素／颜色 chunks，保留有界 ICC 配置；文字和 EXIF 不展开，方向遵循 IHDR 像素网格。

`reading.images` 提供图片和 placement；跨更新使用时保留快照或调用 `images.retain()`，上传区域由 `image.pixels(region)` 返回独立租约。视图仅准备与可见区域相交的块：Sixel 复用 64×64 索引块，RGBA 使用 254×254 正文加一像素采样邻边，原生图片最大 256×256，按 LRU 管理原生图片，默认 128 MiB 估算预算、4096 个缓存条目和每帧 8192 次 tile 准备。`TerminalViewOptions.imageCacheLimits` 调整这些上限，`onImageError` 接收每帧首次准备失败；失败的 placement 整体跳过，文字继续绘制。预算包括仍被旧帧持有的原生图片，缩小预算不会强制关闭它们。自然退出保留图片；显式关闭核心／session 释放其图片所有权，已取得的快照或原生绘制帧仍独立存活。`reading.withoutImages()` 可只保留文本和元数据。


## 开发

在 `src/scoop.ui.terminal` 目录使用已安装的 Scoop。模拟器从 registry 解析，原生测试辅助 Cone 位于 `test-native`。Windows 的命令名为 `sco`。

```sh
scoop test --release .
scoop build --release --examples
scoop test --release --example demo
scoop run --release --example demo
```

在 `--` 后传入可执行文件和参数可以覆盖第一个标签的命令。

在 macOS 或 Linux 的终端前台运行 `python3 tools/benchmark_cat.py 文件路径`，可分别测量 `cat` 退出和收到光标位置回复的耗时。要测量命令发出到末帧接受的时间，在组件目录运行下列测试，并把 `SCOOP_TERMINAL_CAT` 设为测试文件的绝对路径。

```sh
scoop test --release --example demo --ignored --filter windowCat --nocapture
```

## 多标签 demo

标题栏的 **+** 打开默认 shell，下拉菜单可选其他配置、搜索历史、跳到上一条命令、复制上次输出或打开配置文件。每个标签独占 PTY、控制器和搜索状态。切换后，后台程序继续运行。退出码显示在终端底部，最后一屏仍可选择和查找，点「重新启动」可重新打开同一配置。

标题栏采用 Windows Terminal 风格的圆角标签和紧凑操作按钮。macOS／支持 Desktop Acrylic 的 Windows 使用 Scoop 系统窗后毛玻璃，其他平台使用实色背景；菜单使用 Scoop UI 玻璃材质。应用入口与窗口共用已绑定的主题，菜单关闭后恢复当前终端或查找框的输入焦点。

| 操作 | 快捷键 |
| --- | --- |
| 新建、关闭、查找 | Ctrl+Shift+T、W、F。macOS 也支持 ⌘T、⌘W、⌘F |
| 切换到下一个、上一个标签 | Ctrl+Tab、Ctrl+Shift+Tab |
| 选择第 1 到第 9 个标签 | Ctrl+Alt+1 到 9 |
| 下一个、上一个搜索结果 | 查找框中按 Enter，或按 F3、Shift+F3 |
| 关闭查找并回到终端 | Esc |

搜索覆盖当前缓冲区和保留的历史，默认忽略大小写，新输出会刷新结果。每次最多显示 2000 处匹配，达到上限时计数带 `+`。

### 配置文件

demo 首次启动时自动创建含字体、OpenType feature、外观和历史参数的 JSON，并保留平台默认的 shell 列表。下拉菜单中的「打开配置文件」可直接编辑它。Unix 默认路径为 `${XDG_CONFIG_HOME:-$HOME/.config}/scoop-terminal/settings.json`，Windows 为 `%LOCALAPPDATA%\scoop-terminal\settings.json`。可通过 `SCOOP_TERMINAL_CONFIG` 指定其他路径。重启 demo 后读取修改；已有文件不会被默认配置覆盖。

`profiles` 定义可选 shell。`name` 是唯一名称，`command` 是可执行文件和参数组成的数组，省略时启动系统 shell。`startingDirectory` 可使用绝对路径或相对于配置文件的路径。`defaultProfile` 指定 **+** 打开的配置。全局可设置 `fontFace`、`fontSize`、`fontFeatures`、`foreground`、`background`、`historySize` 和 `term`。Unix 自动探测已安装的 `scoop-terminal` terminfo，找不到时使用 `xterm-256color`。[示例配置](examples/demo/settings.example.json)

`fontFace` 使用已安装字体的 family 名称；要显示连字，选择 Cascadia Code、Fira Code 等支持连字的字体。`fontFeatures` 是 OpenType tag 到非负整数的对象，例如 `{"liga": 1, "calt": 1, "ss01": 1}`；每个 tag 是四个可打印 ASCII 字符，`1` 开启、`0` 关闭，部分 feature 允许其他选择值。核心默认允许连字，demo 直接通过 feature 控制，不另设 `ligatures` 开关。Fira Code 的编程连字主要使用 `calt`；要关闭全部连字，可将 `liga`、`clig`、`calt`、`dlig` 都设为 `0`。无效配置会保留文件并在窗口中提示使用了默认设置。

### Shell 集成

需要命令导航和复制上次输出时，在 Bash 或 Zsh 的启动文件中用 `source` 加载对应脚本，例如在本目录中可直接运行以下命令。脚本只在 `TERM_PROGRAM=scoop-terminal` 的交互式 shell 中启用，用 OSC 7 上报工作目录，用 OSC 133 上报提示符、输出边界和退出码。

```sh
# Bash
source "$PWD/shell-integration/scoop-terminal.bash"

# Zsh
source "$PWD/shell-integration/scoop-terminal.zsh"
```

写入自己的启动文件时请使用脚本的绝对路径。Bash 4.4 及以上使用 PS0，较早版本使用空闲的 DEBUG trap。可通过 `python3 tools/test_shell_integration.py` 运行交互回归。

创建原生 `Application` 的测试使用 `@Test(useProcess = true)`，每个用例在独立进程中运行；无需将多个窗口场景合并为一个测试。普通核心／离屏 UI 用例继续共享测试进程。Windows 安装工具链的主驱动名称为 `sco.exe`。
