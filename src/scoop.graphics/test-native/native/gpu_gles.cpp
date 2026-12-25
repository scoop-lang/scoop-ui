#if !defined(__OHOS__) && !defined(__ANDROID__)
#include "gpu_vulkan.h"
#endif
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <atomic>
#include <cstdint>
#include <memory>

struct GpuFrame {
  std::atomic<int32_t> retains{0}, releases{0}, references{1};
  GLuint texture = 0;
  std::atomic<uint32_t> state{0};
#if !defined(__OHOS__) && !defined(__ANDROID__)
  std::unique_ptr<VulkanFrame> vk;
#endif
  ~GpuFrame() {
    if (texture)
      glDeleteTextures(1, &texture);
  }
};
static void drop(GpuFrame *frame) {
  if (--frame->references == 0)
    delete frame;
}
static void retain_frame(void *pointer) {
  auto *frame = static_cast<GpuFrame *>(pointer);
  ++frame->retains;
  ++frame->references;
}
static void release_frame(void *pointer, uint32_t state) {
  auto *frame = static_cast<GpuFrame *>(pointer);
  frame->state = state;
  ++frame->releases;
  drop(frame);
}
extern "C" {
GpuFrame *scoop_graphics_test_gpu_create(void *first, void *second, void *queue,
                                         int32_t width, int32_t height,
                                         uint64_t format, uint32_t family) {
  try {
    auto frame = std::make_unique<GpuFrame>();
#if !defined(__OHOS__) && !defined(__ANDROID__)
    if (queue) {
      frame->vk =
          std::make_unique<VulkanFrame>((VkDevice)second, (VkQueue)queue);
      if (!frame->vk->init((VkPhysicalDevice)first, family, width, height,
                           (VkFormat)format))
        return nullptr;
      frame->state = VK_IMAGE_LAYOUT_GENERAL;
      return frame.release();
    }
#endif
    glGenTextures(1, &frame->texture);
    glBindTexture(GL_TEXTURE_2D, frame->texture);
    glTexStorage2D(GL_TEXTURE_2D, 1, static_cast<GLenum>(format), width,
                   height);
    return glGetError() == GL_NO_ERROR ? frame.release() : nullptr;
  } catch (...) {
    return nullptr;
  }
}
void *scoop_graphics_test_gpu_texture(GpuFrame *frame) {
#if !defined(__OHOS__) && !defined(__ANDROID__)
  if (frame->vk)
    return frame->vk->image;
#endif
  return nullptr;
}
uint32_t scoop_graphics_test_gpu_name(GpuFrame *frame) {
  return frame->texture;
}
int32_t scoop_graphics_test_gpu_metric(GpuFrame *frame, int32_t kind) {
  switch (kind) {
  case 0:
    return frame->retains;
  case 1:
    return frame->releases;
  case 2:
    return frame->references;
  case 3:
    return frame->state;
  default:
    return 0;
  }
}
void (*scoop_graphics_test_gpu_retain())(void *) { return retain_frame; }
void (*scoop_graphics_test_gpu_release())(void *, uint32_t) {
  return release_frame;
}
bool scoop_graphics_test_gpu_fill(GpuFrame *frame, void *image,
                                  uint32_t texture, uint32_t state, double r,
                                  double g, double b, double a) {
#if !defined(__OHOS__) && !defined(__ANDROID__)
  if (frame->vk)
    return frame->vk->fill((VkImage)image, (VkImageLayout)state,
                           {{float(r), float(g), float(b), float(a)}});
#endif
  GLuint fbo = 0;
  glGenFramebuffers(1, &fbo);
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                         texture, 0);
  bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
  if (ok) {
    glDisable(GL_SCISSOR_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glClearColor(static_cast<float>(r), static_cast<float>(g),
                 static_cast<float>(b), static_cast<float>(a));
    glClear(GL_COLOR_BUFFER_BIT);
  }
  glDeleteFramebuffers(1, &fbo);
  return ok && glGetError() == GL_NO_ERROR;
}
bool scoop_graphics_test_gpu_close(GpuFrame *frame) {
  bool ok = true;
#if !defined(__OHOS__) && !defined(__ANDROID__)
  if (frame->vk)
    ok = frame->vk->drain();
  else
#endif
    glFinish();
  drop(frame);
  return ok;
}
}
