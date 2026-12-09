#include "host.h"
#include <algorithm>
#include <climits>
#include <cmath>
#include <limits>

namespace swhax {
namespace {
template <class Body> int guarded(const char *instance, const Body &body) {
  try {
    auto host = lookup(instance);
    auto projection = host ? host->snapshot() : nullptr;
    return projection ? body(*host, *projection) : Failed;
  } catch (const std::bad_alloc &) {
    return ARKUI_ACCESSIBILITY_NATIVE_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return Failed;
  }
}
int findById(const char *instance, int64_t id,
             ArkUI_AccessibilitySearchMode mode, int32_t, List *list) {
  if (!list)
    return Invalid;
  return guarded(instance, [&](Host &, const Projection &p) {
    auto number = p.number(id);
    if (!number || !p.exposed(*number))
      return Invalid;
    std::vector<int64_t> values{*number};
    if (mode & ARKUI_ACCESSIBILITY_NATIVE_SEARCH_MODE_PREFETCH_PREDECESSORS) {
      auto current = *number;
      while (current) {
        current = p.tree->nodes.at(current)->data.parent;
        values.push_back(current);
      }
    }
    if ((mode & ARKUI_ACCESSIBILITY_NATIVE_SEARCH_MODE_PREFETCH_SIBLINGS) &&
        *number) {
      auto children = p.children(p.tree->nodes.at(*number)->data.parent);
      values.insert(values.end(), children.begin(), children.end());
    }
    if (mode &
        ARKUI_ACCESSIBILITY_NATIVE_SEARCH_MODE_PREFETCH_RECURSIVE_CHILDREN) {
      // ArkUI batch consumers expect siblings to be adjacent in the result.
      // Keep the depth-first semantic order for focus navigation separately.
      std::vector<int64_t> descendants{*number};
      for (size_t index = 0; index < descendants.size(); ++index) {
        auto children = p.children(descendants[index]);
        descendants.insert(descendants.end(), children.begin(), children.end());
      }
      values.insert(values.end(), descendants.begin(), descendants.end());
    } else if (mode &
               ARKUI_ACCESSIBILITY_NATIVE_SEARCH_MODE_PREFETCH_CHILDREN) {
      auto children = p.children(*number);
      values.insert(values.end(), children.begin(), children.end());
    }
    std::set<int64_t> seen;
    for (auto value : values)
      if (seen.insert(value).second &&
          !fill(p, value, OH_ArkUI_AddAndGetAccessibilityElementInfo(list)))
        return Failed;
    return Success;
  });
}
int findByText(const char *instance, int64_t id, const char *text, int32_t,
               List *list) {
  if (!text || !list)
    return Invalid;
  return guarded(instance, [&](Host &, const Projection &p) {
    auto number = p.number(id);
    if (!number || !p.exposed(*number))
      return Invalid;
    for (auto value : p.order(*number)) {
      const auto &state = *p.tree->nodes.at(value);
      bool found = false;
      for (auto field : {0, 1, 3})
        if (!(field == 3 && (state.data.flags & SWAXProtected)) &&
            state.text[field] &&
            state.text[field]->find(text) != std::string::npos)
          found = true;
      if (found &&
          !fill(p, value, OH_ArkUI_AddAndGetAccessibilityElementInfo(list)))
        return Failed;
    }
    return Success;
  });
}
int findFocused(const char *instance, int64_t id,
                ArkUI_AccessibilityFocusType type, int32_t, Info *info) {
  if (!info)
    return Invalid;
  return guarded(instance, [&](Host &, const Projection &p) {
    auto number = p.number(id);
    auto focused = type == ARKUI_ACCESSIBILITY_NATIVE_FOCUS_TYPE_INPUT
                       ? p.tree->focused
                   : type == ARKUI_ACCESSIBILITY_NATIVE_FOCUS_TYPE_ACCESSIBILITY
                       ? p.accessibilityFocus
                       : -1;
    if (!number || focused <= 0 || !p.contains(*number, focused))
      return Invalid;
    return fill(p, focused, info) ? Success : Failed;
  });
}
int nextFocus(const char *instance, int64_t id,
              ArkUI_AccessibilityFocusMoveDirection direction, int32_t,
              Info *info) {
  if (!info)
    return Invalid;
  return guarded(instance, [&](Host &, const Projection &p) {
    auto number = p.number(id);
    if (!number || !p.exposed(*number))
      return Invalid;
    auto ordered = p.order(0);
    int64_t candidate = -1;
    if (direction == ARKUI_ACCESSIBILITY_NATIVE_DIRECTION_FORWARD ||
        direction == ARKUI_ACCESSIBILITY_NATIVE_DIRECTION_BACKWARD) {
      if (direction == ARKUI_ACCESSIBILITY_NATIVE_DIRECTION_BACKWARD)
        std::reverse(ordered.begin(), ordered.end());
      bool passed = *number == 0;
      for (auto next : ordered) {
        if (next == *number) {
          passed = true;
          continue;
        }
        if (passed && next && navigable(p, next)) {
          candidate = next;
          break;
        }
      }
    } else {
      const auto &origin = p.tree->nodes.at(*number)->data;
      const auto x = origin.visible_x + origin.visible_width / 2;
      const auto y = origin.visible_y + origin.visible_height / 2;
      double distance = std::numeric_limits<double>::infinity();
      for (auto next : ordered) {
        const auto &state = *p.tree->nodes.at(next);
        if (!next || next == *number || !navigable(p, next))
          continue;
        const auto dx = state.data.visible_x + state.data.visible_width / 2 - x;
        const auto dy =
            state.data.visible_y + state.data.visible_height / 2 - y;
        const bool eligible =
            (direction == ARKUI_ACCESSIBILITY_NATIVE_DIRECTION_UP && dy < 0) ||
            (direction == ARKUI_ACCESSIBILITY_NATIVE_DIRECTION_DOWN &&
             dy > 0) ||
            (direction == ARKUI_ACCESSIBILITY_NATIVE_DIRECTION_LEFT &&
             dx < 0) ||
            (direction == ARKUI_ACCESSIBILITY_NATIVE_DIRECTION_RIGHT && dx > 0);
        if (eligible && dx * dx + dy * dy < distance) {
          distance = dx * dx + dy * dy;
          candidate = next;
        }
      }
    }
    return candidate >= 0 && fill(p, candidate, info) ? Success : Failed;
  });
}
int cursor(const char *instance, int64_t id, int32_t, int32_t *index) {
  if (!index)
    return Invalid;
  return guarded(instance, [&](Host &, const Projection &p) {
    auto number = p.number(id);
    if (!number || !p.exposed(*number))
      return Invalid;
    auto state = p.tree->nodes.at(*number);
    if (!swax::publicText(*state) || state->data.cursor < 0)
      return Failed;
    const auto value =
        swax::textUnits(*state->text[3], state->data.cursor, true);
    if (value < 0 || value > INT32_MAX)
      return Failed;
    *index = static_cast<int32_t>(value);
    return Success;
  });
}
int execute(const char *instance, int64_t id, Action action,
            ArkUI_AccessibilityActionArguments *arguments, int32_t) {
  try {
    return perform(instance, id, action, arguments);
  } catch (const std::bad_alloc &) {
    return ARKUI_ACCESSIBILITY_NATIVE_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return Failed;
  }
}
int clear(const char *instance) {
  try {
    return clearFocus(instance);
  } catch (...) {
    return Failed;
  }
}
} // namespace
ArkUI_AccessibilityProviderCallbacksWithInstance &callbacks() {
  static ArkUI_AccessibilityProviderCallbacksWithInstance value{
      findById, findByText, findFocused, nextFocus, execute, clear, cursor};
  return value;
}
} // namespace swhax
