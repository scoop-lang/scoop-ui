# 输入焦点与滑块轨道状态

WinUI 3 的输入框在实际聚焦时改变底色和底边，即使此次焦点来自鼠标；普通焦点提示仍由统一焦点可见性合同决定。InteractionVisual 增加 focused，InteractionStyles 同时提供 focused 和 focusVisible。原来代表提示的 focused 直接更名，调用方、样式测试和编程材料同步迁移。TextField、输入组、OTP 传入实际焦点，既有 InteractionState 及动画采样保留该数据。

Slider 的未使用轨道和有效范围需要各自独立的悬停、按压及禁用颜色。ThemeTokens.sliderTrack／sliderRange 是可选 StateColors；None 沿用原语义配色，高对比度和减少透明度恢复普通语义色，局部 track／range 样式优先。现有控件提供实际交互数据，不增加另一套交互或绘制框架。

Windows release 验证完成：共享样式源码检查、组件含测试的完整检查通过；ui.style 与五套风格库重新发布成功；预编译库的 8 项公开消费测试和组件的 17 项回归测试全部通过。新增覆盖包括独立实际焦点／焦点提示、覆盖优先级、滑块轨道及范围状态色、复制和偏好恢复。原始日志与构建缓存留在仓库外。
