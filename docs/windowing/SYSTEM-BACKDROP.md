# 系统窗后毛玻璃设计

日期：2026-12-04。状态：已实施，AppKit、Windows 11 DWM 可用状态与 Linux GTK 不可用回退的定向验证通过；低版本 Windows 未实跑。接口与交付状态以[窗口规范](../specs/SCOOP-WINDOW-SPEC.md)及[实施记录](PROGRESS.md)为准。本文记录本批窗口库变更的能力查询、请求语义、平台接入与验收范围。

## 1. 目标与范围

应用通过 `scoop.window` 请求系统提供的窗后毛玻璃。AppKit／DWM 负责背景取样、模糊、材质与桌面合成，Scoop 只配置原生窗口并保持现有 alpha 呈现。

本次覆盖 AppKit 和 Win32。AppKit 复用已有 `NSVisualEffectView`；Win32 接入 `DWMWA_SYSTEMBACKDROP_TYPE` 的 Desktop Acrylic。Linux Wayland／X11 暂不实现效果，只提供明确的不可用结果和普通窗口回退。UIKit／HarmonyOS 同样不在本次新增效果的范围内。

公开能力查询使应用能在启用前选择外观；实际设置仍返回 `RequestStatus`。Windows 缺少这一可选功能时，同一应用继续创建、显示、重绘和关闭普通窗口，不因该功能缺失而抛异常退出。窗口库的 Windows 基线保持 Windows 10 1703，不因 Acrylic 提升到 Windows 11。

本设计的毛玻璃是系统窗口背景，覆盖原生窗口的内容背景。模糊强度、染色、噪声和可见性由系统决定。本次不提供桌面图像、窗后纹理、自定义背景 shader、屏幕捕获或局部采样区域；`scoop.ui`、`scoop.ui.style` 与 `scoop.graphics` 不承担新的窗后采样职责。

## 2. 现状与接口选择

设计开始时的公共入口已经表达了系统窗后模糊：

- `WindowAttributes.blur`／`WindowAttributesBuilder.blur`，默认 `false`。
- `Window.setBlur(value: Boolean): RequestStatus`。
- `Window.setTransparent(value: Boolean): RequestStatus`，独立控制窗口背景透明意图。

AppKit 已把视觉效果 view 放在 renderer 宿主 view 后面，使用 `UnderWindowBackground` 材质和 `BehindWindow` 合成。Win32／GTK 原先对 `setBlur(true)` 返回 `Unsupported`；共享创建路径又将这一结果提升为 `WindowException`，所以带 `blur = true` 的创建会失败。

本次保留既有 `blur` 命名和 setter，只增加针对这一功能的 capability，并将创建时的 blur 改为可选外观偏好。一个布尔开关足以表达本次需求，不新增平行的材质配置或通用功能查询框架。

## 3. 公共 API

本批次的公共 API：

```scoop
package scoop.window

public struct WindowBackdropCapabilities(val blur: Boolean)

/** Queries native backdrop support for this window on its owner thread. */
public fun Window.backdropCapabilities(): WindowBackdropCapabilities

/** Enables or disables the system-provided blur behind this window. */
public fun Window.setBlur(value: Boolean): RequestStatus
```

