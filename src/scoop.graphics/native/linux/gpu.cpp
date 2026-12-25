#include "../shared/gpu.h"
#if !defined(__OHOS__) && !defined(__ANDROID__)
#include "vulkan.h"
#endif
#include "include/gpu/ganesh/gl/GrGLBackendSurface.h"
#include <GLES3/gl3.h>

namespace {
#if !defined(__OHOS__) && !defined(__ANDROID__)
struct VulkanCompletion final : SGCompletion {
  SGDeviceInfo device;
  explicit VulkanCompletion(const SGDeviceInfo &info) : device(info) {}
  bool submit() override {
    std::unique_ptr<VulkanCompletion> self(this);
    return sg_vk_drain(device);
  }
};
#endif
struct GLCompletion final : SGCompletion {
  bool submit() override {
    // GL command submission and deletion already retain objects until their
    // last GPU use.
    std::unique_ptr<GLCompletion> self(this);
    glFlush();
    return true;
  }
};
} // namespace
std::unique_ptr<SGCompletion> sg_gpu_completion(const SGDeviceInfo &device,
                                                const GrBackendTexture &) {
#if !defined(__OHOS__) && !defined(__ANDROID__)
  if (device.backend == 4)
    return std::make_unique<VulkanCompletion>(device);
#endif
  return std::make_unique<GLCompletion>();
}
bool sg_gpu_drain_native(const SGDeviceInfo &device) {
#if !defined(__OHOS__) && !defined(__ANDROID__)
  if (device.backend == 4)
    return sg_vk_drain(device);
#endif
  glFinish();
  return true;
}

GrBackendFormat sg_gpu_format(const SGDeviceInfo &device, uint64_t format) {
#if !defined(__OHOS__) && !defined(__ANDROID__)
  if (device.backend == 4)
    return GrBackendFormats::MakeVk(static_cast<VkFormat>(format));
#endif
  return GrBackendFormats::MakeGL(static_cast<GrGLenum>(format));
}
bool sg_gpu_srgb(const SGDeviceInfo &device, uint64_t format) {
#if !defined(__OHOS__) && !defined(__ANDROID__)
  if (device.backend == 4)
    return format == VK_FORMAT_R8G8B8A8_SRGB;
#endif
  return format == GL_SRGB8_ALPHA8;
}
GrBackendTexture sg_gpu_import(const SGDeviceInfo &device,
                               SGTextureInfo texture, int width, int height,
                               uint64_t format) {
#if !defined(__OHOS__) && !defined(__ANDROID__)
  if (device.backend == 4) {
    GrVkImageInfo info;
    info.fImage = (VkImage)texture.pointer;
    info.fFormat = static_cast<VkFormat>(format);
    info.fLevelCount = 1;
    info.fImageLayout = static_cast<VkImageLayout>(texture.state);
    info.fCurrentQueueFamily = device.family;
    info.fImageUsageFlags = VK_IMAGE_USAGE_SAMPLED_BIT |
                            VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                            VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    return GrBackendTextures::MakeVk(width, height, info);
  }
#endif
  if (!glIsTexture(texture.name))
    return {};
  GrGLTextureInfo info = {GL_TEXTURE_2D, texture.name,
                          static_cast<GrGLenum>(format)};
  return GrBackendTextures::MakeGL(width, height, skgpu::Mipmapped::kNo, info);
}
SGTextureInfo sg_gpu_texture(const GrBackendTexture &texture) {
#if !defined(__OHOS__) && !defined(__ANDROID__)
  if (texture.backend() == GrBackendApi::kVulkan) {
    GrVkImageInfo vk;
    return GrBackendTextures::GetVkImageInfo(texture, &vk)
               ? SGTextureInfo{vk.fImage, 0,
                               static_cast<uint32_t>(vk.fImageLayout)}
               : SGTextureInfo{};
  }
#endif
  GrGLTextureInfo info;
  return GrBackendTextures::GetGLTextureInfo(texture, &info)
             ? SGTextureInfo{nullptr, info.fID, 0}
             : SGTextureInfo{};
}
