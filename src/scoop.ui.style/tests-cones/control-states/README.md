# 控件交互状态的公开消费测试

本 Cone 使用普通预编译 scoop.ui.style 和 macOS 主题，验证 SwitchAppearance 的状态色、缩放、复制，平衡的滑块帽端余量和 RTL，以及 RadioPart 的悬停／按压内缩、禁用与局部覆盖。另验证实际焦点仅改变输入外观，焦点提示独立产生环，以及焦点、错误和禁用的覆盖顺序。修改共享库后先按 scripts/README.md 准备 GUI sysroot，再运行本 Cone 的 release 测试；测试不自动重建系统库。

两轴缩放及 Centered 定位另验证 12×12／14×14／17×14 的尺寸、稳定中心、RTL、插值、极短边界和禁用。Windows 验证使用 x86_64-pc-windows-msvc-ucrt。组件实际接入、局部覆盖和可访问性偏好的定向测试在 scoop.ui.component/tests/ui_foundations.scoop，复用原测试入口。
