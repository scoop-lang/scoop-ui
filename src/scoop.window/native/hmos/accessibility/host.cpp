#include "host.h"
#include <scoop_rt.h>
#include <atomic>
#include <cerrno>
#include <climits>
#include <stdexcept>
#include <sys/syscall.h>
#include <unistd.h>

namespace swhax {
namespace {
std::mutex registryMutex;
std::map<std::string, std::weak_ptr<Host>> registry;
std::atomic<uint64_t> nextInstance{0};
std::atomic<int64_t> nextElement{0};
} // namespace
std::shared_ptr<Host> lookup(const char *instance) {
  if (!instance)
    return {};
  std::lock_guard lock(registryMutex);
  auto found = registry.find(instance);
  return found == registry.end() ? nullptr : found->second.lock();
}
Host::~Host() { close(); }
bool Host::onOwner() const { return syscall(SYS_gettid) == getpid(); }
bool Host::initialize() {
  auto value = std::make_unique<Queue>();
  if (uv_async_init(window->app->loop, &value->async, [](uv_async_t *async) {
        static_cast<Queue *>(async->data)->host->drain();
      }))
    return false;
  value->host = shared_from_this();
  value->async.data = value.get();
  queue = value.release();
  return true;
}
int Host::bind() {
  unbind();
  if (!window || !window->component)
    return 0;
  int result = OH_NativeXComponent_GetNativeAccessibilityProvider(
      window->component, &provider);
  if (result || !provider) {
    provider = nullptr;
    return 1;
  }
  auto name = "scoop-window-" + std::to_string(++nextInstance);
  {
    std::lock_guard lock(mutex);
    instance = name;
  }
  {
    std::lock_guard lock(registryMutex);
    registry[name] = shared_from_this();
  }
  refresh();
  result = OH_ArkUI_AccessibilityProviderRegisterCallbackWithInstance(
      name.c_str(), provider, &callbacks());
  if (result) {
    unbind();
    return result < 0 ? 1 : result;
  }
  event(0, ARKUI_ACCESSIBILITY_NATIVE_EVENT_TYPE_PAGE_OPEN);
  return 0;
}
void Host::Request::finish(int32_t value) {
  {
    std::lock_guard lock(mutex);
    result = value;
    done = true;
  }
  condition.notify_one();
}
void Host::unbind() {
  std::deque<std::shared_ptr<Request>> pending;
  std::string old;
  {
    std::lock_guard lock(mutex);
    old.swap(instance);
    pending.swap(requests);
  }
  if (!old.empty()) {
    std::lock_guard lock(registryMutex);
    registry.erase(old);
  }
  provider = nullptr;
  for (auto &request : pending)
    request->finish(4);
  refresh();
}
std::shared_ptr<const Projection> Host::snapshot() const {
  std::lock_guard lock(mutex);
  return published;
}
void Host::publish(std::shared_ptr<const swax::Snapshot> state) {
  if (!state || !window)
    return;
  auto previous = snapshot();
  auto value = std::make_shared<Projection>();
  value->tree = std::move(state);
  value->view = swh_snapshot(window);
  value->screenX = window->screenX;
  value->screenY = window->screenY;
  value->enabled = provider && window->foreground;
  value->accessibilityFocus = previous ? previous->accessibilityFocus : -1;
  for (const auto &[number, node] : value->tree->nodes) {
    int32_t id = 0;
    if (number) {
      auto found = previous ? previous->ids.find(number) : value->ids.end();
      if (previous && found != previous->ids.end())
        id = found->second;
      else {
        const int64_t next = ++nextElement;
        if (next > INT32_MAX)
          throw std::overflow_error("Harmony accessibility ids exhausted");
        id = static_cast<int32_t>(next);
      }
    }
    value->ids[number] = id;
    value->numbers[id] = number;
  }
  if (value->tree->nodes.find(value->accessibilityFocus) ==
      value->tree->nodes.end())
    value->accessibilityFocus = -1;
  std::lock_guard lock(mutex);
  if (!closed)
    published = std::move(value);
}
void Host::refresh() {
  if (auto value = tree.lock())
    publish(value->snapshot());
}
int32_t Host::dispatchFor(const std::string &name,
                          const std::function<int32_t()> &body) {
  if (onOwner()) {
    {
      std::lock_guard lock(mutex);
      if (closed || name.empty() || instance != name)
        return 4;
    }
    scoop_rt_attach_foreign_thread();
    return body();
  }
  auto request = std::make_shared<Request>();
  request->instance = name;
  request->body = body;
  {
    std::lock_guard lock(mutex);
    if (closed || name.empty() || instance != name)
      return 4;
    requests.push_back(request);
    if (uv_async_send(&queue->async))
      swh_failure("accessibility owner wake failed");
  }
  std::unique_lock lock(request->mutex);
  request->condition.wait(lock, [&] { return request->done; });
  return request->result;
}
int32_t Host::dispatch(const std::function<int32_t()> &body) {
  std::string name;
  {
    std::lock_guard lock(mutex);
    name = instance;
  }
  return dispatchFor(name, body);
}
void Host::drain() {
  std::deque<std::shared_ptr<Request>> pending;
  {
    std::lock_guard lock(mutex);
    pending.swap(requests);
  }
  for (auto &request : pending) {
    int32_t result = 4;
    try {
      result = dispatchFor(request->instance, request->body);
    } catch (...) {
      result = 4;
    }
    request->finish(result);
  }
}
bool Host::visible() const {
  auto p = snapshot();
  return p && p->view.visible;
}
bool Host::enabled() const {
  auto p = snapshot();
  return p && p->enabled;
}
bool Host::focused() const {
  auto p = snapshot();
  return p && p->view.focused;
}
swax::Rect Host::bounds() const {
  auto p = snapshot();
  return p ? swax::Rect{0, 0, p->view.width, p->view.height} : swax::Rect{};
}
std::optional<swax::Rect> Host::toScreen(swax::Rect value) const {
  auto p = snapshot();
  if (!p)
    return {};
  return swax::Rect{p->screenX + value.x * p->view.scale,
                    p->screenY + value.y * p->view.scale,
                    value.width * p->view.scale, value.height * p->view.scale};
}
std::optional<swax::Point> Host::fromScreen(swax::Point value) const {
  auto p = snapshot();
  if (!p)
    return {};
  return swax::Point{(value.x - p->screenX) / p->view.scale,
                     (value.y - p->screenY) / p->view.scale};
}
void Host::changed(const swax::Change &change) {
  publish(change.after);
  event(0, ARKUI_ACCESSIBILITY_NATIVE_EVENT_TYPE_PAGE_CONTENT_UPDATE);
  if (change.before->focused != change.after->focused && change.after->focused)
    event(change.after->focused,
          ARKUI_ACCESSIBILITY_NATIVE_EVENT_TYPE_FOCUS_NODE_UPDATE);
}
void Host::announce(int64_t node, const std::string &text, int32_t) {
  if (text.find('\0') == std::string::npos)
    event(node,
          ARKUI_ACCESSIBILITY_NATIVE_EVENT_TYPE_ANNOUNCE_FOR_ACCESSIBILITY,
          text);
}
bool Host::focus(int64_t number) {
  auto p = snapshot();
  if (!p || (number >= 0 && !p->exposed(number)))
    return false;
  if (p->accessibilityFocus == number)
    return true;
  const auto previous = p->accessibilityFocus;
  auto next = std::make_shared<Projection>(*p);
  next->accessibilityFocus = number;
  {
    std::lock_guard lock(mutex);
    if (closed)
      return false;
    published = next;
  }
  if (previous >= 0)
    event(previous,
          ARKUI_ACCESSIBILITY_NATIVE_EVENT_TYPE_ACCESSIBILITY_FOCUS_CLEARED);
  if (number >= 0)
    event(number, ARKUI_ACCESSIBILITY_NATIVE_EVENT_TYPE_ACCESSIBILITY_FOCUSED);
  return true;
}
void Host::event(int64_t number, Event type, const std::string &text) {
  if (!provider)
    return;
  auto p = snapshot();
  if (!p)
    return;
  auto info =
      std::unique_ptr<Info,
                      decltype(&OH_ArkUI_DestoryAccessibilityElementInfo)>(
          OH_ArkUI_CreateAccessibilityElementInfo(),
          OH_ArkUI_DestoryAccessibilityElementInfo);
  auto event =
      std::unique_ptr<ArkUI_AccessibilityEventInfo,
                      decltype(&OH_ArkUI_DestoryAccessibilityEventInfo)>(
          OH_ArkUI_CreateAccessibilityEventInfo(),
          OH_ArkUI_DestoryAccessibilityEventInfo);
  if (!info || !event ||
      !fill(*p, number, info.get(),
            type == ARKUI_ACCESSIBILITY_NATIVE_EVENT_TYPE_FOCUS_NODE_UPDATE))
    return;
  OH_ArkUI_AccessibilityEventSetEventType(event.get(), type);
  OH_ArkUI_AccessibilityEventSetElementInfo(event.get(), info.get());
  if (!text.empty())
    OH_ArkUI_AccessibilityEventSetTextAnnouncedForAccessibility(event.get(),
                                                                text.c_str());
  // ArkUI copies the event before returning; its completion owns no managed
  // context.
  OH_ArkUI_SendAccessibilityAsyncEvent(provider, event.get(), [](int32_t) {});
}
void Host::close() {
  {
    std::lock_guard lock(mutex);
    if (closed)
      return;
    closed = true;
  }
  unbind();
  {
    std::lock_guard lock(mutex);
    published.reset();
  }
  if (window)
    window->accessibility.reset();
  window = nullptr;
  if (queue) {
    uv_close(
        reinterpret_cast<uv_handle_t *>(&queue->async),
        [](uv_handle_t *handle) { delete static_cast<Queue *>(handle->data); });
    queue = nullptr;
  }
}
} // namespace swhax

