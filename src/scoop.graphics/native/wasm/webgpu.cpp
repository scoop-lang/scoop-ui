#include "../shared/graphics.h"

#if defined(SK_GRAPHITE) && defined(SK_DAWN) && __has_include(<webgpu/webgpu_cpp.h>)
#include "include/core/SkTiledImageUtils.h"
#include "include/gpu/graphite/BackendTexture.h"
#include "include/gpu/graphite/Context.h"
#include "include/gpu/graphite/ContextOptions.h"
#include "include/gpu/graphite/Image.h"
#include "include/gpu/graphite/ImageProvider.h"
#include "include/gpu/graphite/Recording.h"
#include "include/gpu/graphite/Surface.h"
#include "include/gpu/graphite/dawn/DawnBackendContext.h"
#include "include/gpu/graphite/dawn/DawnGraphiteTypes.h"
#include <emscripten.h>
#include <list>
#include <map>

namespace gr = skgpu::graphite;

// The SDK's JS handle registry and the canvas belong to this module instance.
// clang-format off
EM_JS_DEPS(scoop_webgpu, "$WebGPU,emwgpuCreateDevice,emwgpuCreateQueue,emwgpuCreateTexture");
EM_JS(void, declare_webgpu, (), {
  const w = Module["scoopWindow"];
  if (w) w.webgpuSupported = true;
});
EM_JS(WGPUDevice, bind_device, (WGPUInstance instance), {
  const w = Module["scoopWindow"];
  if (!w?.gpuDevice || w.closed || w.gpuError || w.gpuContext) return 0;
  let context;
  try {
    context = w.canvas.getContext("webgpu");
    if (!context) return 0;
    context.configure({device: w.gpuDevice, format: navigator.gpu.getPreferredCanvasFormat(),
      alphaMode: "premultiplied", usage: GPUTextureUsage.RENDER_ATTACHMENT |
        GPUTextureUsage.COPY_SRC | GPUTextureUsage.TEXTURE_BINDING});
    const handle = WebGPU.importJsDevice(w.gpuDevice, instance);
    if (handle) w.gpuContext = context;
    else context.unconfigure();
    return handle;
  } catch (_) {
    context?.unconfigure();
    return 0;
  }
});
EM_JS(void, unbind_device, (), {
  const w = Module["scoopWindow"];
  w.gpuContext?.unconfigure();
  w.gpuContext = undefined;
});
EM_JS(WGPUTexture, current_texture, (WGPUDevice device, int width, int height), {
  const w = Module["scoopWindow"];
  if (!w.gpuContext || w.closed || w.gpuError || w.canvas.width !== width ||
      w.canvas.height !== height) return 0;
  return WebGPU.importJsTexture(w.gpuContext.getCurrentTexture(), device);
});
EM_JS(WGPUTexture, element_texture, (WGPUDevice device, int id, int width, int height), {
  const w = Module["scoopWindow"], gpu = w.gpuDevice;
  const source = w.elementImage?.(id, width, height);
  if (!gpu || w.gpuError || !source) return 0;
  try {
    const size = {width, height};
    const texture = gpu.createTexture({size, format: "rgba8unorm",
      usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST |
             GPUTextureUsage.RENDER_ATTACHMENT});
    gpu.queue.drawElementImageToTexture({source}, {texture, size, premultipliedAlpha:true});
    return WebGPU.importJsTexture(texture, device);
  } catch (_) {
    return 0;
  }
});
// No Scoop callbacks are needed to retire the SDK's GPU state. Chain any
// older context on this same instance before the loader destroys the device.
EM_JS(void, defer_retirement, (void *context, uintptr_t callback), {
  const w = Module["scoopWindow"];
  const complete = wasmTable.get(callback);
  const drain = async () => {
    await w.gpuDevice.queue.onSubmittedWorkDone();
    while (!complete(context))
      await new Promise(resolve => setTimeout(resolve, 1));
  };
  w.gpuRetirement = Promise.all([w.gpuRetirement, drain()]);
});
// clang-format on

namespace {
__attribute__((constructor)) void announce() { declare_webgpu(); }

// Graphite drops raster images without an ImageProvider. Cache only within
// this recorder, including the subset coordinates in the image key.
class Images final : public gr::ImageProvider {
  using Key = std::array<uint32_t, SkTiledImageUtils::kNumImageKeyValues + 1>;
  using Entries = std::list<std::pair<Key, sk_sp<SkImage>>>;
  Entries recent;
  std::map<Key, Entries::iterator> cache;
  size_t used = 0;
  static constexpr size_t limit = 32u << 20;

  sk_sp<SkImage> findOrCreate(gr::Recorder *recorder, const SkImage *source,
                              SkImage::RequiredProperties props) override {
    Key key{};
    SkTiledImageUtils::GetImageKeyValues(source, key.data());
    key.back() = props.fMipmapped;
    if (auto found = cache.find(key); found != cache.end()) {
      recent.splice(recent.begin(), recent, found->second);
      return found->second->second;
    }
    auto image = SkImages::TextureFromImage(recorder, source, props);
    if (!image || image->textureSize() > limit)
      return image;
    while (used + image->textureSize() > limit || recent.size() >= 256) {
      used -= recent.back().second->textureSize();
      cache.erase(recent.back().first);
      recent.pop_back();
    }
    recent.emplace_front(key, image);
    cache.emplace(key, recent.begin());
    used += image->textureSize();
    return image;
  }
};

// Dawn delivers completion on the browser event loop. The last recording
// can still own GPU objects when the application's close callback returns.
int retire(void *pointer) {
  auto context = static_cast<gr::Context *>(pointer);
  context->checkAsyncWorkCompletion();
  if (context->hasUnfinishedGpuWork())
    return 0;
  delete context;
  return 1;
}
} // namespace

