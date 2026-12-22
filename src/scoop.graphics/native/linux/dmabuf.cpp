#include "vulkan.h"

#include "include/gpu/ganesh/SkSurfaceGanesh.h"
#include "include/gpu/ganesh/vk/GrVkBackendSemaphore.h"
#include "include/gpu/vk/VulkanMutableTextureState.h"
#include <algorithm>
#include <cstdlib>
#include <linux/dma-buf.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <unistd.h>
#define GDK_VERSION_MIN_REQUIRED GDK_VERSION_4_14
#define GDK_VERSION_MAX_ALLOWED GDK_VERSION_4_14
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-value"
#include <gtk/gtk.h>
#pragma clang diagnostic pop

// Linux 6.0 added the sync_file ioctls. A distro's build headers can be
// older than its running kernel, so also probe the ioctl on a real DMA-BUF.
#ifndef DMA_BUF_IOCTL_IMPORT_SYNC_FILE
struct dma_buf_import_sync_file {
  __u32 flags;
  __s32 fd;
};
struct dma_buf_export_sync_file {
  __u32 flags;
  __s32 fd;
};
#define DMA_BUF_IOCTL_IMPORT_SYNC_FILE                                         \
  _IOW(DMA_BUF_BASE, 3, struct dma_buf_import_sync_file)
#define DMA_BUF_IOCTL_EXPORT_SYNC_FILE                                         \
  _IOWR(DMA_BUF_BASE, 2, struct dma_buf_export_sync_file)
#endif

namespace {
constexpr uint32_t kARGB8888 = 'A' | ('R' << 8) | ('2' << 16) | ('4' << 24);
constexpr VkFormat kFormat = VK_FORMAT_B8G8R8A8_UNORM;
constexpr VkImageUsageFlags kUsage =
    VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
    VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT |
    VK_IMAGE_USAGE_INPUT_ATTACHMENT_BIT;
constexpr auto kDmaBuf = VK_EXTERNAL_MEMORY_HANDLE_TYPE_DMA_BUF_BIT_EXT;
constexpr auto kSyncFd = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT;
using Image = std::shared_ptr<SGVkImage>;
void releaseImage(void *p) { delete static_cast<Image *>(p); }
struct WindowTarget final : SGTarget {
  Image image;
  sk_sp<SkSurface> output;
};
} // namespace

// Skia, GDK and the pool each hold independent references. A GDK texture can
// be released after its originating window and Ganesh context have gone away.
struct SGVkImage {
  std::shared_ptr<SGVkDevice> owner;
  VkImage image = VK_NULL_HANDLE;
  VkDeviceMemory memory = VK_NULL_HANDLE;
  VkSemaphore signal = VK_NULL_HANDLE;
  int fd = -1;
  int width = 0, height = 0;
  uint64_t modifier = 0;
  uint32_t planes = 0;
  VkSubresourceLayout layout[4]{};

  ~SGVkImage() {
    if (fd >= 0)
      close(fd);
    if (signal)
      owner->proc<PFN_vkDestroySemaphore>("vkDestroySemaphore")(
          owner->logical, signal, nullptr);
    if (image)
      owner->proc<PFN_vkDestroyImage>("vkDestroyImage")(owner->logical, image,
                                                        nullptr);
    if (memory)
      owner->proc<PFN_vkFreeMemory>("vkFreeMemory")(owner->logical, memory,
                                                    nullptr);
  }

  bool idle() const {
    // Wait for neither GTK nor a compositor on the UI thread. Skip buffers
    // that still have implicit reader/writer fences.
    pollfd p{fd, POLLOUT, 0};
    return poll(&p, 1, 0) == 1 && p.revents == POLLOUT;
  }
};

