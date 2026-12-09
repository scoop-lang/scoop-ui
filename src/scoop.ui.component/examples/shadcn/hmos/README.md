# HarmonyOS UI Gallery

这个 native-app 使用 `scoop-hmos --template ui` 的 XComponent 宿主，消费同级 `../src` 的公共 Gallery Cone。组件、页面、主题和应用模型共享现有 Gallery；这里只负责鸿蒙窗口、输入、配置与异步连接的生命周期。

安装 `aarch64-unknown-linux-ohos` 的 base、GUI 和 native 资源，设置 Command Line Tools 根后运行：

```sh
export SCOOP_HMOS_HOME=/path/to/command-line-tools
scoop hmos run . --profile release --no-sign --device 127.0.0.1:5555
```

也可在仓库根将 `.` 替换为本目录。Windows 使用 `sco hmos`；生成与构建逻辑支持三个宿主，本轮 Gallery 在 macOS ARM64 与 API 26 ARM64 模拟器验证。SDK 不接受非 ASCII 工程路径。真机使用 `hmos/build-profile.json5` 的正常开发签名配置，省略 `--no-sign`。

`src/app.scoop` 创建 GalleryScene、FontCollection、UiHost 与 attachHarmonyWindow，将借用的 UiWindow 交给 GalleryScene.bind，使材质页的偏好设置作用于真实窗口。普通前后台和 Surface 重绑保留模型；窗口关闭等待异步作用域与原生资源退休。系统返回先收起仍可见的输入法，未被页面处理的返回沿 ArkUI 默认行为结束页面。Gallery 的明暗、视觉风格和 RTL 沿用页面自己的演示设置，宿主仍发布系统字号、密度、安全区与窗口偏好。

`hmos/` 中的 ArkTS、C++、CMake 与资源文件由作者维护；`scoop hmos generate .` 只更新相对路径集成。换机器时按[工具说明](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/tooling/scoop-hmos/README.md)设置环境变量或被忽略的 scoop.local.json。没有默认申请读取系统剪贴板或振动权限；需要在 Gallery 中验证这些服务时按实际操作声明并申请，完整服务用例见[输入 HAP](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/tests/hmos-native-app/input/README.md)。

真实系统语义树查询和触摸操作的验证脚本位于 [Gallery 验证](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/tests/hmos-native-app/gallery/verify.py)，运行范围与限制见[UI 实施记录](https://github.com/scoop-lang/scoop/blob/73f3aa0515727c6631b0771d4870764ffb766f1b/docs/harmonyos/UI-IMPLEMENTATION.md)。
