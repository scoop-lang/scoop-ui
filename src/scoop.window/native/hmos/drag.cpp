#include "overlay.h"
#include <arkui/drawable_descriptor.h>
#include <cerrno>
#include <multimedia/image_framework/image/pixelmap_native.h>

namespace {
class Preview final : public swh::Overlay {
public:
  explicit Preview(SWHWindow *window) : Overlay(window) {}
  OH_PixelmapNative *pixels = nullptr;
  ArkUI_DrawableDescriptor *image = nullptr;
  float hotX = 0, hotY = 0;
  ~Preview() override {
    destroyContent();
    if (image)
      OH_ArkUI_DrawableDescriptor_Dispose(image);
    if (pixels)
      OH_PixelmapNative_Release(pixels);
  }
};
} // namespace

extern "C" {
int64_t scoop_window_drag_preview(void *pointer, int32_t width, int32_t height,
                                  const uint8_t *rgba, double logicalWidth,
                                  double logicalHeight, double hotX,
                                  double hotY) {
  auto *window = static_cast<SWHWindow *>(pointer);
  if (window->dragPreview)
    window->dragPreview->retire();
  Preview *preview = nullptr;
  try {
    preview = new Preview(window);
    int code = preview->initialize(ARKUI_NODE_IMAGE, false);
    OH_Pixelmap_InitializationOptions *options = nullptr;
    if (!code)
      code = OH_PixelmapInitializationOptions_Create(&options);
    if (!code)
      code = OH_PixelmapInitializationOptions_SetWidth(options, width);
    if (!code)
      code = OH_PixelmapInitializationOptions_SetHeight(options, height);
    if (!code)
      code = OH_PixelmapInitializationOptions_SetPixelFormat(
          options, PIXEL_FORMAT_RGBA_8888);
    if (!code)
      code = OH_PixelmapInitializationOptions_SetSrcPixelFormat(
          options, PIXEL_FORMAT_RGBA_8888);
    if (!code)
      code = OH_PixelmapInitializationOptions_SetAlphaType(
          options, PIXELMAP_ALPHA_TYPE_UNPREMULTIPLIED);
    if (!code)
      code = OH_PixelmapNative_CreatePixelmap(
          const_cast<uint8_t *>(rgba), static_cast<size_t>(width) * height * 4,
          options, &preview->pixels);
    if (options)
      OH_PixelmapInitializationOptions_Release(options);
    if (!code) {
      preview->image =
          OH_ArkUI_DrawableDescriptor_CreateFromPixelMap(preview->pixels);
      if (!preview->image)
        code = ENOMEM;
    }
    if (!code) {
      int scope = preview->inScope([&] {
        const ArkUI_AttributeItem item{nullptr, 0, nullptr, preview->image};
        code =
            preview->nodes->setAttribute(preview->root, NODE_IMAGE_SRC, &item);
        if (!code)
          code = preview->scalar(preview->root, NODE_WIDTH, logicalWidth);
        if (!code)
          code = preview->scalar(preview->root, NODE_HEIGHT, logicalHeight);
        if (!code)
          code = preview->integer(preview->root, NODE_HIT_TEST_BEHAVIOR,
                                  ARKUI_HIT_TEST_MODE_NONE);
        if (!code)
          code = preview->integer(
              preview->root, NODE_ACCESSIBILITY_MODE,
              ARKUI_ACCESSIBILITY_MODE_DISABLED_FOR_DESCENDANTS);
      });
      if (scope)
        code = scope;
    }
    if (code) {
      preview->retire();
      return code;
    }
    preview->hotX = hotX;
    preview->hotY = hotY;
    window->dragPreview = preview;
    return 0;
  } catch (const std::bad_alloc &) {
    if (preview)
      preview->retire();
    return ENOMEM;
  }
}
void scoop_window_mobile_drag_position(void *pointer, double x, double y) {
  auto *window = static_cast<SWHWindow *>(pointer);
  if (auto *preview = static_cast<Preview *>(window->dragPreview)) {
    int code = preview->shown
                   ? preview->position(x - preview->hotX, y - preview->hotY)
                   : preview->show(x - preview->hotX, y - preview->hotY);
    if (code)
      swh_failure("native drag preview positioning failed");
  }
}
void scoop_window_mobile_drag_end(void *pointer) {
  auto *window = static_cast<SWHWindow *>(pointer);
  if (window->dragPreview)
    window->dragPreview->retire();
}
}
