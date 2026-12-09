# 系统窗后毛玻璃测试

该 Cone 使用真实原生窗口和透明 Surface，覆盖创建 blur 偏好、窗口级 capability、直接启停、独立透明意图、普通／自绘／延伸窗框、尺寸变化、renderer 重建、owner 线程与关闭后的访问，以及 renderer／native lease 的收尾。

AppKit 原生 helper 检查 NSVisualEffectView 的材质、窗后合成、相对宿主位置、尺寸和当前 CALayer opaque 状态。Win32 helper 读取真实 DWM 背景属性，并把真实 HWND 的擦背景消息画到小型 GDI bitmap，以验证普通系统底色与透明底层。GTK helper 检查实际窗口的透明 CSS 状态，确认不可用的 blur 不覆盖独立透明意图。helper 不替代库的实现或系统 API。

准备好开发 sysroot 后运行：

```sh
scoop test sysroot/src/scoop.window --test-cone backdrop --release --nocapture
```

Linux 使用 `SCOOP_WINDOW_BACKEND=wayland` 或 `SCOOP_WINDOW_BACKEND=x11` 选择实际后端。测试请求前台呈现；锁屏或合成器暂停被遮挡窗口时仍可能停止真实帧，需要保持测试会话可呈现，或使用有输出的 Weston／Xvfb 测试显示服务。

用例按当前 Windows 实际属性支持情况分支；日志打印 `System backdrop capability`，可用状态必须同时验证设置及原生属性。当前本轮提供的 Windows 为支持该属性的系统，只验收可用状态；低版本 Windows 的实际加载与不可用状态仍未验证，模拟错误结果不能替代该范围。

效果由系统合成，测试检查已安装的原生配置与真实帧，不将前景纹理当成窗后图像。系统减少透明度、高对比度和失焦采用实色时，能力与 API 结果仍遵循窗口合同。