int swh_ax_bind(SWHWindow *window) {
  if (auto host = window->accessibility.lock())
    return host->bind();
  return 0;
}
void swh_ax_unbind(SWHWindow *window) {
  if (auto host = window->accessibility.lock())
    host->unbind();
}
void swh_ax_refresh(SWHWindow *window) {
  if (auto host = window->accessibility.lock())
    host->refresh();
}
extern "C" {
struct SWHAXCreated {
  void *pointer;
  int64_t error;
};
SWHAXCreated scoop_window_accessibility_create(void *pointer,
                                               SWAccessibilityCallback callback,
                                               void *context) {
  if (!pointer || !callback || syscall(SYS_gettid) != getpid())
    return {nullptr, -4};
  try {
    auto *window = static_cast<SWHWindow *>(pointer);
    auto host = std::make_shared<swhax::Host>(window);
    auto handle = std::make_unique<swax::Handle>();
    handle->tree = std::make_shared<swax::Tree>(host, callback, context);
    host->tree = handle->tree;
    window->accessibility = host;
    try {
      if (!host->initialize() || host->bind()) {
        handle->tree->close();
        return {nullptr, 1};
      }
      host->refresh();
    } catch (...) {
      handle->tree->close();
      throw;
    }
    return {handle.release(), 0};
  } catch (const std::bad_alloc &) {
    return {nullptr, ENOMEM};
  } catch (...) {
    return {nullptr, 1};
  }
}
}
