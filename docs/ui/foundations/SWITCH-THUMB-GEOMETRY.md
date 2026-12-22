# 开关滑块的两轴增长

WinUI 3 的 ToggleSwitch 资源明确使用 12×12 普通滑块、14×14 悬停滑块和 17×14 按压滑块。SwitchAppearance 的缩放直接演进为 Size，不保留等比数字的转发入口；两个轴分别沿原交互进度插值。SwitchThumbAlignment.Centered 保持两端中心，Balanced 保留现有矩形滑块的帽端余量规则；两者使用同一 switchThumbBounds 和 RTL 处理。

规范、声明、组件、公开消费测试及编程材料同步修改。Windows release 验证完成：共享样式源码和组件含测试的完整检查通过；ui.style、五套风格库和实际组件库重新发布成功；10 项公开状态／几何消费测试全部通过。新增用例直接验证两轴插值、17×14 按压滑块、两端稳定中心、RTL、禁用、极短边界和不合法单轴尺寸。原始日志和临时产物留在仓库外。
