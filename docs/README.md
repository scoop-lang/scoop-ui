# Scoop UI 文档

从[开发说明](../README.md#开发)准备环境。查公开 API 时先看对应的规范，了解实现取舍和平台验证范围时再看设计与实施记录。

## 框架与组件

| 主题 | 规范 | 设计与示例 |
| --- | --- | --- |
| 组件、布局与绘制 | [框架](specs/SCOOP-UI-SPEC.md) · [基础控件](specs/SCOOP-UI-COMPONENT-SPEC.md) | [UI 架构](ui/DESIGN.md) · [控件基础](ui/component-foundations/DESIGN.md) · [树视图](ui/tree/DESIGN.md) · [DataGrid](ui/data-grid/DESIGN.md) |
| 样式与主题 | [样式](specs/SCOOP-UI-STYLE-SPEC.md) · [主题](specs/SCOOP-UI-THEME-SPEC.md) | [shadcn](ui/shadcn/DESIGN.md) · [WinUI](ui/winui/DESIGN.md) · [Liquid Glass](ui/liquid-glass/DESIGN.md) |
| 交互 | [无障碍](specs/SCOOP-UI-ACCESSIBILITY-SPEC.md) · [拖放](specs/SCOOP-UI-DRAG-DROP-SPEC.md) | [输入与编辑](ui/interaction-polish/DESIGN.md) · [无障碍设计](ui/accessibility/DESIGN.md) |
| Markdown | [编辑器](specs/SCOOP-UI-MARKDOWN-SPEC.md) | [API 导航](ui/markdown/README.md) · [编辑器设计](ui/markdown/DESIGN.md) · [性能测试](ui/markdown/PERFORMANCE.md) |

[HeroUI 组件差异清单](ui/HEROUI-COMPONENTS.md)列出免费版和 Pro 与 Scoop 控件的对应关系。另见[表单与颜色](ui/EXTRA-FIELDS.md)、[数据与导航](ui/EXTRA-DATA.md)和[会话与语音](ui/EXTRA-CONVERSATION.md)。

## 图形与呈现

- [Surface](specs/SCOOP-SURFACE-SPEC.md) 和[原生窗口区域](specs/SCOOP-SURFACE-FRAME-SPEC.md)规定绘制、帧调度和输入的边界。实现见 [Surface 架构](surface/DESIGN.md)。
- [GPU 资源](specs/SCOOP-GRAPHICS-GPU-SPEC.md)、[图形效果](specs/SCOOP-GRAPHICS-EFFECTS-SPEC.md)、[文本排版](specs/SCOOP-GRAPHICS-TEXT-SPEC.md)和 [SVG](specs/SCOOP-GRAPHICS-SVG-SPEC.md) 分别描述图形 API。构建方法见 [Skia 准备说明](../scripts/README.md)。
- 专题设计涵盖[原生 GPU 图像](ui/infrastructure/NATIVE-GPU.md)、[图集与动画](graphics/atlas/DESIGN.md)、[SkSL](graphics/sksl/DESIGN.md)和[富文本排版](graphics/text/DESIGN.md)。

## 窗口与桌面

| 主题 | 窗口和系统接口 | UI 组件与应用 |
| --- | --- | --- |
| 窗口生命周期 | [窗口](specs/SCOOP-WINDOW-SPEC.md) · [归属与模态](specs/SCOOP-WINDOW-MODAL-SPEC.md) | [应用挂载](specs/SCOOP-UI-DESKTOP-SPEC.md) |
| 窗框与对话框 | [窗框](specs/SCOOP-WINDOW-FRAME-SPEC.md) · [文件对话框](specs/SCOOP-WINDOW-DIALOGS-SPEC.md) | [窗框组件](specs/SCOOP-UI-WINDOW-CHROME-SPEC.md) · [原生窗口](specs/SCOOP-UI-NATIVE-WINDOWS-SPEC.md) |
| 菜单与托盘 | [菜单](specs/SCOOP-WINDOW-MENUS-SPEC.md) · [托盘](specs/SCOOP-TRAY-SPEC.md) | [菜单组件](specs/SCOOP-UI-NATIVE-MENUS-SPEC.md) · [托盘组件](specs/SCOOP-UI-TRAY-SPEC.md) |
| 桌面服务 | [任务栏与 Dock](specs/SCOOP-DESKTOP-SPEC.md) · [系统通知](specs/SCOOP-DESKTOP-NOTIFICATION-SPEC.md) | [桌面集成](specs/SCOOP-UI-DESKTOP-INTEGRATION-SPEC.md) |
| 打印 | [无界面打印](https://github.com/scoop-lang/scoop-base-cones/blob/main/docs/specs/SCOOP-PRINTING-SPEC.md) · [打印 UI](specs/SCOOP-PRINTING-UI-SPEC.md) | [设计与实施](printing/PLAN.md) · [验证记录](printing/VALIDATION.md) · [跨平台打印调研](ui/PRINTING-RESEARCH.md) |
| 输入与辅助功能 | [跨平台输入与手势](../src/scoop.input/README.md) · [拖放](specs/SCOOP-WINDOW-DRAG-DROP-SPEC.md) · [文本输入](specs/SCOOP-WINDOW-TEXT-INPUT-PURPOSE-SPEC.md) · [无障碍](specs/SCOOP-WINDOW-ACCESSIBILITY-SPEC.md) | [输入边界](ui/interaction-polish/INPUT-BOUNDARY.md) |

## 实施与验证

- 桌面平台见[窗口后端](windowing/DESIGN.md)、[桌面 UI](desktop-ui/DESIGN.md) 和 [Linux GUI 实施记录](linux-gui/PROGRESS.md)。
- 移动平台见 [Android 适配与验收](android/VALIDATION.md)、[iOS 移植](ui/IOS-PORT.md)、[鸿蒙移植方案](harmonyos/UI-PLAN.md)和[鸿蒙实施记录](harmonyos/UI-IMPLEMENTATION.md)。
- 浏览器见 [Web UI 设计](wasm/web-ui/DESIGN.md)、[WebGPU](wasm/web-ui/WEBGPU.md) 和[验收记录](wasm/web-ui/VALIDATION.md)。
- 性能数据与复现步骤见 [Gallery 与绘制基准](../benchmark/ui/README.md)。