namespace {
bool exportable(const SGVkDevice &device, uint64_t modifier) {
  VkPhysicalDeviceImageDrmFormatModifierInfoEXT drm{};
  drm.sType =
      VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_DRM_FORMAT_MODIFIER_INFO_EXT;
  drm.drmFormatModifier = modifier;
  drm.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  VkPhysicalDeviceExternalImageFormatInfo ext{};
  ext.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_IMAGE_FORMAT_INFO;
  ext.pNext = &drm;
  ext.handleType = kDmaBuf;
  VkPhysicalDeviceImageFormatInfo2 info{};
  info.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_IMAGE_FORMAT_INFO_2;
  info.pNext = &ext;
  info.type = VK_IMAGE_TYPE_2D;
  info.tiling = VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT;
  info.format = kFormat;
  info.usage = kUsage;
  VkExternalImageFormatProperties external{};
  external.sType = VK_STRUCTURE_TYPE_EXTERNAL_IMAGE_FORMAT_PROPERTIES;
  VkImageFormatProperties2 properties{};
  properties.sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_PROPERTIES_2;
  properties.pNext = &external;
  auto query =
      device.instance->proc<PFN_vkGetPhysicalDeviceImageFormatProperties2>(
          "vkGetPhysicalDeviceImageFormatProperties2");
  return query(device.physical, &info, &properties) == VK_SUCCESS &&
         (external.externalMemoryProperties.externalMemoryFeatures &
          VK_EXTERNAL_MEMORY_FEATURE_EXPORTABLE_BIT);
}

Image allocateImage(SGVkContext &ctx, int width, int height) {
  auto result = std::make_shared<SGVkImage>();
  result->owner = ctx.owner;
  result->width = width;
  result->height = height;
  result->planes = ctx.planes;
  result->modifier = ctx.modifier;
  auto &vk = *ctx.owner;
  VkImageDrmFormatModifierListCreateInfoEXT modifiers{};
  modifiers.sType =
      VK_STRUCTURE_TYPE_IMAGE_DRM_FORMAT_MODIFIER_LIST_CREATE_INFO_EXT;
  modifiers.drmFormatModifierCount = 1;
  modifiers.pDrmFormatModifiers = &ctx.modifier;
  VkExternalMemoryImageCreateInfo external{};
  external.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO;
  external.pNext = &modifiers;
  external.handleTypes = kDmaBuf;
  VkImageCreateInfo create{};
  create.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
  create.pNext = &external;
  create.imageType = VK_IMAGE_TYPE_2D;
  create.extent = {uint32_t(width), uint32_t(height), 1};
  create.format = kFormat;
  create.mipLevels = 1;
  create.arrayLayers = 1;
  create.samples = VK_SAMPLE_COUNT_1_BIT;
  create.tiling = VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT;
  create.usage = kUsage;
  create.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  if (vk.proc<PFN_vkCreateImage>("vkCreateImage")(vk.logical, &create, nullptr,
                                                  &result->image) != VK_SUCCESS)
    return {};
  VkMemoryRequirements req;
  vk.proc<PFN_vkGetImageMemoryRequirements>("vkGetImageMemoryRequirements")(
      vk.logical, result->image, &req);
  VkPhysicalDeviceMemoryProperties memory;
  vk.instance->proc<PFN_vkGetPhysicalDeviceMemoryProperties>(
      "vkGetPhysicalDeviceMemoryProperties")(vk.physical, &memory);
  VkMemoryDedicatedAllocateInfo dedicated{};
  dedicated.sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO;
  dedicated.image = result->image;
  VkExportMemoryAllocateInfo exportInfo{};
  exportInfo.sType = VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO;
  exportInfo.pNext = &dedicated;
  exportInfo.handleTypes = kDmaBuf;
  VkMemoryAllocateInfo alloc{};
  alloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
  alloc.pNext = &exportInfo;
  alloc.allocationSize = req.size;
  // A linear DMA-BUF may cross GPUs. Prefer shared system memory when
  // available: device-local VRAM can be impossible for the other GPU to import.
  alloc.memoryTypeIndex = UINT32_MAX;
  for (uint32_t i = 0; i < memory.memoryTypeCount; ++i) {
    if (!(req.memoryTypeBits & (1u << i)))
      continue;
    auto flags = memory.memoryTypes[i].propertyFlags;
    if (flags & (VK_MEMORY_PROPERTY_PROTECTED_BIT |
                 VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT))
      continue;
    if (alloc.memoryTypeIndex == UINT32_MAX)
      alloc.memoryTypeIndex = i;
    bool local = flags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    if (ctx.modifier == 0
            ? !local && (flags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT)
            : local) {
      alloc.memoryTypeIndex = i;
      break;
    }
  }
  if (alloc.memoryTypeIndex == UINT32_MAX ||
      vk.proc<PFN_vkAllocateMemory>("vkAllocateMemory")(
          vk.logical, &alloc, nullptr, &result->memory) != VK_SUCCESS ||
      vk.proc<PFN_vkBindImageMemory>("vkBindImageMemory")(
          vk.logical, result->image, result->memory, 0) != VK_SUCCESS)
    return {};

  VkMemoryGetFdInfoKHR fdInfo{};
  fdInfo.sType = VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR;
  fdInfo.handleType = kDmaBuf;
  fdInfo.memory = result->memory;
  if (vk.proc<PFN_vkGetMemoryFdKHR>("vkGetMemoryFdKHR")(
          vk.logical, &fdInfo, &result->fd) != VK_SUCCESS)
    return {};
  for (uint32_t i = 0; i < ctx.planes; ++i) {
    VkImageSubresource sub{
        uint32_t(VK_IMAGE_ASPECT_MEMORY_PLANE_0_BIT_EXT) << i, 0, 0};
    vk.proc<PFN_vkGetImageSubresourceLayout>("vkGetImageSubresourceLayout")(
        vk.logical, result->image, &sub, &result->layout[i]);
    if (result->layout[i].offset > UINT32_MAX ||
        result->layout[i].rowPitch > UINT32_MAX)
      return {};
  }
  VkExportSemaphoreCreateInfo exportSemaphore{};
  exportSemaphore.sType = VK_STRUCTURE_TYPE_EXPORT_SEMAPHORE_CREATE_INFO;
  exportSemaphore.handleTypes = kSyncFd;
  VkSemaphoreCreateInfo semaphore{};
  semaphore.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
  semaphore.pNext = &exportSemaphore;
  if (vk.proc<PFN_vkCreateSemaphore>("vkCreateSemaphore")(
          vk.logical, &semaphore, nullptr, &result->signal) != VK_SUCCESS)
    return {};
  return result;
}

GdkTexture *textureFor(GdkDisplay *display, const Image &image) {
  auto hold = std::make_unique<Image>(image);
  auto *builder = gdk_dmabuf_texture_builder_new();
  gdk_dmabuf_texture_builder_set_display(builder, display);
  gdk_dmabuf_texture_builder_set_width(builder, image->width);
  gdk_dmabuf_texture_builder_set_height(builder, image->height);
  gdk_dmabuf_texture_builder_set_fourcc(builder, kARGB8888);
  gdk_dmabuf_texture_builder_set_premultiplied(builder, TRUE);
  gdk_dmabuf_texture_builder_set_modifier(builder, image->modifier);
  gdk_dmabuf_texture_builder_set_n_planes(builder, image->planes);
  for (uint32_t i = 0; i < image->planes; ++i) {
    gdk_dmabuf_texture_builder_set_fd(builder, i, image->fd);
    gdk_dmabuf_texture_builder_set_offset(builder, i, image->layout[i].offset);
    gdk_dmabuf_texture_builder_set_stride(builder, i,
                                          image->layout[i].rowPitch);
  }
  GError *error = nullptr;
  auto *texture = gdk_dmabuf_texture_builder_build(builder, releaseImage,
                                                   hold.get(), &error);
  if (texture)
    hold.release();
  if (error && std::getenv("SCOOP_RENDERER_DEBUG"))
    g_printerr("Scoop: DMA-BUF: %s\n", error->message);
  g_clear_error(&error);
  g_object_unref(builder);
  return texture;
}

std::unique_ptr<WindowTarget> wrap(SGVkContext &ctx, Image image, bool reused) {
  if (!image)
    return {};
  auto result = std::make_unique<WindowTarget>();
  result->context = ctx.context;
  result->device = ctx.device;
  GrVkImageInfo info;
  if (reused) {
    info.fImageLayout = VK_IMAGE_LAYOUT_GENERAL;
    info.fCurrentQueueFamily = VK_QUEUE_FAMILY_FOREIGN_EXT;
  }
  info.fImage = image->image;
  info.fImageTiling = VK_IMAGE_TILING_DRM_FORMAT_MODIFIER_EXT;
  info.fFormat = kFormat;
  info.fImageUsageFlags = kUsage;
  info.fLevelCount = 1;
  auto backend =
      GrBackendRenderTargets::MakeVk(image->width, image->height, info);
  result->output = SkSurfaces::WrapBackendRenderTarget(
      ctx.context.get(), backend, kTopLeft_GrSurfaceOrigin,
      kBGRA_8888_SkColorType, SkColorSpace::MakeSRGB(), nullptr, releaseImage,
      new Image(image));
  if (!result->output)
    return {};
  // Keep backdrop reads on a Ganesh-managed render target. The exportable
  // image may be linear or backed by system memory on a discrete GPU.
  result->surface = SkSurfaces::RenderTarget(
      ctx.context.get(), skgpu::Budgeted::kYes, result->output->imageInfo());
  if (!result->surface)
    return {};
  result->surface->getCanvas()->clear(SK_ColorTRANSPARENT);
  result->image = std::move(image);
  return result;
}

bool submit(WindowTarget &target) {
  // Replace every pixel, including alpha, even when GTK returns a used image.
  SkPaint copy;
  copy.setBlendMode(SkBlendMode::kSrc);
  target.surface->draw(target.output->getCanvas(), 0, 0, SkSamplingOptions{},
                       &copy);

  // Release queue ownership and signal only after the final layout transition.
  auto state = skgpu::MutableTextureStates::MakeVulkan(
      VK_IMAGE_LAYOUT_GENERAL, VK_QUEUE_FAMILY_FOREIGN_EXT);
  const Image &image = target.image;
  auto semaphore = GrBackendSemaphores::MakeVk(image->signal);
  GrFlushInfo info{};
  info.fNumSemaphores = 1;
  info.fSignalSemaphores = &semaphore;
  info.fFinishedProc = releaseImage;
  info.fFinishedContext = new Image(image);
  auto flushed = target.context->flush(target.output.get(), info, &state);
  if (!flushed.fSuccess || flushed.fSubmitted != GrSemaphoresSubmitted::kYes ||
      !target.context->submit(GrSyncCpu::kNo))
    return false;
  // Bridge the explicit Vulkan signal to the DMA-BUF implicit synchronization
  // contract. Export transfers the binary payload, allowing later reuse.
  auto &vk = *image->owner;
  VkSemaphoreGetFdInfoKHR getFd{};
  getFd.sType = VK_STRUCTURE_TYPE_SEMAPHORE_GET_FD_INFO_KHR;
  getFd.semaphore = image->signal;
  getFd.handleType = kSyncFd;
  int fd = -1;
  if (vk.proc<PFN_vkGetSemaphoreFdKHR>("vkGetSemaphoreFdKHR")(
          vk.logical, &getFd, &fd) != VK_SUCCESS)
    return false;
  if (fd < 0)
    return true;
  dma_buf_import_sync_file sync{DMA_BUF_SYNC_WRITE, fd};
  int result = ioctl(image->fd, DMA_BUF_IOCTL_IMPORT_SYNC_FILE, &sync);
  close(fd);
  return result == 0;
}
} // namespace

