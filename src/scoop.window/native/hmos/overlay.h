#ifndef SCOOP_WINDOW_HMOS_OVERLAY_H
#define SCOOP_WINDOW_HMOS_OVERLAY_H
#include "window.h"
#include <arkui/native_dialog.h>
#include <arkui/native_node.h>
#include <exception>
#include <type_traits>

namespace swh {
// The native menu and contact preview share the same ArkUI dialog lifetime.
class Overlay {
public:
  explicit Overlay(SWHWindow *owner) : window(owner) {}
  virtual ~Overlay();
  SWHWindow *window;
  ArkUI_NativeNodeAPI_1 *nodes = nullptr;
  ArkUI_NodeHandle root = nullptr;
  SWHCallback callback = nullptr;
  void *context = nullptr;
  bool shown = false, retired = false;
  int initialize(ArkUI_NodeType type, bool interactive);
  ArkUI_NodeHandle createNode(ArkUI_NodeType type);
  int show(float x, float y);
  int position(float x, float y);
  void detach();
  void retire();
  int integer(ArkUI_NodeHandle node, ArkUI_NodeAttributeType key,
              int32_t value);
  int scalar(ArkUI_NodeHandle node, ArkUI_NodeAttributeType key, float value);
  int string(ArkUI_NodeHandle node, ArkUI_NodeAttributeType key,
             const char *value);
  template <typename F> int inScope(F &&body) {
    if (!window || !window->context)
      return -3;
    struct Invocation {
      typename std::remove_reference<F>::type *body;
      std::exception_ptr failure;
    } invocation{&body, {}};
    const int code = OH_ArkUI_RunTaskInScope(
        window->context, &invocation, [](void *pointer) {
          auto &call = *static_cast<Invocation *>(pointer);
          try {
            (*call.body)();
          } catch (...) {
            call.failure = std::current_exception();
          }
        });
    if (invocation.failure)
      std::rethrow_exception(invocation.failure);
    return code;
  }

protected:
  virtual void removeEvents() {}
  void destroyContent();

private:
  ArkUI_NativeDialogAPI_3 *api = nullptr;
  ArkUI_NativeDialogHandle dialog = nullptr;
  std::vector<ArkUI_NodeHandle> ownedNodes;
  uv_async_t cleanup{};
  bool hasCleanup = false;
  bool closing = false;
  bool appeared = false;
  float x = 0, y = 0;
  float placedX = 0, placedY = 0;
  bool placed = false;
  static void event(ArkUI_NodeEvent *event);
  int place();
  void collect();
};
struct Created {
  void *pointer;
  int64_t error;
};
} // namespace swh
#endif
