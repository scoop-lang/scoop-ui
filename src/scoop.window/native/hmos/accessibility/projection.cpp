#include "host.h"
#include <algorithm>
#include <climits>
#include <cmath>

namespace swhax {
std::optional<int64_t> Projection::number(int64_t id) const {
  if (id == -1)
    return 0;
  if (id < 0 || id > INT32_MAX)
    return {};
  auto found = numbers.find(static_cast<int32_t>(id));
  return found == numbers.end() ? std::nullopt
                                : std::optional<int64_t>(found->second);
}
bool Projection::exposed(int64_t number) const {
  for (;;) {
    auto found = tree->nodes.find(number);
    if (found == tree->nodes.end() || (found->second->data.flags & SWAXHidden))
      return false;
    if (!number)
      return true;
    number = found->second->data.parent;
  }
}
bool Projection::contains(int64_t ancestor, int64_t number) const {
  for (;;) {
    if (number == ancestor)
      return true;
    auto found = tree->nodes.find(number);
    if (!number || found == tree->nodes.end())
      return false;
    number = found->second->data.parent;
  }
}
std::vector<int64_t> Projection::children(int64_t number) const {
  std::vector<int64_t> result;
  auto found = tree->children.find(number);
  if (found != tree->children.end())
    for (auto child : found->second)
      if (exposed(child))
        result.push_back(child);
  return result;
}
std::vector<int64_t> Projection::order(int64_t number) const {
  std::vector<int64_t> result, pending{number};
  while (!pending.empty()) {
    const auto current = pending.back();
    pending.pop_back();
    if (!exposed(current))
      continue;
    result.push_back(current);
    auto next = children(current);
    pending.insert(pending.end(), next.rbegin(), next.rend());
  }
  return result;
}
int32_t capabilities(const Projection &p, int64_t number) {
  const auto &data = p.tree->nodes.at(number)->data;
  int32_t result = data.actions;
  if (data.role == 4 || data.role == 5)
    for (auto child : p.children(number)) {
      const auto &bar = p.tree->nodes.at(child)->data;
      if (bar.role == 6 && (bar.flags & SWAXHasScrollRange) &&
          !(bar.flags & SWAXIgnored))
        result |= bar.actions & (256 | 512);
    }
  return result;
}
int activation(const swax::State &state) {
  const auto &data = state.data;
  return data.actions & 1                       ? 0
         : data.actions & 2                     ? 1
         : data.actions & 16384                 ? 15
         : data.actions & 32768                 ? (data.expanded == 1 ? 18 : 17)
         : data.role == 4 && (data.actions & 8) ? 3
                                                : -1;
}
bool navigable(const Projection &p, int64_t number) {
  const auto &state = *p.tree->nodes.at(number);
  const auto &data = state.data;
  if (!data.visible || (data.flags & (SWAXHidden | SWAXIgnored)))
    return false;
  if (data.role == 27)
    return false;
  if (data.role == 0 || data.role == 5 || data.role == 6)
    return capabilities(p, number) || state.text[0] || state.text[1] ||
           state.text[3];
  return true;
}
std::vector<ArkUI_AccessibleAction> actions(const Projection &p,
                                            int64_t number) {
  const auto &state = *p.tree->nodes.at(number);
  const auto available = capabilities(p, number);
  const auto &data = state.data;
  std::vector<ArkUI_AccessibleAction> result;
  if (navigable(p, number)) {
    result.push_back(
        {ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_GAIN_ACCESSIBILITY_FOCUS,
         "Focus"});
    result.push_back(
        {ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_CLEAR_ACCESSIBILITY_FOCUS,
         "Clear focus"});
  }
  if (activation(state) >= 0)
    result.push_back(
        {ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_CLICK, "Activate"});
  if (data.actions & 64)
    result.push_back(
        {ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_LONG_CLICK, "Context menu"});
  if (available & (512 | 4096))
    result.push_back(
        {ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_SCROLL_FORWARD, "Forward"});
  if (available & (256 | 8192))
    result.push_back(
        {ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_SCROLL_BACKWARD, "Backward"});
  if ((data.actions & 4) && !(data.flags & SWAXReadOnly))
    result.push_back(
        {ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_SET_TEXT, "Set text"});
  if (swax::publicText(state) && (data.actions & 16)) {
    result.push_back(
        {ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_SELECT_TEXT, "Select text"});
    result.push_back(
        {ARKUI_ACCESSIBILITY_NATIVE_ACTION_TYPE_SET_CURSOR_POSITION,
         "Set cursor"});
  }
  return result;
}

bool fill(const Projection &p, int64_t number, Info *info,
          bool screenCoordinates) {
  if (!info || !p.exposed(number))
    return false;
  const auto &state = *p.tree->nodes.at(number);
  const auto &data = state.data;
  for (const auto &text : state.text)
    if (text && text->find('\0') != std::string::npos)
      return false;
  static const char *roles[] = {
      "Column",     "Text",      "Button",  "Checkbox",  "TextInput",
      "Scroll",     "ScrollBar", "Toggle",  "Button",    "Radio",
      "Column",     "Image",     "List",    "Hyperlink", "Text",
      "Slider",     "Progress",  "Menu",    "MenuItem",  "Tabs",
      "TabContent", "Dialog",    "Grid",    "GridItem",  "Text",
      "Text",       "Button",    "Divider", "ListItem",  "List",
      "ListItem", "Row"};
  const char *role =
      data.role >= 0 && data.role < static_cast<int>(std::size(roles))
          ? roles[data.role]
          : "Column";
  if (data.role == 4 && (data.flags & SWAXMultiline))
    role = "TextArea";
  OH_ArkUI_AccessibilityElementInfoSetElementId(info, p.ids.at(number));
  // The native XComponent provider protocol uses this sentinel for its content
  // root's parent.
  OH_ArkUI_AccessibilityElementInfoSetParentId(
      info, number ? p.ids.at(data.parent) : -2100000);
  OH_ArkUI_AccessibilityElementInfoSetComponentType(info, role);
  const auto label = state.text[0].value_or("");
  const auto contents = (data.flags & SWAXProtected)
                            ? std::string{}
                            : state.text[3].value_or(label);
  OH_ArkUI_AccessibilityElementInfoSetContents(info, contents.c_str());
  OH_ArkUI_AccessibilityElementInfoSetAccessibilityText(info, label.c_str());
  OH_ArkUI_AccessibilityElementInfoSetAccessibilityDescription(
      info, state.text[1].value_or("").c_str());
  if (state.text[2])
    OH_ArkUI_AccessibilityElementInfoSetComponentIdentifier(
        info, state.text[2]->c_str());
  OH_ArkUI_AccessibilityElementInfoSetAccessibilityLevel(
      info, number && navigable(p, number) ? "yes" : "no");
  const bool available =
      number ? data.visible && p.view.visible : p.view.visible;
  OH_ArkUI_AccessibilityElementInfoSetVisible(info, available);
  OH_ArkUI_AccessibilityElementInfoSetAccessibilityOpacity(
      info, available ? 1.0f : 0.0f);
  OH_ArkUI_AccessibilityElementInfoSetEnabled(
      info, p.enabled && (data.flags & SWAXEnabled));
  OH_ArkUI_AccessibilityElementInfoSetCheckable(info, data.checked >= 0);
  OH_ArkUI_AccessibilityElementInfoSetChecked(info, data.checked > 0);
  OH_ArkUI_AccessibilityElementInfoSetSelected(info, data.selected == 1);
  OH_ArkUI_AccessibilityElementInfoSetFocusable(info, data.actions & 8);
  OH_ArkUI_AccessibilityElementInfoSetFocused(info, number && p.tree->focused ==
                                                                  number);
  OH_ArkUI_AccessibilityElementInfoSetAccessibilityFocused(
      info, p.accessibilityFocus == number);
  OH_ArkUI_AccessibilityElementInfoSetClickable(info, activation(state) >= 0);
  OH_ArkUI_AccessibilityElementInfoSetLongClickable(info, data.actions & 64);
  OH_ArkUI_AccessibilityElementInfoSetScrollable(info, capabilities(p, number) &
                                                           (256 | 512));
  OH_ArkUI_AccessibilityElementInfoSetEditable(
      info, data.role == 4 && !(data.flags & SWAXReadOnly));
  OH_ArkUI_AccessibilityElementInfoSetIsPassword(info,
                                                 data.flags & SWAXProtected);
  auto permitted = actions(p, number);
  if (!permitted.empty())
    OH_ArkUI_AccessibilityElementInfoSetOperationActions(
        info, static_cast<int32_t>(permitted.size()), permitted.data());
  std::vector<int64_t> children;
  for (auto child : p.children(number))
    children.push_back(p.ids.at(child));
  if (children.size() > INT32_MAX)
    return false;
  if (!children.empty())
    OH_ArkUI_AccessibilityElementInfoSetChildNodeIds(
        info, static_cast<int32_t>(children.size()), children.data());
  const double x = number ? data.visible_x : 0, y = number ? data.visible_y : 0;
  const double width = number ? data.visible_width : p.view.width;
  const double height = number ? data.visible_height : p.view.height;
  // ArkUI adds the XComponent's transformed screen origin to provider queries.
  // Its input-focus event is the one exception: it already expects screen
  // pixels.
  const double originX = screenCoordinates ? p.screenX : 0;
  const double originY = screenCoordinates ? p.screenY : 0;
  double rect[] = {std::floor(originX + x * p.view.scale),
                   std::floor(originY + y * p.view.scale),
                   std::ceil(originX + (x + width) * p.view.scale),
                   std::ceil(originY + (y + height) * p.view.scale)};
  for (double value : rect)
    if (!std::isfinite(value) || value < INT32_MIN || value > INT32_MAX)
      return false;
  ArkUI_AccessibleRect bounds{
      static_cast<int32_t>(rect[0]), static_cast<int32_t>(rect[1]),
      static_cast<int32_t>(rect[2]), static_cast<int32_t>(rect[3])};
  OH_ArkUI_AccessibilityElementInfoSetScreenRect(info, &bounds);
  if (data.has_range) {
    ArkUI_AccessibleRangeInfo range{data.minimum, data.maximum,
                                    data.number_value};
    OH_ArkUI_AccessibilityElementInfoSetRangeInfo(info, &range);
  }
  if (state.count >= 0 && state.count <= INT32_MAX)
    OH_ArkUI_AccessibilityElementInfoSetItemCount(
        info, static_cast<int32_t>(state.count));
  if (data.table_rows >= 0 && data.table_rows <= INT32_MAX &&
      data.table_columns >= 0 && data.table_columns <= INT32_MAX) {
    ArkUI_AccessibleGridInfo grid{
        static_cast<int32_t>(data.table_rows),
        static_cast<int32_t>(data.table_columns),
        state.selectionKind < 0 ? 0 : state.selectionKind + 1};
    OH_ArkUI_AccessibilityElementInfoSetGridInfo(info, &grid);
  }
  if (swax::publicText(state) && data.anchor >= 0 && data.cursor >= 0) {
    auto start = swax::textUnits(*state.text[3],
                                 std::min(data.anchor, data.cursor), true);
    auto end = swax::textUnits(*state.text[3],
                               std::max(data.anchor, data.cursor), true);
    if (start < 0 || end < 0 || start > INT32_MAX || end > INT32_MAX)
      return false;
    OH_ArkUI_AccessibilityElementInfoSetSelectedTextStart(
        info, static_cast<int32_t>(start));
    OH_ArkUI_AccessibilityElementInfoSetSelectedTextEnd(
        info, static_cast<int32_t>(end));
  }
  return true;
}
} // namespace swhax
