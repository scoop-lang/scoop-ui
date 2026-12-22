#include "vulkan.h"
#include "include/gpu/ganesh/GrContextOptions.h"
#include "include/gpu/ganesh/SkSurfaceGanesh.h"
#include "include/gpu/ganesh/vk/GrVkDirectContext.h"
#include "include/gpu/vk/VulkanExtensions.h"
#include "src/gpu/vk/vulkanmemoryallocator/VulkanMemoryAllocatorPriv.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <iterator>

namespace {
// Keep the loader resident as long as any Vulkan entry point can be called.
PFN_vkGetInstanceProcAddr loader() {
  static auto get = [] {
    void *library = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    return library ? reinterpret_cast<PFN_vkGetInstanceProcAddr>(
                         dlsym(library, "vkGetInstanceProcAddr"))
                   : nullptr;
  }();
  return get;
}

std::shared_ptr<SGVkInstance> createInstance() {
  auto instance = std::make_shared<SGVkInstance>();
  instance->get = loader();
  if (!instance->get)
    return {};
  auto create = instance->proc<PFN_vkCreateInstance>("vkCreateInstance");
  VkApplicationInfo app{};
  app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
  app.pApplicationName = "Scoop";
  app.apiVersion = VK_API_VERSION_1_1;
  VkInstanceCreateInfo info{};
  info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
  info.pApplicationInfo = &app;
  if (!create || create(&info, nullptr, &instance->handle) != VK_SUCCESS)
    return {};
  instance->getDevice =
      instance->proc<PFN_vkGetDeviceProcAddr>("vkGetDeviceProcAddr");
  return instance->getDevice ? instance : nullptr;
}

bool createDevice(SGVkDevice &device, bool window,
                  skgpu::VulkanExtensions &extensions,
                  skgpu::VulkanBackendContext &backend,
                  VkPhysicalDeviceFeatures &features) {
  auto &instance = *device.instance;
  const char *required[] = {
      VK_KHR_EXTERNAL_MEMORY_FD_EXTENSION_NAME,
      VK_EXT_EXTERNAL_MEMORY_DMA_BUF_EXTENSION_NAME,
      VK_KHR_IMAGE_FORMAT_LIST_EXTENSION_NAME,
      VK_EXT_IMAGE_DRM_FORMAT_MODIFIER_EXTENSION_NAME,
      VK_EXT_QUEUE_FAMILY_FOREIGN_EXTENSION_NAME,
      VK_KHR_EXTERNAL_SEMAPHORE_FD_EXTENSION_NAME,
  };
  uint32_t extensionCount = window ? std::size(required) : 0;
  if (window) {
    auto enumerate = instance.proc<PFN_vkEnumerateDeviceExtensionProperties>(
        "vkEnumerateDeviceExtensionProperties");
    uint32_t count = 0;
    if (enumerate(device.physical, nullptr, &count, nullptr) != VK_SUCCESS)
      return false;
    std::vector<VkExtensionProperties> available(count);
    if (enumerate(device.physical, nullptr, &count, available.data()) !=
        VK_SUCCESS)
      return false;
    for (auto name : required)
      if (std::none_of(available.begin(), available.end(),
                       [name](const auto &e) {
                         return !std::strcmp(e.extensionName, name);
                       }))
        return false;
  }
  auto getQueues = instance.proc<PFN_vkGetPhysicalDeviceQueueFamilyProperties>(
      "vkGetPhysicalDeviceQueueFamilyProperties");
  uint32_t count = 0;
  getQueues(device.physical, &count, nullptr);
  std::vector<VkQueueFamilyProperties> families(count);
  getQueues(device.physical, &count, families.data());
  while (device.family < count &&
         !(families[device.family].queueFlags & VK_QUEUE_GRAPHICS_BIT))
    ++device.family;
  if (device.family == count)
    return false;
  float priority = 1.f;
  VkDeviceQueueCreateInfo queue{};
  queue.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
  queue.queueFamilyIndex = device.family;
  queue.queueCount = 1;
  queue.pQueuePriorities = &priority;
  instance.proc<PFN_vkGetPhysicalDeviceFeatures>("vkGetPhysicalDeviceFeatures")(
      device.physical, &features);
  features.robustBufferAccess = VK_FALSE;
  VkDeviceCreateInfo info{};
  info.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
  info.queueCreateInfoCount = 1;
  info.pQueueCreateInfos = &queue;
  info.pEnabledFeatures = &features;
  info.enabledExtensionCount = extensionCount;
  info.ppEnabledExtensionNames = required;
  if (instance.proc<PFN_vkCreateDevice>("vkCreateDevice")(
          device.physical, &info, nullptr, &device.logical) != VK_SUCCESS)
    return false;
  device.proc<PFN_vkGetDeviceQueue>("vkGetDeviceQueue")(
      device.logical, device.family, 0, &device.queue);
  backend.fInstance = instance.handle;
  backend.fPhysicalDevice = device.physical;
  backend.fDevice = device.logical;
  backend.fQueue = device.queue;
  backend.fGraphicsQueueIndex = device.family;
  backend.fMaxAPIVersion = VK_API_VERSION_1_1;
  backend.fGetProc = [get = instance.get, getDevice = instance.getDevice](
                         const char *name, VkInstance i, VkDevice d) {
    return d ? getDevice(d, name) : get(i, name);
  };
  extensions.init(backend.fGetProc, instance.handle, device.physical, 0,
                  nullptr, extensionCount, required);
  backend.fVkExtensions = &extensions;
  backend.fDeviceFeatures = &features;
  backend.fMemoryAllocator =
      skgpu::VulkanMemoryAllocators::Make(backend, skgpu::ThreadSafe{true});
  return !!backend.fMemoryAllocator;
}

std::unique_ptr<SGVkContext>
createContext(const std::shared_ptr<SGVkInstance> &instance,
              VkPhysicalDevice physical, void *display) {
  VkPhysicalDeviceProperties properties;
  instance->proc<PFN_vkGetPhysicalDeviceProperties>(
      "vkGetPhysicalDeviceProperties")(physical, &properties);
  if (properties.apiVersion < VK_API_VERSION_1_1)
    return {};
  auto context = std::make_unique<SGVkContext>();
  auto device = std::make_shared<SGVkDevice>();
  device->instance = instance;
  device->physical = physical;
  context->owner = device;
  VkPhysicalDeviceFeatures features{};
  skgpu::VulkanExtensions extensions;
  skgpu::VulkanBackendContext backend;
  if (!createDevice(*device, display != nullptr, extensions, backend, features))
    return {};
  // Snapshots and canvas devices may outlive the original Scoop context.
  GrContextOptions options;
  options.fContextDeleteContext = new std::shared_ptr<SGVkDevice>(device);
  options.fContextDeleteProc = [](void *data) {
    delete static_cast<std::shared_ptr<SGVkDevice> *>(data);
  };
  context->context = GrDirectContexts::MakeVulkan(backend, options);
  if (!context->context)
    return {};
  context->device = {4,
                     instance->handle,
                     physical,
                     device->logical,
                     device->queue,
                     device->family};
  if (display && !sg_vk_probe_dmabuf(*context, display)) {
    if (std::getenv("SCOOP_RENDERER_DEBUG"))
      std::fprintf(stderr, "Scoop: no compatible GTK DMA-BUF on %s\n",
                   properties.deviceName);
    return {};
  }
  if (std::getenv("SCOOP_RENDERER_DEBUG"))
    std::fprintf(stderr, "Scoop: Ganesh Vulkan on %s (%s)\n",
                 properties.deviceName, display ? "GTK DMA-BUF" : "offscreen");
  return context;
}
} // namespace

