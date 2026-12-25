# Android 打印与终端

示例在同一 Activity 里展示 PDF 预览和交互式终端。应用包为 `org.scooplang.printdemo`，可与 UI Gallery 同时安装。它复用 Gallery 的 Activity、JNI 桥和签名流程。

## 运行

按 [Android Gallery 构建说明](../../src/scoop.ui.component/examples/shadcn/android/README.md) 准备 Scoop、SDK 36、NDK 和 ARM64 设备。最低系统版本为 API 30。使用 Python 3.11 及以上版本，在仓库根目录执行以下命令。设备序列号可由 `adb devices` 获取。

```sh
python3 examples/android/package.py --run --serial emulator-5554
python3 examples/android/smoke.py --serial emulator-5554
```

不加 `--run` 时只生成 `target/android-print-terminal/scoop-print-terminal.apk`。自动检查使用带有 Android 系统打印服务的模拟器，启动示例、检查导出限制、打开系统预览后按返回键，随后在应用终端输入 `echo SCOOP_PTY_TEST` 并检查命令输出。检查过程不提交打印作业。

## 手动核实选页

1. 首页使用 `scoop.pdf.writer` 生成两页 PDF。第一页为红色，第二页为蓝色。点击 **Restrict** 后打印按钮应禁用，仍可浏览两页。点击 **Allow export** 恢复。
2. 点击 **Print**，在 Android 系统面板选择 **Save as PDF**。取消勾选第一页并保留第二页，保存到新文件。回读文件应只看到一张蓝色页面。若系统未报告确定的任务状态，请先核查输出再决定是否重试。
3. 点击 **Terminal** 打开 `/system/bin/sh`。工作目录是当前应用的缓存目录，权限与应用相同。点击 **Preview** 关闭会话并返回预览。

## 接入自己的应用

[场景入口](src/app.scoop) 在操作 1 成功后为当前窗口绑定打印桥，将操作 16 转给该登记，在操作 9 或场景结束时关闭它。把 `scoop.printing.ui` 包内的 `native/android/java/ScoopPrint.java` 与 `scoop.window` 0.1.8 的 Java 源码一起编译。详情见[宿主要求](../../src/scoop.printing.ui/README.md#android)。

[组件](src/view.scoop) 展示了挂载预览、通过用户手势调用系统打印面板、在窗口作用域中启动 PTY，以及卸载后关闭终端的流程。
