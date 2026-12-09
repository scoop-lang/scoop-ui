#ifndef SCOOP_WINDOW_HMOS_ACCESSIBILITY_H
#define SCOOP_WINDOW_HMOS_ACCESSIBILITY_H

#include "../../accessibility/core.h"
#include "../window.h"
#include <arkui/native_interface_accessibility.h>
#include <condition_variable>
#include <deque>

namespace swhax {
using Info = ArkUI_AccessibilityElementInfo;
using List = ArkUI_AccessibilityElementInfoList;
using Action = ArkUI_Accessibility_ActionType;
using Event = ArkUI_AccessibilityEventType;
constexpr int Success = ARKUI_ACCESSIBILITY_NATIVE_RESULT_SUCCESSFUL;
constexpr int Failed = ARKUI_ACCESSIBILITY_NATIVE_RESULT_FAILED;
constexpr int Invalid = ARKUI_ACCESSIBILITY_NATIVE_RESULT_BAD_PARAMETER;

struct Projection {
  std::shared_ptr<const swax::Snapshot> tree;
  std::map<int64_t, int32_t> ids;
  std::map<int32_t, int64_t> numbers;
  SWHSnapshot view{};
  double screenX = 0, screenY = 0;
  int64_t accessibilityFocus = -1;
  bool enabled = false;
  std::optional<int64_t> number(int64_t id) const;
  bool exposed(int64_t number) const;
  std::vector<int64_t> children(int64_t number) const;
  std::vector<int64_t> order(int64_t number) const;
  bool contains(int64_t ancestor, int64_t number) const;
};

class Host final : public swax::Host,
                   public std::enable_shared_from_this<Host> {
public:
  explicit Host(SWHWindow *window) : window(window) {}
  ~Host() override;
  std::weak_ptr<swax::Tree> tree;
  bool initialize();
  int bind();
  void unbind();
  void refresh();
  std::shared_ptr<const Projection> snapshot() const;
  bool onOwner() const override;
  int32_t dispatch(const std::function<int32_t()> &body) override;
  int32_t dispatchFor(const std::string &instance,
                      const std::function<int32_t()> &body);
  bool visible() const override;
  bool enabled() const override;
  bool focused() const override;
  swax::Rect bounds() const override;
  std::optional<swax::Rect> toScreen(swax::Rect value) const override;
  std::optional<swax::Point> fromScreen(swax::Point value) const override;
  void changed(const swax::Change &change) override;
  void announce(int64_t node, const std::string &text,
                int32_t priority) override;
  void close() override;
  bool focus(int64_t number);
  void event(int64_t number, Event type, const std::string &text = {});

private:
  struct Request {
    std::string instance;
    std::function<int32_t()> body;
    std::mutex mutex;
    std::condition_variable condition;
    bool done = false;
    int32_t result = 4;
    void finish(int32_t value);
  };
  struct Queue {
    uv_async_t async{};
    std::shared_ptr<Host> host;
  };
  SWHWindow *window;
  ArkUI_AccessibilityProvider *provider = nullptr;
  Queue *queue = nullptr;
  mutable std::mutex mutex;
  std::shared_ptr<const Projection> published;
  std::deque<std::shared_ptr<Request>> requests;
  std::string instance;
  bool closed = false;
  void publish(std::shared_ptr<const swax::Snapshot> state);
  void drain();
};

std::shared_ptr<Host> lookup(const char *instance);
ArkUI_AccessibilityProviderCallbacksWithInstance &callbacks();
bool fill(const Projection &projection, int64_t number, Info *info,
          bool screenCoordinates = false);
int activation(const swax::State &state);
bool navigable(const Projection &projection, int64_t number);
int perform(const char *instance, int64_t id, Action action,
            ArkUI_AccessibilityActionArguments *arguments);
int clearFocus(const char *instance);
} // namespace swhax
#endif