bool sg_vk_probe_dmabuf(SGVkContext &ctx, void *display) {
  auto &device = *ctx.owner;
  auto *gdk = GDK_DISPLAY(display);
  auto *formats = gdk_display_get_dmabuf_formats(gdk);
  if (!formats || !gdk_dmabuf_formats_get_n_formats(formats))
    return false;
  VkPhysicalDeviceExternalSemaphoreInfo semaphore{};
  semaphore.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_EXTERNAL_SEMAPHORE_INFO;
  semaphore.handleType = kSyncFd;
  VkExternalSemaphoreProperties properties{};
  properties.sType = VK_STRUCTURE_TYPE_EXTERNAL_SEMAPHORE_PROPERTIES;
  device.instance->proc<PFN_vkGetPhysicalDeviceExternalSemaphoreProperties>(
      "vkGetPhysicalDeviceExternalSemaphoreProperties")(
      device.physical, &semaphore, &properties);
  if (!(properties.externalSemaphoreFeatures &
        VK_EXTERNAL_SEMAPHORE_FEATURE_EXPORTABLE_BIT))
    return false;

  VkDrmFormatModifierPropertiesListEXT list{};
  list.sType = VK_STRUCTURE_TYPE_DRM_FORMAT_MODIFIER_PROPERTIES_LIST_EXT;
  VkFormatProperties2 props{};
  props.sType = VK_STRUCTURE_TYPE_FORMAT_PROPERTIES_2;
  props.pNext = &list;
  auto query = device.instance->proc<PFN_vkGetPhysicalDeviceFormatProperties2>(
      "vkGetPhysicalDeviceFormatProperties2");
  query(device.physical, kFormat, &props);
  std::vector<VkDrmFormatModifierPropertiesEXT> modifiers(
      list.drmFormatModifierCount);
  list.pDrmFormatModifierProperties = modifiers.data();
  query(device.physical, kFormat, &props);
  for (const auto &candidate : modifiers) {
    if (!candidate.drmFormatModifierPlaneCount ||
        candidate.drmFormatModifierPlaneCount > 4 ||
        !gdk_dmabuf_formats_contains(formats, kARGB8888,
                                     candidate.drmFormatModifier) ||
        !exportable(device, candidate.drmFormatModifier))
      continue;
    ctx.planes = candidate.drmFormatModifierPlaneCount;
    ctx.modifier = candidate.drmFormatModifier;
    auto probe = allocateImage(ctx, 64, 64);
    if (!probe)
      continue;
    dma_buf_export_sync_file sync{DMA_BUF_SYNC_WRITE, -1};
    if (ioctl(probe->fd, DMA_BUF_IOCTL_EXPORT_SYNC_FILE, &sync) < 0)
      continue;
    close(sync.fd);
    // Exercise the same Ganesh wrap, queue transfer and fence export as a
    // window frame while the host can still choose a different backend.
    auto frame = wrap(ctx, probe, false);
    if (!frame)
      continue;
    if (!submit(*frame))
      continue;
    if (auto *texture = textureFor(gdk, probe)) {
      g_object_unref(texture);
      if (std::getenv("SCOOP_RENDERER_DEBUG"))
        g_printerr("Scoop: DMA-BUF AR24 modifier 0x%" G_GINT64_MODIFIER
                   "x, %u plane(s)\n",
                   ctx.modifier, ctx.planes);
      return true;
    }
  }
  return false;
}

