# Scoop 窗框、区域与系统交互规范

本文补充 [window 规范](SCOOP-WINDOW-SPEC.md)，落实[桌面设计第 7～8 节](../desktop-ui/DESIGN.md)。公共值不依赖 graphics、Surface 或 UI；三者只负责把自己的已接受布局转换成这些值。

## 1. 窗框模式与实际几何

已打开的桌面窗口通过 `Window.frameCapabilities` 查询当前后端的窗框能力。该属性与 `ActiveApplication.desktopCapabilities().frame` 返回相同字段，只调用窗框查询。它与其他窗框操作同样要求 owner 线程。

`WindowFrame.System(WindowContentMode.Standard | Extended)` 由平台宿主绘制装饰；`WindowFrame.Client` 由应用绘制，应用也可以完全不绘制标题栏。创建属性 `frame` 默认 System(Standard)，运行中使用 `setFrame`。删除 decorations／setDecorations；macOS TitlebarOptions 只保留 transparent、titleHidden，fullSizeContent 合并为 Extended，不保留双轨配置。resizable、buttons、transparent、level 继续独立工作。

GTK 的 Client 模式隐藏 AdwHeaderBar，保留现有内容 widget 和 renderer。创建属性 `clientOutline` 默认为 `WindowClientOutline.None`，去掉装饰和宿主默认的最小窗口尺寸。`Platform` 保留 GTK 圆角、缩放边缘和可单独关闭的系统阴影，应用自绘标题栏和边框。`setClientOutline` 在运行中切换，经过 System 再切回 Client 时沿用选择。`frameMetrics.clientOutline` 返回当前生效的策略。

Extended 保留系统按钮，让内容进入标题栏：AppKit 使用 FullSizeContentView，Win32 使用 NCCALCSIZE／DWM 原生按钮，GTK 使用 AdwToolbarView 的内容延伸。不能实现的后端或具体组合返回 Unsupported，不悄悄替换模式。

`Window.frameMetrics: WindowFrameMetrics?` 返回已配置窗口的实际 frame、相应 WindowMetrics、contentLayout（不被宿主标题栏占用的内容矩形）、systemButtons（Close／Minimize／Maximize 的真实占用矩形）和 visibleBorderThickness（未知为 None）。所有矩形均为内容左上角逻辑坐标；Standard 下按钮可能在内容之外。GTK 未分配、DWM 尚未给出按钮几何时，未知字段为空；不得填入常量标题栏高度或虚构按钮宽度。WindowEvent.FrameChanged 通知需要重新读取几何，GeometryChanged 仍描述内容尺寸与 DPI。

GTK 通过 `Window.frameState` 报告平铺状态、平铺边、可缩放边、挂起状态、窗口菜单、全屏、启用按钮及两侧顺序。GTK 4.20 起读取可用的 GdkToplevel capabilities，早期版本按窗口属性和已知状态判断。不提供该快照的后端返回 None。FrameChanged 也通知状态和桌面按钮布局变化。只有 frameRevision 改变时，Surface 才因该事件撤销已发布的区域。

Win32 Extended 在计算安全内容区域时，必须计入实际可见系统按钮的占用；自定义客户区后，WM_GETTITLEBARINFOEX 的整体标题栏矩形可能退化到客户区上沿，不能据此忽略仍位于客户区内的按钮。标题栏与按钮均无有效几何时 contentLayout 为空。

Win32 当前的 HWND 宿主不组合 Extended 与非空原生菜单栏：HMENU 的非客户区位置仍包含标准标题栏，不能通过上移矩形客户区将两者放到同一块区域。有非空菜单栏时 setFrame(Extended) 返回 Unsupported，保留原模式；Extended 窗口附着非空菜单栏或向已附着的空栏添加条目也返回 Unsupported。空菜单栏不占据菜单行，允许作为 UI 应用默认菜单的显式空覆盖。调用者先撤去菜单栏或切回 Standard／Client，再执行另一请求，不隐式替换模式。

`Window.frameRevision: ULong` 是原生窗框／区域配置的短期版本快照。在同一窗口原生尺寸、DPI、窗框或内容偏移失效时，先更新该值并撤销旧区域，再排队 FrameChanged；即使通知尚未派发，值已反映失效。Surface 在采集和发布区域之间比较它，避免绘制回调内切换配置后重新发布旧几何。读取不重新计算按钮布局，只提供同一窗口内的相等比较，不用作跨窗口身份或持久版本。

