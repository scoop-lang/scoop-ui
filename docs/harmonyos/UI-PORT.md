# 鸿蒙 UI 移植验证

本文保留正式 target 建立前的图形实验记录。当前 main 已包含独立 HMOS target、C++ / unwind / SDK 链接与二十七库基础；后续 UI 工作以[正式 UI 移植方案](UI-PLAN.md)为准，其中补充了基于正式 target 的 VSync 线程、epoll 主循环接入和系统字体配置实测。

2026-11-29，在 `codex/harmonyos-validation` 分支继续验证；编译器基线为 `3948d410f1c00fb0d342f776e2bd41f3e17db173`。

**现有 Scoop 图形与文字库已在普通 HarmonyOS HAP 中显示并响应触摸，自绘 UI 的原生承载路径可行。完整的 `scoop.ui` / `scoop.ui.component` 尚未移植：本次计数区域使用实验中的命中逻辑，没有运行 `UiHost` 或现有 `Button`。** [复现步骤与源码](https://github.com/scoop-lang/scoop/blob/main/spikes/harmonyos/ui/README.md) · [命令行基础验证](https://github.com/scoop-lang/scoop/blob/main/docs/harmonyos/VALIDATION.md)

## 已运行的承载链

ArkTS `UIAbility` 管理生命周期，`XComponent` 的 SURFACE 模式提供原生窗口。C++ 宿主创建 EGL / GLES 3 上下文，加载 Scoop `native-app` 共享库，经已有的 `scoop_app_init` 和 `foreignCallback` 进入 Scoop。Scoop 使用现有 `scoop.graphics`、`scoop.graphics.text` 的公共源码、Skia 胶水和排版实现；实验只增加借用当前 EGL 上下文和读取字体的适配。

```mermaid
flowchart LR
    A[ArkTS UIAbility / XComponent] --> B[原生宿主：生命周期与触摸]
    B --> C[Scoop native-app / foreignCallback]
    C --> D[scoop.graphics / graphics.text]
    D --> E[Skia / HarfBuzz / ICU]
    E --> F[EGL / GLES / OHNativeWindow]
    C --> G[scoop.charset / Rust OHOS staticlib]
```

系统拥有应用主循环。宿主在 Surface 创建时初始化 Scoop，在持有当前 EGL 上下文的线程上绘制和释放图形资源。模块及其函数表保留到进程退出，普通前后台切换保留 Scoop 状态。这里沿用已有 native-app / FFI 契约，没有引入新的编译器入口。

## 实测结果

使用本机 ARM64 模拟器 `127.0.0.1:5555`，系统 fullname 为 `OpenHarmony-7.0.0.105`、distribution 为 HarmonyOS；SDK 为 26.0.1.120 / API 26。HAP 的 `compatibleSdkVersion` 为 `26.0.0`，`targetSdkVersion` 为 `26.0.1`。应用包名为 `dev.scoop.harmony.probe`，桌面名称为 **Scoop Harmony Probe**。本次模拟器直接接受 unsigned debug HAP，未修改系统策略；真机与开发签名安装未验收。

| 验证 | 运行结果及边界 |
| --- | --- |
| 普通应用加载 | HAP 安装并由 `EntryAbility` 启动；应用进程成功 `dlopen`、调用 `scoop_app_init`，建立托管回调 |
| 现有 Skia 图形库 | 同仓库固定版本的 Skia 与依赖、现有 C++ 绘图胶水交叉编译成功；GLES 在 XComponent 上实际显示画面；离屏 RGBA 绿色像素读回正确 |
| 中文与 emoji | 明确注册三个系统字体文件；`中文🙂中文` 在 44 逻辑单位宽度下分成 3 行，读回 993 个非透明文字像素，缺字数为 0 |
| 文字边界与命中 | 验证 UTF-8 字节边界 `[0, 3, 6, 10, 13, 16]`，各行命中结果均落在合法 grapheme 边界 |
| Rust 字符处理 | 现有文字后端以 Rust `aarch64-unknown-linux-ohos` 构建并链接进应用；GBK 的“鸿蒙”往返、组合重音 NFC 归一化、组合字符与 emoji 的 grapheme 分段均通过 |
| 触摸与普通 GC | 连续三次点击各增加一次计数；点击区域外、按住后拖出均不增加。每次抬起执行普通 `gcCollect()`，计数保持正确；这里不要求 GC 必须发生搬迁 |
| 定向移动 GC | 独立的 core-only native-app 共享库由小型 C 宿主加载，8 次托管回调中验证实际搬迁、捕获状态、对象身份与结果，随后释放回调；该定向用例不加载图形或字体 |
| 前后台与静止 | 前台静止 2 秒无额外提交；Home 后后台停帧；再次启动 Ability 时 PID 不变、计数仍为 3，重绘成功，再点击变为 4 |
| 系统 UI 树 | `uitest dumpLayout` 只有 root、Column、XComponent，没有计数控件的语义节点；无障碍接入尚未完成 |

`libscoop_probe.so` 是 AArch64 ELF 共享库，只导出 `scoop_app_init`；动态依赖为 `libEGL.so`、`libGLESv3.so`、`libz.so`、`libc.so`。Skia 与 SDK libc++ 静态链接在 Scoop 模块内部，ArkTS 的 NAPI 宿主单独使用 SDK libc++ 共享库，两者只通过 C ABI 交互。

普通 UI 的事件驱动重绘和 2 秒停帧检查不等价于正式 Surface 的 VSync、动画、提交与取消契约。多点触摸、旋转、Surface 销毁重建、进程被系统回收后的恢复、系统输入法、剪贴板、无障碍操作及真机均未验证。

## 现有 Linux ARM64 UI 不能直接使用的原因

1. **目标条件不同。** UI 清单的 Linux 分支选择 `os = "linux", env = "gnu"`；已有 musl target 不选择这些实现。Linux 窗口与 Surface 依赖 GTK / GDK，字体发现依赖 Fontconfig，GLES 上下文也含 GDK 调用。鸿蒙需要自己的窗口后端与 source condition。
2. **C++ 和链接资源不同。** 现有 musl target 拒绝 `native.cxx = true`。实验先用 OHOS Clang 独立编译真实的 C++ 源，再以 C ABI 静态库交给 Scoop，不能将此理解为正式 C++ 构建管线已支持鸿蒙。SDK libc++ 15 的 ranges 需要 `_LIBCPP_ENABLE_EXPERIMENTAL`。Skia 的 GN 平台仍取 Linux，但 C、C++、汇编和链接参数均显式使用 OHOS triple / sysroot。
3. **unwind 必须统一。** 将 SDK `libc++_shared.so` 直接加入当前 Scoop C 链接模式，会与其必需的 `libunwind.a` 产生 `_Unwind_Backtrace` 强符号冲突。本次 Scoop 模块使用 `libc++_static.a`，继续由原来的 SDK libunwind 提供 unwind；正式目标需要统一声明 C++ ABI 与 unwind 来源。
4. **系统库与部署路径不同。** SDK 的数学函数由 libc 提供，不能按现有清单寻找独立的动态 libm。当前 ELF provider 处理还把宿主 SDK 目录写入产物 RUNPATH；应用本次通过系统库查找正常运行，但正式打包应区分 SDK 查找目录与设备运行路径。
5. **平台能力应按调用方选择。** 实验参考 iOS 选择公共线程、时钟、文件、缓冲区等移动端所需源码，使用 POSIX 后端，实际读取了字体文件。没有选入之前失败的桌面 process 后端，也没有为它填充空实现。这不等于整个 `scoop.platform` 已通过鸿蒙验收。
6. **字体需要独立后端。** 实验使用 `FontCollection(false)`，显式注册 `HarmonyOS_Sans.ttf`、`HarmonyOS_Sans_SC.ttf`、`HMOSColorEmojiCompat.ttf`，分别命名为 ProbeSans、ProbeChinese、ProbeEmoji。目录型 SkFontMgr 不实现系统语言回退，三个文件的成功不能代表完整系统字体匹配。

Scoop 的实验 target identity 仍借用 `aarch64-unknown-linux-musl`；所有原生资源实际来自 OHOS SDK，Rust 后端单独使用真正的 OHOS target。实验 `.slib` 与缓存保存在仓库外的专用 sysroot，不能发布为 Linux 资源。正式编译器、runtime 与内置库实现未修改。

## 正式让 UI 库可用的改动

适合沿用已经落地的 [iOS 自绘 UI 分层](../ui/IOS-PORT.md)：保留 Scoop 的布局、状态、文字编辑模型和控件，在窗口、呈现和系统服务边界增加鸿蒙实现。下表中的鸿蒙接口均在本次 SDK 中查到声明；除前述 EGL、XComponent、生命周期与触摸外，其余尚未运行验证。

| 层 | 需要实施的内容 | 现有入口与鸿蒙接口 |
| --- | --- | --- |
| target / toolchain / package | 定义独立 OHOS 目标身份和条件，登记 SDK sysroot、原生 ELF TLS、C++ / unwind、Rust backend、系统动态库与 HAP 产物路径 | [实现规范](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-IMPL-SPEC.md)、`compiler/toolchain`、`compiler/linker`、[发布清单](https://github.com/scoop-lang/scoop/blob/main/scripts/release.toml) |
| `scoop.platform` | 把实验的源码选择整理为正式移动端集合；按应用 Context 提供容器与资源路径，验证 UI 实际用到的线程、时钟、文件、缓冲区 | [平台清单](https://github.com/scoop-lang/scoop-base-cones/blob/main/src/scoop.platform/Cone.toml)，资源从 UIAbility Context 提供 |
| `scoop.graphics` / `.text` | 提供 OHOS EGL 设备与 render target；规定当前上下文、Surface 失效和资源关闭顺序；实现字体家族、样式与语言回退 | [实验适配](https://github.com/scoop-lang/scoop/tree/main/spikes/harmonyos/ui/graphics)，SDK `OH_Drawing_GetSystemFontConfigInfo` 可查询字体目录、别名和 BCP 47 回退配置，仍需桥接至所用 Skia |
| `scoop.window` | 由 UIAbility / XComponent 驱动现有 ApplicationHandler；实现 Window 身份、原生句柄租约、逻辑与像素尺寸、比例、焦点、可见性、触摸 ID / 取消、主线程投递与定时 | [UIKit 宿主参照](../../src/scoop.window/platform/ios/scene.scoop)，`OH_NativeXComponent`、`OH_WindowManager_GetWindowProperties` |
| `scoop.surface` | 在共享帧调度上实现获取、绘制、提交、关闭；合并帧需求，连接 VSync；窗口断开时取消帧与输入，Surface 重建时重建图形目标 | [共享调度](../../src/scoop.surface/src/shared/frame/scheduler.scoop)，`OH_NativeVSync_Create` / `OH_NativeVSync_RequestFrame` 与 EGL |
| `scoop.ui` / `.component` | 选入公共源码，在鸿蒙窗口连接事件中创建同一个 UiHost 并挂载现有控件；接通触摸、滚动、焦点与文字语义发布 | [UiHost](../../src/scoop.ui/src/host/host.scoop)、[控件清单](../../src/scoop.ui.component/Cone.toml)，首个真实用例应为 Label + Button |
| 输入法与剪贴板 | 把 TextEditorProxy 的 UTF-16 插入、组合、选区、删除转换为现有 UTF-8 编辑边界；同步光标和键盘遮挡，按窗口生命周期连接/断开；复用编辑命令与剪贴板模型 | `OH_InputMethodController_AttachWithUIContext`、`OH_TextEditorProxy_*`、`database/pasteboard/oh_pasteboard.h` |
| 无障碍与系统变化 | 发布现有语义树的稳定 ID、角色、名字、边界和动作；接通字体比例、主题、方向、安全区与窗口尺寸更新 | `OH_NativeXComponent_GetNativeAccessibilityProvider`、`OH_ArkUI_AccessibilityProviderRegisterCallback`、窗口及 ArkTS 配置回调 |

建议按可运行的用例递进实施：先完成独立 target 和移动端库资源，再通过真正的 `UiHost + Label + Button` 验收窗口/帧调度；随后加入现有 ScrollArea 和 Input，实际输入中文、编辑 emoji、复制粘贴并切后台；最后接语义树与系统偏好，验证系统辅助操作和正常签名的真机部署。现有 Gallery 可在这些基础能力通过后作为组合覆盖，控件本身无需重新实现为另一套 ArkUI 控件。

正式实现改变目标身份、runtime 或窗口契约时，先同步对应 spec 与受影响的编程材料。本次只验证既有契约上的实验宿主，没有修改三份正式规范中的支持目标。

## 失败实验与验证记录

曾将全局移动 GC stress 用于完整图形初始化。该模式在每次分配前收集并保留旧内存保护区域，读取大字体时耗尽模拟器内存；隔离复现过程中模拟器发生 OOM 并重启。**这一项失败，不计入通过结果。** 模拟器恢复后，已删除 UI 宿主中的 stress 环境设置及 UI 构建的 stress 开关。最终 UI 使用普通 GC，移动 GC 只由独立 core-only callback 用例验证，并限制为 8 次调用。[runtime 的 stress 说明](https://github.com/scoop-lang/scoop/blob/main/runtime/README.md)

构建 Skia 后，依次运行 `build_probe.py` 和 `prepare_hap.py`，用 Hvigor 打包，再通过 `verify_ui.py` 在设备上验证。Python 已通过 Ruff 0.16.10 格式化与 lint，Scoop 实验源码已格式化，C / C++ 适配与宿主使用 SDK Clang 的 `-Wall -Wextra -Werror` 编译。未运行与本实验无关的完整 fixture 矩阵。

`--work-dir/logs/ui-verification.json` 保存实际检查结果，`ui-app.log` 保存应用回调日志，`ui-layout.json` 保存系统节点，`ui-probe.png` 保存最终计数为 4 的截图。原始构建日志、失败日志、截图与 HAP 均留在仓库外；仓库只保存源码、复现步骤与本记录。
