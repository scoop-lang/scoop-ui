#pragma once

#define SK_USE_INTERNAL_VULKAN_HEADERS
#include "include/private/gpu/vk/SkiaVulkan.h"
#include <dlfcn.h>

// A small external producer. Use the already loaded Vulkan device and queue,
// with no dependency on Ganesh or a system Vulkan SDK.
struct VulkanFrame {
  VkDevice device;
  VkQueue queue;
  VkCommandPool pool = VK_NULL_HANDLE;
  VkImage image = VK_NULL_HANDLE;
  VkDeviceMemory memory = VK_NULL_HANDLE;
  PFN_vkGetDeviceProcAddr get = nullptr;

  VulkanFrame(VkDevice device, VkQueue queue) : device(device), queue(queue) {}
  template <typename F> F proc(const char *name) {
    return reinterpret_cast<F>(get(device, name));
  }
  ~VulkanFrame() {
    if (pool)
      proc<PFN_vkDestroyCommandPool>("vkDestroyCommandPool")(device, pool,
                                                             nullptr);
    if (image)
      proc<PFN_vkDestroyImage>("vkDestroyImage")(device, image, nullptr);
    if (memory)
      proc<PFN_vkFreeMemory>("vkFreeMemory")(device, memory, nullptr);
  }
  bool init(VkPhysicalDevice physical, uint32_t family, uint32_t width,
            uint32_t height, VkFormat format) {
    static void *loader = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    if (!loader)
      return false;
    get = reinterpret_cast<PFN_vkGetDeviceProcAddr>(
        dlsym(loader, "vkGetDeviceProcAddr"));
    auto properties = reinterpret_cast<PFN_vkGetPhysicalDeviceMemoryProperties>(
        dlsym(loader, "vkGetPhysicalDeviceMemoryProperties"));
    if (!get || !properties)
      return false;
    VkCommandPoolCreateInfo commands{};
    commands.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    commands.queueFamilyIndex = family;
    if (proc<PFN_vkCreateCommandPool>("vkCreateCommandPool")(
            device, &commands, nullptr, &pool) != VK_SUCCESS)
      return false;
    VkImageCreateInfo desc{};
    desc.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    desc.imageType = VK_IMAGE_TYPE_2D;
    desc.format = format;
    desc.extent = {width, height, 1};
    desc.mipLevels = desc.arrayLayers = 1;
    desc.samples = VK_SAMPLE_COUNT_1_BIT;
    desc.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                 VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    if (proc<PFN_vkCreateImage>("vkCreateImage")(device, &desc, nullptr,
                                                 &image) != VK_SUCCESS)
      return false;
    VkMemoryRequirements req;
    proc<PFN_vkGetImageMemoryRequirements>("vkGetImageMemoryRequirements")(
        device, image, &req);
    VkPhysicalDeviceMemoryProperties types;
    properties(physical, &types);
    VkMemoryAllocateInfo alloc{};
    alloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    alloc.allocationSize = req.size;
    for (uint32_t i = 0; i < types.memoryTypeCount; ++i) {
      if (!(req.memoryTypeBits & (1u << i)) ||
          (types.memoryTypes[i].propertyFlags &
           (VK_MEMORY_PROPERTY_PROTECTED_BIT |
            VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT)))
        continue;
      alloc.memoryTypeIndex = i;
      if (proc<PFN_vkAllocateMemory>("vkAllocateMemory")(
              device, &alloc, nullptr, &memory) == VK_SUCCESS)
        return proc<PFN_vkBindImageMemory>("vkBindImageMemory")(
                   device, image, memory, 0) == VK_SUCCESS &&
               fill(image, VK_IMAGE_LAYOUT_UNDEFINED, {});
    }
    return false;
  }
  bool fill(VkImage target, VkImageLayout layout, VkClearColorValue color) {
    VkCommandBufferAllocateInfo allocation{};
    allocation.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    allocation.commandPool = pool;
    allocation.commandBufferCount = 1;
    VkCommandBuffer cmd;
    VkCommandBufferBeginInfo begin{};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (proc<PFN_vkAllocateCommandBuffers>("vkAllocateCommandBuffers")(
            device, &allocation, &cmd) != VK_SUCCESS ||
        proc<PFN_vkBeginCommandBuffer>("vkBeginCommandBuffer")(cmd, &begin) !=
            VK_SUCCESS)
      return false;
    auto barrier = proc<PFN_vkCmdPipelineBarrier>("vkCmdPipelineBarrier");
    VkImageMemoryBarrier transition{};
    transition.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    transition.srcQueueFamilyIndex = transition.dstQueueFamilyIndex =
        VK_QUEUE_FAMILY_IGNORED;
    transition.image = target;
    transition.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    transition.oldLayout = layout;
    transition.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    transition.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
    transition.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier(cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
            VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1,
            &transition);
    proc<PFN_vkCmdClearColorImage>("vkCmdClearColorImage")(
        cmd, target, transition.newLayout, &color, 1,
        &transition.subresourceRange);
    transition.oldLayout = transition.newLayout;
    transition.newLayout =
        layout == VK_IMAGE_LAYOUT_UNDEFINED ? VK_IMAGE_LAYOUT_GENERAL : layout;
    transition.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    transition.dstAccessMask =
        VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
    barrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
            VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1,
            &transition);
    VkSubmitInfo submission{};
    submission.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submission.commandBufferCount = 1;
    submission.pCommandBuffers = &cmd;
    return proc<PFN_vkEndCommandBuffer>("vkEndCommandBuffer")(cmd) ==
               VK_SUCCESS &&
           proc<PFN_vkQueueSubmit>("vkQueueSubmit")(
               queue, 1, &submission, VK_NULL_HANDLE) == VK_SUCCESS;
  }
  bool drain() {
    return proc<PFN_vkQueueWaitIdle>("vkQueueWaitIdle")(queue) == VK_SUCCESS;
  }
};
