#include "overlay.h"
#include <arkui/native_interface.h>
#include <cerrno>

namespace swh {
Overlay::~Overlay() { destroyContent(); }
void Overlay::destroyContent() {
  if (root) {
    nodes->unregisterNodeEvent(root, NODE_EVENT_ON_AREA_CHANGE);
    nodes->unregisterNodeEvent(root, NODE_EVENT_ON_DISAPPEAR);
    nodes->removeNodeEventReceiver(root, event);
  }
  if (dialog) {
    api->nativeDialogAPI1.dispose(dialog);
    dialog = nullptr;
  }
  for (auto it = ownedNodes.rbegin(); it != ownedNodes.rend(); ++it)
    nodes->disposeNode(*it);
  ownedNodes.clear();
  root = nullptr;
}
ArkUI_NodeHandle Overlay::createNode(ArkUI_NodeType type) {
  auto node = nodes->createNode(type);
  if (node) {
    try {
      ownedNodes.push_back(node);
    } catch (...) {
      nodes->disposeNode(node);
      throw;
    }
  }
  return node;
}
int Overlay::initialize(ArkUI_NodeType type, bool interactive) {
  if (!window || !window->context || !window->foreground)
    return -2;
  nodes =
      static_cast<ArkUI_NativeNodeAPI_1 *>(OH_ArkUI_QueryModuleInterfaceByName(
          ARKUI_NATIVE_NODE, "ArkUI_NativeNodeAPI_1"));
  api = static_cast<ArkUI_NativeDialogAPI_3 *>(
      OH_ArkUI_QueryModuleInterfaceByName(ARKUI_NATIVE_DIALOG,
                                          "ArkUI_NativeDialogAPI_3"));
  if (!nodes || !api)
    return -1;
  ownedNodes.reserve(8);
  if (uv_async_init(window->app->loop, &cleanup, [](uv_async_t *handle) {
        static_cast<Overlay *>(handle->data)->collect();
      }))
    return EIO;
  hasCleanup = true;
  cleanup.data = this;
  int code = 0;
  int scope = inScope([&] {
    root = createNode(type);
    dialog = api->nativeDialogAPI1.create();
    if (!root || !dialog) {
      code = ENOMEM;
      return;
    }
    auto &base = api->nativeDialogAPI1;
    code = base.setContent(dialog, root);
    if (!code)
      code = base.enableCustomStyle(dialog, true);
    if (!code)
      code = base.setModalMode(dialog, interactive);
    if (!code)
      code = base.setAutoCancel(dialog, interactive);
    if (!code)
      code = base.setMask(dialog, 0, nullptr);
    if (!code)
      code = base.setBackgroundColor(dialog, 0);
    if (!code)
      code = api->setFocusable(dialog, false);
    if (!code)
      code = api->setKeyboardAvoidMode(dialog, ARKUI_KEYBOARD_AVOID_MODE_NONE);
    if (!code)
      code = base.setContentAlignment(dialog, ARKUI_ALIGNMENT_TOP_START, 0, 0);
    if (!code)
      code = scalar(root, NODE_OPACITY, 0);
    if (!code)
      code = nodes->registerNodeEvent(root, NODE_EVENT_ON_AREA_CHANGE, 1, this);
    if (!code)
      code = nodes->registerNodeEvent(root, NODE_EVENT_ON_DISAPPEAR, 2, this);
    if (!code)
      code = nodes->addNodeEventReceiver(root, event);
  });
  return scope ? scope : code;
}
int Overlay::integer(ArkUI_NodeHandle node, ArkUI_NodeAttributeType key,
                     int32_t value) {
  ArkUI_NumberValue number{};
  number.i32 = value;
  const ArkUI_AttributeItem item{&number, 1, nullptr, nullptr};
  return nodes->setAttribute(node, key, &item);
}
int Overlay::scalar(ArkUI_NodeHandle node, ArkUI_NodeAttributeType key,
                    float value) {
  ArkUI_NumberValue number{};
  number.f32 = value;
  const ArkUI_AttributeItem item{&number, 1, nullptr, nullptr};
  return nodes->setAttribute(node, key, &item);
}
int Overlay::string(ArkUI_NodeHandle node, ArkUI_NodeAttributeType key,
                    const char *value) {
  const ArkUI_AttributeItem item{nullptr, 0, value, nullptr};
  return nodes->setAttribute(node, key, &item);
}
int Overlay::place() {
  ArkUI_IntOffset offset{};
  int code = OH_ArkUI_NodeUtils_GetLayoutPositionInScreen(root, &offset);
  if (code)
    return code;
  ArkUI_NumberValue values[3]{};
  values[0].f32 = (window->screenX - offset.x) / window->scale + x;
  values[1].f32 = (window->screenY - offset.y) / window->scale + y;
  if (placed && placedX == values[0].f32 && placedY == values[1].f32)
    return 0;
  const ArkUI_AttributeItem item{values, 3, nullptr, nullptr};
  code = nodes->setAttribute(root, NODE_TRANSLATE, &item);
  if (!code)
    code = scalar(root, NODE_OPACITY, 1);
  if (!code) {
    placed = true;
    placedX = values[0].f32;
    placedY = values[1].f32;
  }
  return code;
}
void Overlay::event(ArkUI_NodeEvent *event) {
  auto *value = static_cast<Overlay *>(OH_ArkUI_NodeEvent_GetUserData(event));
  if (!value)
    swh_failure("overlay node callback lost its owner");
  if (OH_ArkUI_NodeEvent_GetTargetId(event) == 1) {
    value->appeared = true;
    if (value->window && !value->retired && value->place())
      swh_failure("overlay positioning failed");
  } else {
    value->shown = false;
    if (uv_async_send(&value->cleanup))
      swh_failure("overlay retirement wake failed");
  }
}
int Overlay::position(float newX, float newY) {
  if (!dialog || retired)
    return -4;
  x = newX;
  y = newY;
  if (!appeared)
    return 0;
  int code = 0;
  int scope = inScope([&] { code = place(); });
  return scope ? scope : code;
}
int Overlay::show(float x, float y) {
  int code = position(x, y);
  if (code || shown)
    return code;
  int scope = inScope([&] {
    shown = true;
    code = api->nativeDialogAPI1.show(dialog, false);
    if (code)
      shown = false;
  });
  return scope ? scope : code;
}
void Overlay::detach() {
  callback = nullptr;
  context = nullptr;
  if (shown && !closing) {
    closing = true;
    int code = 0;
    const int scope =
        inScope([&] { code = api->nativeDialogAPI1.close(dialog); });
    if (scope || code)
      swh_failure("native overlay close failed");
  }
  if (window) {
    if (window->editMenu == this)
      window->editMenu = nullptr;
    if (window->dragPreview == this)
      window->dragPreview = nullptr;
    window = nullptr;
  }
}
void Overlay::retire() {
  if (retired)
    return;
  retired = true;
  detach();
  if (hasCleanup) {
    if (uv_async_send(&cleanup))
      swh_failure("overlay close wake failed");
  } else {
    removeEvents();
    delete this;
  }
}
void Overlay::collect() {
  if (!retired || shown)
    return;
  removeEvents();
  uv_close(reinterpret_cast<uv_handle_t *>(&cleanup), [](uv_handle_t *handle) {
    delete static_cast<Overlay *>(handle->data);
  });
}
} // namespace swh

void swh_overlay_unbind(SWHWindow *window) {
  if (window->editMenu)
    window->editMenu->detach();
  if (window->dragPreview)
    window->dragPreview->retire();
}