SGVkInstance::~SGVkInstance() {
  if (handle)
    proc<PFN_vkDestroyInstance>("vkDestroyInstance")(handle, nullptr);
}
SGVkDevice::~SGVkDevice() {
  if (logical)
    proc<PFN_vkDestroyDevice>("vkDestroyDevice")(logical, nullptr);
}

bool sg_vk_drain(const SGDeviceInfo &info) {
  auto wait = reinterpret_cast<PFN_vkQueueWaitIdle>(
      loader()((VkInstance)info.first, "vkQueueWaitIdle"));
  return wait && wait((VkQueue)info.fourth) == VK_SUCCESS;
}

extern "C" SGVkContext *scoop_graphics_vk_context(void *display) {
  try {
    auto instance = createInstance();
    if (!instance)
      return nullptr;
    auto enumerate = instance->proc<PFN_vkEnumeratePhysicalDevices>(
        "vkEnumeratePhysicalDevices");
    uint32_t count = 0;
    if (enumerate(instance->handle, &count, nullptr) != VK_SUCCESS)
      return nullptr;
    std::vector<VkPhysicalDevice> devices(count);
    if (enumerate(instance->handle, &count, devices.data()) != VK_SUCCESS)
      return nullptr;
    for (auto physical : devices)
      if (auto result = createContext(instance, physical, display))
        return result.release();
  } catch (...) {
  }
  if (std::getenv("SCOOP_RENDERER_DEBUG"))
    std::fprintf(stderr, "Scoop: no usable Ganesh Vulkan device\n");
  return nullptr;
}

extern "C" SGTarget *
scoop_graphics_vk_offscreen(SGVkContext *ctx, int32_t width, int32_t height) {
  try {
    auto result = std::make_unique<SGTarget>();
    result->context = ctx->context;
    result->device = ctx->device;
    result->external = false;
    result->surface = SkSurfaces::RenderTarget(
        ctx->context.get(), skgpu::Budgeted::kYes, sg_info(width, height));
    return result->surface ? result.release() : nullptr;
  } catch (...) {
    return nullptr;
  }
}
