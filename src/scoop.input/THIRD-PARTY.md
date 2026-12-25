# 平台实现参考

键盘模型参考 [winit 0.30.13](https://github.com/rust-windowing/winit/tree/v0.30.13)，由 winit contributors 维护，采用 [Apache License 2.0](LICENSE-winit)。相关来源是 macOS 后端的 [view.rs](https://github.com/rust-windowing/winit/blob/v0.30.13/src/platform_impl/macos/view.rs)、[event.rs](https://github.com/rust-windowing/winit/blob/v0.30.13/src/platform_impl/macos/event.rs) 和 [monitor.rs](https://github.com/rust-windowing/winit/blob/v0.30.13/src/platform_impl/macos/monitor.rs)。

Darwin 物理键码按 Apple SDK HIToolbox/Events.h 的实际虚拟键常量核对；不增加 Carbon 运行库依赖。

Windows set-1 扫描码映射参考同版本的 [keyboard.rs](https://github.com/rust-windowing/winit/blob/v0.30.13/src/platform_impl/windows/keyboard.rs)，将 E0 扩展位编码为 bit 8；未命名的键保留原始 scan code。