struct SGWebGPUDevice {
  wgpu::Instance instance;
  wgpu::Device device;
  std::unique_ptr<gr::Context> context;
  std::unique_ptr<gr::Recorder> recorder;
  bool active = false;

  bool initialize() {
    instance = wgpu::CreateInstance();
    if (!instance)
      return false;
    device = wgpu::Device::Acquire(bind_device(instance.Get()));
    if (!device)
      return false;
    active = true;
    gr::DawnBackendContext dawn;
    dawn.fInstance = instance;
    dawn.fDevice = device;
    dawn.fQueue = device.GetQueue();
    context = gr::ContextFactory::MakeDawn(dawn, gr::ContextOptions{});
    if (!context)
      return false;
    gr::RecorderOptions options;
    options.fImageProvider = sk_make_sp<Images>();
    recorder = context->makeRecorder(options);
    return !!recorder;
  }

  void close() {
    if (active)
      unbind_device();
    active = false;
  }
  ~SGWebGPUDevice() {
    close();
    recorder.reset();
    if (context)
      defer_retirement(context.release(), reinterpret_cast<uintptr_t>(retire));
  }
};

namespace {
struct Device final : SGObject {
  std::shared_ptr<SGWebGPUDevice> gpu = std::make_shared<SGWebGPUDevice>();
  ~Device() override { gpu->close(); }
};

struct Target final : SGTarget {
  bool prepareWrite() override {
    if (!graphite->active)
      return false;
    surface->getCanvas()->clear(SK_ColorTRANSPARENT);
    return true;
  }

  int32_t present() {
    if (!graphite->active)
      return -1;
    auto texture = wgpu::Texture::Acquire(current_texture(
        graphite->device.Get(), surface->width(), surface->height()));
    if (!texture)
      return -1;
    auto backend = gr::BackendTextures::MakeDawn(texture.Get());
    auto display = SkSurfaces::WrapBackendTexture(
        graphite->recorder.get(), backend, SkColorSpace::MakeSRGB(), nullptr);
    auto image = SkSurfaces::AsImage(surface);
    if (!display || !image)
      return 0;
    SkPaint paint;
    paint.setBlendMode(SkBlendMode::kSrc);
    display->getCanvas()->drawImage(image.get(), 0, 0, SkSamplingOptions(),
                                    &paint);
    auto recording = graphite->recorder->snap();
    if (!recording)
      return 0;
    gr::InsertRecordingInfo info;
    info.fRecording = recording.get();
    return graphite->context->insertRecording(info) &&
           graphite->context->submit(gr::SyncToCpu::kNo);
  }
};
} // namespace

extern "C" {
SGImage *scoop_graphics_webgpu_element(SGCanvas *canvas, int id, int width,
                                       int height) {
  auto device = canvas->context.graphite;
  if (!device || !device->active)
    return nullptr;
  auto texture = wgpu::Texture::Acquire(
      element_texture(device->device.Get(), id, width, height));
  if (!texture)
    return nullptr;
  auto backend = gr::BackendTextures::MakeDawn(texture.Get());
  // Skia retains the texture even after the Scoop owner releases its Image.
  auto image = SkImages::WrapTexture(
      device->recorder.get(), backend, kPremul_SkAlphaType,
      SkColorSpace::MakeSRGB(), skgpu::Origin::kTopLeft,
      [](void *value) { delete static_cast<wgpu::Texture *>(value); },
      new wgpu::Texture(std::move(texture)));
  return image ? new SGImage(std::move(image), canvas->context) : nullptr;
}

SGObject *scoop_graphics_webgpu_context() {
  try {
    auto owner = std::make_unique<Device>();
    return owner->gpu->initialize() ? owner.release() : nullptr;
  } catch (...) {
    return nullptr;
  }
}
SGTarget *scoop_graphics_webgpu_target(SGObject *owner, int width, int height) {
  try {
    auto target = std::make_unique<Target>();
    target->graphite = static_cast<Device *>(owner)->gpu;
    target->external = false;
    target->surface = SkSurfaces::RenderTarget(target->graphite->recorder.get(),
                                               sg_info(width, height));
    return target->surface ? target.release() : nullptr;
  } catch (...) {
    return nullptr;
  }
}
int32_t scoop_graphics_webgpu_present(SGTarget *target) {
  try {
    return static_cast<Target *>(target)->present();
  } catch (...) {
    return 0;
  }
}
}
#else
// The default sysroot has no Dawn dependency. A strict request fails before
// main because this build does not announce WebGPU support to the loader.
extern "C" {
SGImage *scoop_graphics_webgpu_element(SGCanvas *, int, int, int) {
  return nullptr;
}
SGObject *scoop_graphics_webgpu_context() { return nullptr; }
SGTarget *scoop_graphics_webgpu_target(SGObject *, int, int) { return nullptr; }
int32_t scoop_graphics_webgpu_present(SGTarget *) { return 0; }
}
#endif
