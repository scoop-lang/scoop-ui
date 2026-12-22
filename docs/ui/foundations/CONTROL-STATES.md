# 开关与单选标记的主题状态

WinUI 3 的 Switch 需要独立的开启／关闭轨道、边线和滑块颜色，并在悬停／按压时改变滑块大小；Radio 的已选内圆也有三种交互尺寸。共享主题提供 SwitchAppearance 的完整 StateColors 与缩放，以及 RadioPart 的 hoveredDotInset／pressedDotInset，供既有组件直接消费。

Switch 使用相同的选择进度解析颜色和位置，实际滑块保留平衡的帽端余量并沿 RTL 反向。显式状态色不再重复施加通用 hover／press 染色，共享及局部覆盖保持优先级；高对比度、减少透明度恢复原语义解析。Radio 保留外圆、布局与焦点范围，局部 dotInset 优先。

Windows x86_64-pc-windows-msvc-ucrt release 下，6 项公开主题消费测试与 6 项组件接入／既有基础回归测试全部通过；相关源码检查通过。共享样式库和五套主题均已从源码重建。原始输出留在仓库外，测试入口见 scoop.ui.style/tests-cones/control-states 和 scoop.ui.component/tests/ui_foundations.scoop。
