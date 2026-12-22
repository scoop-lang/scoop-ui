#pragma once

// Use the same Vulkan headers as the pinned Ganesh build, including on hosts
// that only have a runtime loader. No Vulkan symbols are linked into GLES apps.
#define SK_USE_INTERNAL_VULKAN_HEADERS
#include "../shared/gpu.h"
#include "include/gpu/ganesh/vk/GrVkBackendSurface.h"
#include "include/gpu/ganesh/vk/GrVkTypes.h"
#include "include/gpu/vk/VulkanBackendContext.h"
#include <memory>
#include <vector>

struct SGVkInstance {
  PFN_vkGetInstanceProcAddr get = nullptr;
  PFN_vkGetDeviceProcAddr getDevice = nullptr;
  VkInstance handle = VK_NULL_HANDLE;
  ~SGVkInstance();

  template <typename F> F proc(const char *name) const {
    return reinterpret_cast<F>(get(handle, name));
  }
};

struct SGVkDevice {
  std::shared_ptr<SGVkInstance> instance;
  VkPhysicalDevice physical = VK_NULL_HANDLE;
  VkDevice logical = VK_NULL_HANDLE;
  VkQueue queue = VK_NULL_HANDLE;
  uint32_t family = 0;
  ~SGVkDevice();

  template <typename F> F proc(const char *name) const {
    return reinterpret_cast<F>(instance->getDevice(logical, name));
  }
};

struct SGVkImage;
struct SGVkContext final : SGContext {
  std::shared_ptr<SGVkDevice> owner;
  std::vector<std::shared_ptr<SGVkImage>> images;
  uint64_t modifier = 0;
  uint32_t planes = 0;
};

bool sg_vk_probe_dmabuf(SGVkContext &, void *display);
bool sg_vk_drain(const SGDeviceInfo &device);
