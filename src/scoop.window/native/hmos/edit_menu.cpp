#include "overlay.h"
#include <scoop_rt.h>
#include <algorithm>
#include <cerrno>

namespace {
class Menu final : public swh::Overlay {
public:
  explicit Menu(SWHWindow *window) : Overlay(window) { entries.reserve(7); }
  struct Entry {
    ArkUI_NodeHandle node;
    int32_t role;
  };
  std::vector<Entry> entries;
  ArkUI_NodeHandle column = nullptr;
  int flags = 0;
  float x = 0, y = 0;
  bool activated = false;
  static void clicked(ArkUI_NodeEvent *event) {
    auto *menu = static_cast<Menu *>(OH_ArkUI_NodeEvent_GetUserData(event));
    const auto role = OH_ArkUI_NodeEvent_GetTargetId(event);
    if (menu && menu->callback && menu->window && menu->shown &&
        !menu->activated && (menu->flags & (1 << (role - 4)))) {
      menu->activated = true;
      scoop_rt_attach_foreign_thread();
      menu->callback(menu->context, role);
    }
  }
  int update(int value) {
    flags = value;
    if (!window)
      return -3;
    int code = 0;
    const auto scope = inScope([&] {
      for (const auto &entry : entries) {
        code = integer(entry.node, NODE_ENABLED,
                       (flags & (1 << (entry.role - 4))) != 0);
        if (code)
          break;
      }
    });
    return scope ? scope : code;
  }
  void removeEvents() override {
    for (const auto &entry : entries) {
      nodes->unregisterNodeEvent(entry.node, NODE_ON_CLICK);
      nodes->removeNodeEventReceiver(entry.node, clicked);
    }
  }
};
} // namespace

extern "C" {
swh::Created scoop_window_mobile_edit_menu_create(void *pointer,
                                                SWHCallback callback,
                                                void *context, double x,
                                                double y, double, double height,
                                                int32_t flags, int32_t) {
  auto *window = static_cast<SWHWindow *>(pointer);
  Menu *menu = nullptr;
  try {
    menu = new Menu(window);
    int code = menu->initialize(ARKUI_NODE_SCROLL, true);
    if (!code) {
      const auto scope = menu->inScope([&] {
        menu->column = menu->createNode(ARKUI_NODE_COLUMN);
        if (!menu->column) {
          code = ENOMEM;
          return;
        }
        code = menu->scalar(menu->root, NODE_WIDTH, 168);
        if (!code)
          code = menu->nodes->addChild(menu->root, menu->column);
      });
      if (scope)
        code = scope;
    }
    if (code) {
      menu->retire();
      return {nullptr, code};
    }
    menu->x = static_cast<float>(x);
    menu->y = static_cast<float>(y + height);
    menu->flags = flags;
    menu->callback = callback;
    menu->context = context;
    window->editMenu = menu;
    return {menu, 0};
  } catch (const std::bad_alloc &) {
    if (menu)
      menu->retire();
    return {nullptr, ENOMEM};
  }
}
int64_t scoop_window_mobile_edit_menu_add(void *pointer, int32_t role,
                                        const uint8_t *label, int64_t length) {
  auto *menu = static_cast<Menu *>(pointer);
  if (role < 4 || role > 10 || length < 0 || !label)
    return EINVAL;
  try {
    std::string title(reinterpret_cast<const char *>(label), length);
    if (title.find('\0') != std::string::npos)
      return EINVAL;
    int code = 0;
    const auto scope = menu->inScope([&] {
      auto button = menu->createNode(ARKUI_NODE_BUTTON);
      if (!button) {
        code = ENOMEM;
        return;
      }
      menu->entries.push_back({button, role});
      code = menu->string(button, NODE_BUTTON_LABEL, title.c_str());
      if (!code)
        code = menu->scalar(button, NODE_WIDTH, 168);
      if (!code)
        code = menu->scalar(button, NODE_HEIGHT, 44);
      if (!code)
        code =
            menu->nodes->registerNodeEvent(button, NODE_ON_CLICK, role, menu);
      if (!code)
        code = menu->nodes->addNodeEventReceiver(button, Menu::clicked);
      if (!code)
        code = menu->nodes->addChild(menu->column, button);
    });
    return scope ? scope : code;
  } catch (const std::bad_alloc &) {
    return ENOMEM;
  }
}
int64_t scoop_window_mobile_edit_menu_present(void *pointer) {
  auto *menu = static_cast<Menu *>(pointer);
  int code = menu->update(menu->flags);
  if (code)
    return code;
  const auto view = swh_snapshot(menu->window);
  const float width = static_cast<float>(view.width);
  const float height = static_cast<float>(view.height);
  const float x = std::clamp(menu->x, 0.f, std::max(0.f, width - 168));
  float top = 0, bottom = height;
  const auto &keyboard = menu->window->keyboard;
  if (keyboard.state == 3 && keyboard.x < x + 168 &&
      keyboard.x + keyboard.width > x) {
    const float above = std::clamp(static_cast<float>(keyboard.y), 0.f, height);
    const float below = std::clamp(
        static_cast<float>(keyboard.y + keyboard.height), 0.f, height);
    if (above >= height - below)
      bottom = above;
    else
      top = below;
  }
  const float viewport =
      std::min(bottom - top, 44.f * static_cast<float>(menu->entries.size()));
  if (viewport <= 0)
    return -2;
  const auto scope = menu->inScope(
      [&] { code = menu->scalar(menu->root, NODE_HEIGHT, viewport); });
  if (scope || code)
    return scope ? scope : code;
  return menu->show(x, std::clamp(menu->y, top, bottom - viewport));
}
int32_t scoop_window_mobile_edit_menu_pending(void *pointer) {
  const auto *menu = static_cast<Menu *>(pointer);
  return menu->window && menu->shown && !menu->retired;
}
int64_t scoop_window_mobile_edit_menu_update(void *pointer, int32_t flags) {
  return static_cast<Menu *>(pointer)->update(flags);
}
void scoop_window_mobile_edit_menu_close(void *pointer) {
  static_cast<Menu *>(pointer)->retire();
}
}
