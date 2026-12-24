# Android UI Gallery

本例与桌面、iOS、鸿蒙和浏览器共用 [Gallery 页面与状态](../src)。包名为 `org.scooplang.gallery`，入口为 `.MainActivity`。应用使用 ARM64 的 Scoop `native-app`、Skia Ganesh 和 OpenGL ES 3。在 API 30 及以上的 ARM64 设备或带有硬件图形加速的 ARM64 模拟器上运行。

## 构建与运行

在 macOS 和 Windows 上，使用 Scoop 0.1.12 或更新版本安装 Android 目标，以避免 NDK 头文件在大小写不敏感的文件系统上重名。在 Linux 上可使用 Scoop 0.1.11 或更新版本。

准备 Python 3、JDK 17 或更新版本，以及带命令行工具的 Android SDK。设置 `ANDROID_HOME` 与 `JAVA_HOME`，让 `javac`、`keytool` 和 `scoop` 可直接运行。首次安装 SDK 组件时按 Android SDK Manager 的提示阅读并接受许可。

以下命令使用 Android CLI，在 macOS 上可通过 `brew install android-cli` 安装。已有对应 SDK 组件时可跳过安装循环。从仓库根运行命令。将最后一行的设备序列号替换为 `adb devices` 中实际列出的值。省略 `--run --serial emulator-5554` 可只构建 APK。

```sh
scoopup target add aarch64-linux-android --skip-docs
for package in platform-tools platforms/android-36 build-tools/36.0.0 ndk/30.0.16248370; do
  android --sdk="$ANDROID_HOME" sdk install "$package"
done
export ANDROID_NDK_HOME="$ANDROID_HOME/ndk/30.0.16248370"
"$ANDROID_HOME/platform-tools/adb" devices
python3 src/scoop.ui.component/examples/shadcn/android/build.py --run --serial emulator-5554
```

使用传统 SDK Manager 时可将安装循环换为 `sdkmanager "platform-tools" "platforms;android-36" "build-tools;36.0.0" "ndk;30.0.16248370"`。

Android 36 是编译及目标 API，清单、D8 与 NDK 的最低 API 均为 30。脚本通过 `scoopup show` 选择已安装的 Scoop 工具链，也可指定 `SCOOP_SYSROOT`。普通构建按 Cone 依赖从 registry 获取库。维护者验证未发布的绑定时，使用 [.github/scripts/check_graphics.py](../../../../../.github/scripts/check_graphics.py) 同样的工作区覆盖与 Skia 输入。

产物为 `target/android-gallery/scoop-ui-gallery.apk`。脚本对未压缩的原生库做 16 KiB ZIP 对齐，使用同一输出目录中的本地调试密钥签名，然后验证签名和对齐。该密钥仅供本地安装测试。修改代码后重新运行脚本即可覆盖安装并启动。

## 验证交互

在已解锁的竖屏模拟器上运行以下命令。该脚本重新启动示例应用，等待系统公开搜索框，输入 `Button`，通过 Android 无障碍节点定位筛选结果并模拟触摸，最后确认按钮的计数从 0 变为 1。设备需有足够高度以显示详情页计数。

```sh
export PATH="$ANDROID_HOME/platform-tools:$PATH"
python3 src/scoop.ui.component/examples/shadcn/android/smoke.py --serial emulator-5554
```

## 宿主与图形边界

- [MainActivity](java/MainActivity.java) 把应用缓存目录提供给原生层，按系统栏及屏幕缺口调整内容区，将生命周期和输入法遮挡交给 `ScoopView`。
- [ScoopView](../../../../scoop.window/native/android/java/ScoopView.java) 是可复用的 `SurfaceView`。Java 和 [JNI 桥](native/bridge.c) 一同打入 APK。首次绑定通过 `scoop_app_init` 传入主线程的 `ALooper`。窗口事件使用借用的 [ScoopAndroidInput](../../../../scoop.window/native/android/include/scoop_window_android.h) 同步传递，文本由 `scoop.jni` 转换。
- [Scoop 入口](src/app.scoop) 调用 `attachAndroidWindow`，将 `GalleryScene` 连接到窗口、字体和事件循环。屏幕旋转或回到前台时为新的 Surface 恢复渲染，保留页面状态。Activity 销毁时关闭窗口和关联的异步作用域。

构建后查看 [Android 适配与验收记录](../../../../../docs/android/VALIDATION.md) 复现触摸、输入与前后台切换。
