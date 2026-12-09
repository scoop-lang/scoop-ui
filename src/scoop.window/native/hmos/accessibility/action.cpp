#include "host.h"
#include <algorithm>
#include <charconv>

namespace swhax {
namespace {
std::optional<std::string>
argument(ArkUI_AccessibilityActionArguments *arguments, const char *key) {
  char *value = nullptr;
  if (!arguments ||
      OH_ArkUI_FindAccessibilityActionArgumentByKey(arguments, key, &value) ||
      !value)
    return {};
  return std::string(value);
}
std::optional<int64_t> offset(ArkUI_AccessibilityActionArguments *arguments,
                              const char *key) {
  auto text = argument(arguments, key);
  if (!text)
    return {};
  int64_t value = 0;
  auto result =
      std::from_chars(text->data(), text->data() + text->size(), value);
  if (result.ec != std::errc{} || result.ptr != text->data() + text->size() ||
      value < 0)
    return {};
  return value;
}
int result(int code) {
  return code == 1 ? Success : code == 2 ? Invalid : Failed;
}
int scroll(const std::shared_ptr<swax::Tree> &tree, int64_t number,
           bool forward) {
  const int action = forward ? 10 : 9;
  const int step = forward ? 13 : 14;
  auto snapshot = tree->snapshot();
  if (!snapshot)
    return 4;
  while (auto state = tree->state(number)) {
    if (state->data.actions & swax::actionCapability(action))
      return tree->perform(number, action);
    if (state->data.actions & swax::actionCapability(step))
      return tree->perform(number, step);
    auto children = snapshot->children.find(number);
    if (children != snapshot->children.end()) {
      for (int axis : {2, 1})
        for (auto child : children->second) {
          auto bar = tree->state(child);
          if (bar && bar->data.role == 6 &&
              bar->data.scroll_orientation == axis &&
              (bar->data.flags & SWAXHasScrollRange) &&
              !(bar->data.flags & (SWAXHidden | SWAXIgnored)) &&
              (bar->data.actions & swax::actionCapability(action)))
            return tree->perform(child, action);
        }
    }
    if (!number)
      break;
    number = state->data.parent;
  }
  return 3;
}
} // namespace
int perform(const char *instance, int64_t id, Action action,
            ArkUI_AccessibilityActionArguments *arguments) {
  auto host = lookup(instance);
  if (!host)
    return Failed;
  return result(host->dispatchFor(instance, [=] {
    auto projection = host->snapshot();
    auto tree = host->tree.lock();
    if (!projection || !tree)
      return 4;
    auto number = projection->number(id);
    if (!number || !projection->exposed(*number))
      return 2;
    auto state = tree->state(*number);
    if (!state)
      return 4;
    const auto &data = state->data;
    switch (action) {
    case ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_GAIN_ACCESSIBILITY_FOCUS:
      return navigable(*projection, *number) && host->focus(*number) ? 1 : 5;
    case ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_CLEAR_ACCESSIBILITY_FOCUS:
      return projection->accessibilityFocus == *number && host->focus(-1) ? 1
                                                                          : 5;
    case ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_CLICK: {
      const int invoke = activation(*state);
      if (invoke < 0)
        return 3;
      const int completed = tree->perform(*number, invoke);
      if (completed == 1)
        host->event(*number, ARKUI_ACCESSIBILITY_NATIVE_EVENT_TYPE_CLICKED);
      return completed;
    }
    case ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_LONG_CLICK:
      return tree->perform(*number, 7);
    case ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_SCROLL_FORWARD:
      return scroll(tree, *number, true);
    case ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_SCROLL_BACKWARD:
      return scroll(tree, *number, false);
    case ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_SET_TEXT: {
      auto text = argument(arguments, "setText");
      return text ? tree->perform(*number, 2, text) : 2;
    }
    case ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_SET_CURSOR_POSITION:
    case ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_SELECT_TEXT: {
      if (!swax::publicText(*state))
        return 3;
      const bool selection =
          action == ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_SELECT_TEXT;
      auto start = offset(arguments, selection ? "selectTextBegin" : "offset");
      auto end = selection ? offset(arguments, "selectTextEnd") : start;
      if (!start || !end)
        return 2;
      int64_t anchor = swax::utf8Offset(*state->text[3], *start, true);
      int64_t cursor = swax::utf8Offset(*state->text[3], *end, true);
      if (anchor < 0 || cursor < 0)
        return 2;
      if (selection && argument(arguments, "selectTextInForward") ==
                           std::optional<std::string>("false"))
        std::swap(anchor, cursor);
      return tree->perform(*number, 5, {}, anchor, cursor,
                           data.content_revision);
    }
    default:
      return 3;
    }
  }));
}
int clearFocus(const char *instance) {
  auto host = lookup(instance);
  if (!host)
    return Failed;
  return result(
      host->dispatchFor(instance, [=] { return host->focus(-1) ? 1 : 4; }));
}
} // namespace swhax