`backdropCapabilities()` 查询当前窗口的原生背景接口，返回独立的不可变值。它按[API 风格](https://github.com/scoop-lang/scoop/blob/main/docs/specs/SCOOP-API-STYLE.md)使用函数形式，因为查询会访问 OS。查询及设置都要求 owner 线程和可操作的窗口；关闭后调用和跨线程直接调用沿用既有状态错误。跨线程应用使用现有 `ApplicationProxy.post`。

`blur = true` 表示当前后端／原生窗口提供该请求入口，不表示系统当前正在显示透明模糊，也不保证后续设置一定成功。系统可能因用户设置、焦点或运行环境改变呈现结果。`blur = false` 表示这一功能当前不可用，不能把它当成原生错误或应用启动失败。

Windows 的查询依赖真实 HWND，因此本次不加入 `ActiveApplication.desktopCapabilities()` 的应用级结果，也不为查询创建临时隐藏窗口。应用在已有 Window 上按需查询，不逐帧轮询。

### 3.1 设置结果

| 调用与结果 | 语义 |
| --- | --- |
| 支持的 `setBlur(true)` → `Applied` | 已安装原生背景效果或成功设置 DWM 背景属性；不承诺最终屏幕像素一定显示模糊 |
| 不支持的 `setBlur(true)` → `Unsupported` | 保留调用前的窗口背景、独立透明设置和窗框配置，不抛功能缺失异常 |
| `setBlur(false)` → `Applied` | 撤下本窗口的效果；在没有该能力、且没有效果需要撤下时也是成功的无效果操作 |
| 真实原生失败 | 沿用 `WindowException`，保留 operation、backend 与 native code |

setter 不要求调用方先查 capability；直接调用也必须安全地处理功能缺失。已保存的 capability 只是当次查询结果，setter 的实际原生返回值决定此次请求是否成功。查询函数不通过临时启用／关闭效果探测可用性。

本次不新增 `isBlurVisible` 等视觉状态属性。DWM 属性读取成功、NSVisualEffectView 已安装与最终可见的毛玻璃不是同一事实，不能把请求值写成观测状态。

### 3.2 创建请求与回退

`WindowAttributes.blur` 默认仍为 `false`。`true` 改为尝试启用系统背景的可选偏好：

1. 先创建原生窗口并应用其余正常属性，在首次显示前请求 blur。
2. `Applied` 时保留系统背景配置。
3. `Unsupported` 时继续创建普通窗口；在默认 `transparent = false` 下使用正常不透明窗口背景。
4. 真实创建、资源或原生操作失败仍按现有路径清理并报告。

只对 blur 的功能缺失采用这一回退，不改变尺寸、窗框、输入或其他创建属性的错误合同。`transparent = true` 仍是独立的显式请求；需要普通不透明回退时，应用不应将它作为启用 blur 的附带要求。开启 blur 自己处理所需的宿主透明配置。

创建时请求不支持的 blur 不记为稍后重试的待办，不建立后台任务或重试循环。需要运行中改变外观的应用显式调用 setter，并处理其返回值。

创建用法：

```scoop
val window = application.createWindow(windowAttributes {
    title = "Scoop"
    blur = true
})
```

需要在启用前查询时，先创建隐藏窗口，应用外观后再显示：

```scoop
val window = application.createWindow(windowAttributes {
    visible = false
})
if (window.backdropCapabilities().blur) window.setBlur(true)
window.setVisible(true)
```

setter 即使在查询后返回 `Unsupported` 也不影响窗口显示。需要据实际请求结果选择外观的应用可以读取 `window.setBlur(true)` 的返回值；不需要前置查询的应用直接使用创建偏好即可。

## 4. Windows：DWM 接入与动态可用性

### 4.1 系统映射与链接基线

`setBlur(true)` 对当前 HWND 设置 `DWMWA_SYSTEMBACKDROP_TYPE = DWMSBT_TRANSIENTWINDOW`，当前 Windows 对应 Desktop Acrylic。关闭使用 `DWMSBT_NONE`。不使用 `DWMSBT_AUTO`，因为该值允许 DWM 只处理默认标题栏或完全不绘制背景，不能表达本次内容背景需求。[系统背景类型文档](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwm_systembackdrop_type)

微软为该属性规定的最低客户端是 Windows 11 build 22621。实际能力以当前 HWND 的属性查询和设置结果为准，不通过 `GetVersionEx`、Windows 版本字符串、主题名称或构建时的 SDK 版本判断。

使用现有 `DwmGetWindowAttribute`／`DwmSetWindowAttribute`，二者从 Windows Vista 起已经提供，且当前窗口后端已有相同依赖。新增的是属性值，不是新的 Windows 11 函数导入，因此正常的 Windows 10 不会在进程加载阶段因该功能缺失而失败。不增加 Windows App SDK、WinRT controller、DLL 加载框架或未文档化的 composition attribute。[查询函数](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/nf-dwmapi-dwmgetwindowattribute) · [设置函数](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/nf-dwmapi-dwmsetwindowattribute)

旧 SDK 未声明新枚举时，native 薄层以自有具名常量表示固定的 attribute 38、None 1 和 TransientWindow 3，传递 32-bit 值。常量按 [Microsoft SDK 头文件](https://github.com/microsoft/win32metadata/blob/main/generation/WinSDK/RecompiledIdlHeaders/um/dwmapi.h)核对，只参与编译，不表示运行时支持；不要求开发者为使用该设计提高 Windows 部署基线。

### 4.2 查询和错误归类

`backdropCapabilities()` 在当前有效 HWND 上调用 `DwmGetWindowAttribute(hwnd, 38, &value, sizeof(value))`：

| 原生结果 | capability 与错误处理 |
| --- | --- |
| 查询成功 | `blur = true`；setter 仍处理实际设置结果 |
| 固定属性／正确载荷下的 `E_INVALIDARG` | 属性未提供，返回 `blur = false` |
| `E_NOTIMPL`、`HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED)` | 返回 `blur = false` |
| `DWM_E_COMPOSITIONDISABLED` | 当前会话不提供该效果，返回 `blur = false` |
| 其他失败 | 保留 HRESULT，报告实际 `WindowException` |

这些功能缺失结果由本功能的 native 边界归类，不把所有 HRESULT 统一吞成不可用。共享返回协议继续使用现有 `Unsupported` 表示，不将它转换为正数错误码。查询 native 结果同时携带能力位和错误状态；共享查询入口先将功能缺失转换为 `blur = false`，再检查其他错误，不能调用现有错误 helper 把该缺失再次抛成异常。

不以 `DwmIsCompositionEnabled` 的布尔值作为查询前的拦截条件。微软说明其结果会受应用兼容性 manifest 影响；新功能直接查询所需属性，避免普通未声明兼容性 manifest 的应用被误判。[该函数的兼容性说明](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/nf-dwmapi-dwmiscompositionenabled)

setter 读取原 DWM 属性值仅用于中途失败时恢复，再提交所需属性，不另外调用 capability 入口重复探测，也不依赖进程级永久缓存。设置遭遇同类功能缺失结果时，启用返回 `Unsupported`；默认关闭、没有已安装效果时直接成功，不调用新属性。

### 4.3 窗口配置与失败恢复

Win32 窗口增加一个本窗口的已安装 blur 配置值，与用户独立请求的 `transparent` 分开。背景需要透明呈现时，沿现有 `sw_frame_margins` 路径协调 DWM 客户区边距；关闭后恢复由 `transparent`、当前 frame 和全屏状态决定的边距。

启用时先设置 DWM 属性。属性不支持便立即返回，不改透明／窗框配置。属性成功后再完成所需宿主配置，全部成功才发布本地配置值；中途失败按已有窗框 setter 的方式恢复原 DWM 值和边距，并报告原始失败。恢复本身失败时不能声称 `Unsupported` 且无副作用，应报告真实原生失败。

已经安装效果的关闭请求撤下 DWM 背景并恢复宿主配置。若当前原生环境已经不提供该效果，关闭处理为撤销本地 blur 配置及恢复无效果的宿主状态，不因属性缺失抛错；恢复宿主的其他真实错误仍照常报告。

背景取样与变化由 DWM 驱动。移动窗口、其他窗口变化、系统主题、失焦与透明效果设置不建立 Scoop 的采样循环；此能力不持续调用 `requestRedraw`。已有主题及交互偏好入口继续处理其所属事实。

系统可能在关闭透明效果、高对比度或其他环境下使用实色背景。capability 仍描述原生请求入口，不将这些视觉策略伪装为接口缺失，应用不得绕过系统决定。[Acrylic 的系统适配](https://learn.microsoft.com/en-us/windows/apps/design/style/acrylic)

## 5. AppKit 与其他后端

AppKit 的 capability 在本项目支持的 AppKit 窗口上报告 `blur = true`，继续使用现有 `NSVisualEffectView`、`UnderWindowBackground`、`BehindWindow` 和 `FollowsWindowActiveState`。效果 view 随内容区尺寸变化，不改变 renderer 宿主的身份或输入路由。关闭恢复独立 transparent 设置，并同步当前宿主 layer 的 opaque 状态。

NSVisualEffectView 由原生窗口持有，在关闭 blur 或销毁窗口时释放。构造失败仍是实际资源失败，不能误记为已安装或静默成功。

Linux Wayland／X11 本批次的 capability 返回 `blur = false`，启用返回 `Unsupported`，关闭返回 `Applied`。带 `blur = true` 的创建使用共享的可选偏好回退，继续创建普通窗口；不新增 KWin 协议、compositor 扩展或屏幕捕获实现。UIKit／HarmonyOS 在本次范围内采用同样的不可用合同。

## 6. Renderer 与生命周期

系统效果位于 renderer 输出之后的桌面合成阶段。现有 Metal／DirectComposition 的预乘 alpha 呈现继续使用，运行中启停应同步当前宿主透明状态。绘图目标或页面绘制的不透明背景仍会覆盖系统效果，调用方在需要露出系统材质的地方保留适当 alpha。

功能缺失时，窗口宿主提供普通背景；即使 renderer 为该效果保留透明区域，也由普通宿主背景承接，不能显示为未初始化画面。AppKit 继续使用现有 windowBackgroundColor；Win32 当前的 `WM_ERASEBKGND` 仅返回成功，没有绘制底色，本批次需补上无 blur、非显式透明窗口的系统窗口底色，并在启停时使宿主背景失效一次。安装系统背景或显式透明时，原生底层不绘制遮住该背景的实色。此处只处理 HWND 宿主底层，不绘制或采样 UI 内容。

显式透明窗口仍遵守其自己的透明合同；运行中更改 `setTransparent` 也复用这一宿主背景选择，不覆盖已经安装的 blur。

系统背景不改变 WindowMetrics、内容坐标、输入区域、焦点、native lease 或 GPU 所有权。没有新的可关闭 Scoop 资源，native 效果随现有窗口生命周期清理；进入 Closing 后拒绝新业务设置，renderer 继续按现有顺序释放 surface 和 lease。

## 7. 实施与材料同步

实施时按以下次序完成：

1. 修订[窗口规范 §4／§10／创建配置](../specs/SCOOP-WINDOW-SPEC.md)，加入新 capability 和 blur 可选偏好；补充[窗框规范 §2](../specs/SCOOP-WINDOW-FRAME-SPEC.md#2-原生外观)中与动态 alpha／DWM 边距的关系。语言、GC、编译 stage 与 runtime ABI 无新增合同。
2. 在 window 共享源码增加 `WindowBackdropCapabilities` 和 `backdropCapabilities()`，调整创建路径对 blur 的 `Unsupported` 处理，保持其他创建错误路径。
3. Win32 native 增加 DWM capability 查询、背景属性设置和边距协调；AppKit 补查询并核对现有启停。其他后端明确提供不可用结果。
4. 更新已有窗口 Cone 测试。Windows 原先“恒为 Unsupported／创建必失败”的断言改成按实际 capability 验证；Linux 的创建断言改成普通回退，启用不可用断言保留。
5. 按[编程材料更新工作流](https://github.com/scoop-lang/scoop/blob/main/docs/scoop-programming/UPDATE-WORKFLOW.md)同步 window README、声明注释、实际消费者、API 文档与受影响的编程说明；不提前把设计接口写成已可用能力。

改动围绕现有 window 及 native 后端组织，不增加 UI 窗后采样路径、通用可选功能策略或重复的原生实现。

## 8. 验收

测试使用所属 `scoop.window` Cone、真实原生窗口及已有 Surface 验收路径；普通行为不新增 fixture。按实际改动先格式化与 lint，再验证。

| 环境／用例 | 必须验证的结果 |
| --- | --- |
| AppKit | capability 为 true；开／关保持内容宿主与输入，关闭恢复原透明意图，创建偏好正常生效 |
| Windows 11 支持该属性的桌面 | 查询与启用／关闭成功；由原生 helper 读取真实 DWM 属性，验证 TransientWindow／None；普通与自绘窗框、已有透明意图组合正确 |
| Windows 10，另含 Windows 11 build 22000 等未提供该属性的环境 | 使用同一新功能二进制启动；查询为 false，启用返回 Unsupported，默认关闭成功；`blur = true` 创建、重绘及正常关闭，不因缺失功能退出 |
| Windows 查询后环境变化／请求被拒绝 | setter 以实际结果为准；功能缺失没有残留透明或窗框变更，真实错误及恢复失败保留诊断 |
| 系统透明效果关闭／高对比度／失焦 | 允许系统实色呈现，正常输入和窗口生命周期继续；不为恢复毛玻璃轮询或增加持续帧需求 |
| Linux Wayland／X11 | capability 为 false，启用 Unsupported，关闭 Applied，创建偏好回退后窗口继续工作 |
| Surface | 透明 renderer 能露出系统材质；功能缺失时露出普通宿主背景；运行中启停和 surface 重建保持 alpha 配置 |
| 生命周期与错误 | owner 线程、关闭后访问、失败不发布，以及窗口／renderer／lease 的既有收尾顺序 |

“低版本仍能运行”的实际证明需要低版本 Windows 的加载和运行覆盖；在新 Windows 上模拟 `E_INVALIDARG` 只能辅助验证错误归类，不能替代该验收。本轮用户明确提供的是支持该功能的 Windows 环境，因此先完成可用状态验收，低版本运行保留未验证限制，不作为本轮完成条件。不通过移走 DLL、隐藏工具或删除源码制造能力缺失。三个 Windows x86_64 target 复用同一功能源码；各环境按实际构建和运行记录支持范围。

真实桌面视觉验收使用有内容的后方窗口，检查前方窗口启停毛玻璃、移动、激活和系统设置变化。只运行 SSH／无桌面测试不能记为视觉验收通过；不要求 Scoop 增加窗后取样 API 来证明系统效果。