完成全屏切换时，原生窗框及区域失效并发送 FrameChanged。再次读取 `frameMetrics` 得到实际布局与按钮占用，读取 `isFullscreen` 得到当前状态。全屏请求见[窗口规范第 4.4 节](SCOOP-WINDOW-SPEC.md#44-全屏)。

`DesktopCapabilities.frame` 分别声明 client、extendedContent、systemResizeEdges、beginMove、beginResize、windowMenu、windowRegion、inputRegion、ignoreMouse、shadow、resizeHitRegions、systemButtonHitRegions、clientOutline、requireInputRegion。它描述后端提供的操作，具体窗口状态仍会影响请求；不表示 WM 已接受异步请求。

## 2. 原生外观

`setShadow(WindowShadow.System | None)` 只请求系统阴影；它不绘制应用阴影。后端不能独立控制时返回 Unsupported。透明背景与阴影互不隐式覆盖；AppKit 同步窗口 opaque 与现有 CAMetalLayer，renderer 不继续使用创建时的旧值。

系统窗后毛玻璃的 capability、可选创建偏好与原生配置见[window 规范 §4.5](SCOOP-WINDOW-SPEC.md#45-系统窗后毛玻璃)。blur 与 transparent 保持独立意图；AppKit／Win32 根据当前已安装效果同步宿主透明状态，关闭恢复原透明设置和当前窗框／全屏所需配置。Win32 的客户区边距由这一组合决定；切换 frame、全屏和 transparent 不能清掉仍安装的系统背景。普通窗口底色承接 renderer 的透明区域，效果不可用时不留下额外透明或窗框变更。

platform.windows 提供 `WindowsFrameCapabilities` 与独立的边框色、标题栏色、文字色、圆角偏好 setter。颜色为 Default／None（仅边框）／Rgb，圆角为 Default／Square／Round／SmallRound；按实际 DWM attribute 探测，不用主题名或 OS 字符串猜测。不支持的 attribute 返回 Unsupported，native 状态转换不能将它变成正数错误码。DWM 边框宽度只查询，不提供任意宽度 setter。透明／region 等组合是否实际使用圆角由系统决定。

## 3. 自有区域

`WindowRegion(rectangles: Array<LogicalRect>)` 保存 Scoop 的不可变 Array 值；发布时 native 复制所需数据。矩形要求有限、非负尺寸且终点可表示；零面积不覆盖任何点。原生量化使用左／上 floor、右／下 ceil，再与可表示的 native 坐标范围核对。窗口内容坐标到外框／GtkNative surface 的转换由后端负责。

`setWindowRegion(region?)` 控制原生 bounding region，可能同时裁剪外观与输入；`setInputRegion(region?)` 只控制输入覆盖；`setIgnoreMouse(Boolean)` 控制整窗忽略鼠标。None 恢复默认，Some(empty) 表示空区域，二者不可混淆。Win32 SetWindowRgn 只实现前者，不将 HTTRANSPARENT 声称为跨进程穿透。AppKit 没有公开任意独立输入形状时明确 Unsupported；其 ignoresMouseEvents 提供整窗穿透。GTK 使用 GdkSurface.set_input_region，转换包含真实标题栏、菜单栏、阴影与 native surface 偏移。

GTK 在布局结束后、提交前恢复有效的输入覆盖。尺寸、DPI、窗框配置或内容偏移失效时撤销旧区域，应用按新几何重发。默认回到宿主输入区域。创建时启用 `requireInputRegion` 后，首帧前、清除或失效时都使用空输入区域，直到设置有效区域。整窗 ignoreMouse 优先，关闭后恢复当前区域。

Wayland 用预乘 alpha 透明像素定义外观，配合输入区域形成异形窗口，windowRegion 能力为 false。X11 具备 SHAPE 扩展时还支持 bounding region，按实际 surface 比例转换成设备像素。没有合成器时可以用硬裁剪，无法保留软阴影。

`setHitRegions(Array<WindowHitRegion>)` 发布 Client／Caption／Resize(edge)／SystemButton(role)；每项含 WindowRegion。原生按钮保留区域优先，其余按发布顺序先命中者优先，未命中为 Client。全部数据复制到 native，OS 回调只读取快照；不回调 managed layout。禁用缩放／最大化时不产生 resize 命中。后端没有对应原生命中能力时，对该角色返回 Unsupported，不接受后再忽略。

Win32 SystemButton 命中映射 HTMINBUTTON／HTMAXBUTTON／HTCLOSE；系统执行动作，managed 不再收到一次普通点击。WindowEvent.FrameButtonChanged(role, hovered, pressed) 提供真实非客户区反馈，离开、失焦、撤销区域时清除。系统按钮权限继续受 WindowButtons 控制。

Client／Extended 的按钮位置不一定符合 DefWindowProc 的标准标题栏追踪区域。Win32 后端在非客户区按下后捕获鼠标，按实际命中更新反馈，仅在同一按钮内释放且按钮仍启用时发送一次对应 WM_SYSCOMMAND；最大化按钮按当前窗口状态选择最大化或还原。移出后释放、丢失捕获、失焦、取消或撤销区域均不执行动作，不进入阻塞的默认按钮追踪循环。内容重绘重新发布完全相同的命中区域不撤销正在进行的按钮交互。

Extended 最大化时，客户区裁到显示器工作区可能使 DwmDefWindowProc 不再返回按钮命中。此时仍按 WM_GETTITLEBARINFOEX 的实际可见按钮矩形保留系统角色，先于应用发布的 Client／Caption／Resize 区域；不能把可见的还原／最小化／关闭按钮当作普通内容。

视觉 Path 与上述二进制 region 不等价。graphics 显式利用现有 Skia region 栅格化得到矩形集合；Surface／UI 只有在实际帧 Accepted 后发布最终变换／clip 下的区域。Discarded 不发布候选。需要输入匹配形状的组件在缺少能力时失败；降级为矩形输入须由调用方明确选择。

## 4. 系统移动、缩放与窗口菜单

`beginMove()`、`beginResize(WindowResizeEdge)`、`showWindowMenu()` 必须在此窗口当前真实输入事件的 handler 内调用。窗口库保留该事件的 NSEvent／GdkEvent 或 Win32 消息上下文，派发结束即失效；业务 post、timer、构造的 PointerEvent 不产生有效上下文。无上下文抛 InvalidState，后端不支持返回 Unsupported。无需向应用暴露 serial 或引入额外凭据。

请求返回 Requested；它表示已把有效请求交给原生系统，不保证 WM 完成移动／缩放。可能进入嵌套原生循环的操作在 handler 和 session pump 退栈后执行；队列持有必要窗口及事件使用，关闭时取消尚未执行的请求，释放发生在真实使用结束之后。原生嵌套循环继续推进既有 I/O／有限事件批次，不递归进入同一个 managed pump。

系统接管时以 PointerCancelReason.SystemOperation 结束旧按下序列，后来的释放不得触发残留 click。AppKit 使用 performWindowDragWithEvent，公共 beginResize 在无公开等价 API 时 Unsupported；这与 AppKit 自带窗口边缘缩放能力分别报告。GTK 调用 GdkToplevel 的 begin_move／begin_resize／show_window_menu，使用原事件 device、时间、surface 坐标，由 GDK 保持 Wayland serial。Win32 使用系统 move／size／menu 与实际非客户区语义。

GTK 的 Caption 命中区支持触摸拖动，双击、右键和中键按桌面标题栏偏好执行。自定义交互区在原始按下事件中调用 `performTitlebarGesture`。缩放操作检查当前可用边，角必须同时允许两个相邻方向。

## 5. 验证

普通值与 API 行为在 window Cone 测试；native helper 仅用于驱动和观察实际系统行为。覆盖模式切换保留内容宿主、输入／bounding 区域默认与空集、负坐标及 DPI、配置变化撤销、真实按钮几何、命中优先级和取消序列。Surface 另验证透明 renderer 与 Accepted／Discarded 提交。Windows SSH 只构建完整 GUI 用例并运行无需桌面的测试；真实交互留桌面会话验收，记录不得将二者混淆。
