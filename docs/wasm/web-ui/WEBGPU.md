# Wasm Gallery 可选 WebGPU 后端设计

## 目标与选择

在本机 Apple M3 Ultra、无头 Chrome 159、500 × 740 CSS 像素、DPR 2 下，使用项目锁定的 Skia 构建 Gallery。九组全新浏览器进程中，首次非空画面中位数为纯 WebGL 2 的 283.3 ms 和 WebGPU 的 272.1 ms。刷新周期内错开启动时刻的结果也显示首屏收益。长时间动画和玻璃切换的帧间隔 P95 均约为 16.67 ms，WebGPU 主线程开销通常更高。原型多约 329 KiB 的 gzip 下载量，远程初次加载可能更慢。

提供显式开启的构建和运行选项，适合已缓存或本地部署的应用。普通构建不增加 WebGPU 依赖。保留 raster 默认值、严格 webgl2 和 auto 的 WebGL 2 优先策略。仅显式 webgpu 使用 Graphite 和 Dawn。采用已验证的离屏绘制路径，首次可见时间与延迟绑定画布的方案相近，支持现有帧取消和离屏语义。

## 组件与生命周期

- Scoop 的 Wasm 构建脚本为浏览器选择 Emdawnwebgpu，保留现有 Ganesh。通过 WebGPU 专用构建配置启用 Skia 适配补丁，系统库、头文件和应用链接使用同一版本的 SDK。其他目标保持原设置。
- 混合应用的装载器并行编译 Wasm 和申请设备。每次运行拥有自己的设备。严格请求缺少接口、设备、匹配的原生库或画布上下文时明确报错。画布绑定后不尝试切换后端。关闭、启动失败和设备丢失都必须清理，设备丢失通过应用完成信号通知调用方，允许重新挂载。
- scoop.graphics 持有 Graphite 的 Context、Recorder、有限容量的图像缓存和目标。保存绘制结果，只有有效的 submit 才取得当前纹理，合成并异步提交。浏览器主线程不阻塞等待 GPU。跟踪离屏图像的设备归属，维护生命周期和跨设备检查。
- scoop.surface 在已有帧获取、绘制、提交和尺寸变更流程中接入该目标。保留 WebGL 2 丢失和恢复处理。无原生 WebGPU 支持的构建仍能使用原有接口。

## 验证与交付

用完整 Gallery 对照目录滚动、文本编辑、GIF / Sprite 和玻璃切换，另测首屏。检查设备不可用、失败后的清理、尺寸变化、重复挂载和失效设备。记录构建和显式启用方法。按改动升级 Cone 版本及最低依赖，分开提交 UI 与工具链配套修改，检查 PR、主线和注册表发布结果。

## 构建与运行

本地准备系统库和公共头后，激活 Emscripten 7.0.5，从本仓库根目录构建。使用支持 Wasm SIMD128 的运行环境。要选用带 Graphite 的预编译 SDK，在准备 Skia 时加 `--webgpu`。此选项仅用于 Wasm GC。SDK 首次使用时会取得 [Emdawnwebgpu port](https://emscripten.org/docs/porting/multimedia_and_graphics/WebGPU-support.html)。

```sh
target=wasm32-unknown-wasmgc
python3 scripts/build_skia.py --target "$target" --webgpu \
  --build-dir "$work/skia" --prefix "$SCOOP_SYSROOT/lib/$target"
```

注册表的 `scoop.graphics` 0.1.5 带有双后端静态库，使用该包时跳过准备 Skia 的步骤。应用要同时选择 WebGPU 的头文件和链接依赖。Scoop 会先预处理翻译单元，SDK 在编译已预处理的输入时仍传入头文件路径，因此仅为这次构建关闭相关的未使用参数警告。不同 SDK 参数使用独立的缓存目录。未传入 port 时不需要 Dawn 的 JS 绑定。

```sh
EMCC_CFLAGS="--use-port=emdawnwebgpu -Wno-unused-command-line-argument" \
  scoop build "$app" --target "$target" --release --cache-dir "$work/cache-webgpu" -o app.web
```

```js
import run from "./app.web/app.mjs"
const app = await run({ canvas: document.querySelector("canvas"), renderer: "webgpu" })
await app.done
```

页面需要安全上下文和独立的 CSS 画布尺寸。设备丢失时 `done` 拒绝。主动关闭时先调用 `app.close()`，再等待 `done`。同一画布可以重新挂载 WebGPU。切换到 WebGL 2 或 Raster 需要新画布。

## 复验

[工具链 CI](https://github.com/scoop-lang/scoop/blob/main/.github/workflows/ci.yml) 在本地注册表暂存 Cone，再用 [prepare.py](https://github.com/scoop-lang/scoop/blob/main/tests/web/prepare.py) 构建应用。以下浏览器命令从工具链仓库根目录运行。对 Chromium 设置 `SCOOP_TEST_WEBGPU=1` 可强制要求适配器，设为 `auto` 时由浏览器探测。缺少适配器的严格请求在所有引擎上都要失败，不得绑定其他画布类型。

```sh
SCOOP_TEST_WEBGPU=1 node tests/web/browser.mjs chromium "$apps" \
  noAdapter webgpuLifetime galleryWebGPU galleryWebGPUTasks galleryWebGPUTour galleryGpu
```

实测使用 Chrome 159.0.8154.108。首屏按浏览器合成输出中首次出现 Gallery 内容计时，包含本机加载和设备申请。另用 18 组按刷新周期错开启动的对照，WebGL 2 与 WebGPU 的中位数分别为 281.4 和 272.3 ms。逐组求差后平均提前 8.1 ms，有 8 组提前约一次刷新，逐组差值中位数为 1.4 ms。交互场景在 DPR 2 轮换六轮，每场景预热 20 个刷新周期、采样 80 个周期。DPR 4 三轮的刷新间隔 P95 同样约为 16.67 ms。没有据此推断其他硬件、网络或刷新率的结果。