extern "C" SGTarget *scoop_graphics_vk_target(SGVkContext *ctx, int32_t width,
                                              int32_t height) {
  try {
    if (!ctx->planes || ctx->context->abandoned())
      return nullptr;
    ctx->context->checkAsyncWorkCompletion();
    auto &pool = ctx->images;
    auto it = std::find_if(pool.begin(), pool.end(), [&](const Image &slot) {
      return slot.use_count() == 1 && slot->width == width &&
             slot->height == height && slot->idle();
    });
    bool reused = it != pool.end();
    Image image;
    if (reused) {
      image = std::move(*it);
      pool.erase(it);
    } else {
      image = allocateImage(*ctx, width, height);
    }
    return wrap(*ctx, std::move(image), reused).release();
  } catch (...) {
    return nullptr;
  }
}

extern "C" int32_t scoop_graphics_vk_present(SGVkContext *ctx, SGTarget *target,
                                             void *picture) {
  try {
    if (!target->external || target->context != ctx->context ||
        !GTK_IS_PICTURE(picture))
      return -1;
    auto &frame = *static_cast<WindowTarget *>(target);
    if (!frame.image || !submit(frame))
      return 0;
    auto *texture =
        textureFor(gtk_widget_get_display(GTK_WIDGET(picture)), frame.image);
    if (!texture)
      return 0;
    gtk_picture_set_paintable(GTK_PICTURE(picture), GDK_PAINTABLE(texture));
    g_object_unref(texture);
    // Cache recent images only. Busy evicted images are retained independently.
    auto &pool = ctx->images;
    if (pool.size() == 3)
      pool.erase(pool.begin());
    pool.push_back(std::move(frame.image));
    return 1;
  } catch (...) {
    return 0;
  }
}
