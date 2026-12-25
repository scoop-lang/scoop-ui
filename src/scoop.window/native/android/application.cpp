#include "window.h"
#include <android/log.h>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <ctime>
#include <scoop_rt.h>
#include <sys/eventfd.h>
#include <sys/timerfd.h>
#include <unistd.h>

namespace android_scene {
[[noreturn]] void failure(const char *message) {
  __android_log_print(ANDROID_LOG_ERROR, "ScoopWindow", "%s", message);
  std::abort();
}

// ALooper may already have copied another ready descriptor into this turn's
// response list. Resolve the owner again before touching a retired callback.
static thread_local std::unordered_map<int, Application *> sources;

Application::~Application() {
  for (int descriptor : {wake, timer}) {
    if (descriptor < 0)
      continue;
    if (sources.erase(descriptor))
      ALooper_removeFd(loop, descriptor);
    close(descriptor);
  }
}

void Application::signal() {
  int status;
  do {
    status = eventfd_write(wake, 1);
  } while (status && errno == EINTR);
  if (status && errno != EAGAIN)
    failure("window wake failed");
}

Event &Window::emit(int kind) {
  timespec now{};
  if (clock_gettime(CLOCK_MONOTONIC, &now))
    failure("window clock failed");
  auto event = std::make_unique<Event>();
  event->header = {id, kind, now.tv_sec, now.tv_nsec};
  event->snapshot = snapshot();
  bool wake = app->events.empty();
  auto &result = *app->events.emplace_back(std::move(event));
  if (wake)
    app->signal();
  return result;
}

static int deliver(int fd, int, void *pointer) {
  auto entry = sources.find(fd);
  if (entry == sources.end() || entry->second != pointer)
    return 0;
  auto *app = entry->second;
  uint64_t count;
  ssize_t bytes;
  do {
    bytes = read(fd, &count, sizeof(count));
  } while (bytes < 0 && errno == EINTR);
  if (bytes < 0 && errno == EAGAIN)
    return 1;
  if (bytes != sizeof(count))
    failure("reading a window notification failed");
  int stage = fd == app->timer ? 1 : 0;
  scoop_rt_attach_foreign_thread();
  if (!app->callback(app->context, stage))
    failure("uncaught exception during Android window dispatch");
  // Dispatch can close the application and unregister both descriptors.
  return 1;
}
} // namespace android_scene

using namespace android_scene;
extern "C" {
int32_t scoop_window_is_main_thread() { return gettid() == getpid(); }

void *scoop_window_mobile_application_create(void *loop, Callback callback,
                                             void *context) {
  if (!loop || ALooper_forThread() != loop || !scoop_window_is_main_thread())
    return nullptr;
  try {
    auto app = std::make_unique<Application>();
    app->loop = static_cast<ALooper *>(loop);
    app->context = context;
    app->callback = callback;
    app->wake = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    app->timer = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
    for (int fd : {app->wake, app->timer}) {
      if (fd < 0)
        return nullptr;
      sources.emplace(fd, app.get());
      if (ALooper_addFd(app->loop, fd, ALOOPER_POLL_CALLBACK,
                        ALOOPER_EVENT_INPUT, deliver, app.get()) < 0)
        return nullptr;
    }
    return app.release();
  } catch (...) {
    return nullptr;
  }
}
void scoop_window_application_wake(void *pointer) {
  static_cast<Application *>(pointer)->signal();
}
void scoop_window_application_deadline(void *pointer, double seconds) {
  auto *app = static_cast<Application *>(pointer);
  itimerspec alarm{};
  if (seconds >= 0 && std::isfinite(seconds)) {
    auto whole = std::floor(seconds);
    if (whole >= static_cast<double>(INT64_MAX))
      failure("window deadline out of range");
    alarm.it_value.tv_sec = static_cast<time_t>(whole);
    alarm.it_value.tv_nsec = static_cast<long>((seconds - whole) * 1e9);
    if (!alarm.it_value.tv_sec && !alarm.it_value.tv_nsec)
      alarm.it_value.tv_nsec = 1;
  }
  if (timerfd_settime(app->timer, 0, &alarm, nullptr))
    failure("scheduling a window deadline failed");
}
void scoop_window_mobile_application_destroy(void *pointer) {
  delete static_cast<Application *>(pointer);
}
void *scoop_window_next_event(void *pointer) {
  auto &events = static_cast<Application *>(pointer)->events;
  if (events.empty())
    return nullptr;
  auto *event = events.front().release();
  events.pop_front();
  return event;
}
SWEventHeader scoop_window_event_header(void *event) {
  return static_cast<Event *>(event)->header;
}
SWEventData scoop_window_event_data(void *event) {
  return static_cast<Event *>(event)->data;
}
Snapshot scoop_window_mobile_event_snapshot(void *event) {
  return static_cast<Event *>(event)->snapshot;
}
SWPointerData scoop_window_event_pointer(void *event) {
  return static_cast<Event *>(event)->pointer;
}
SWContactData scoop_window_event_contact(void *event) {
  return static_cast<Event *>(event)->contact;
}
SWKeyboardData scoop_window_event_keyboard(void *event) {
  auto &value = *static_cast<Event *>(event);
  auto result = value.key;
  result.text = reinterpret_cast<const uint8_t *>(value.text.data());
  result.text_length = static_cast<int64_t>(value.text.size());
  return result;
}
int64_t scoop_window_event_modifiers(void *event) {
  return static_cast<Event *>(event)->key.modifiers;
}
void scoop_window_event_release(void *event) {
  delete static_cast<Event *>(event);
}
SWInteractionPreferences scoop_window_interaction_preferences(void *pointer) {
  return static_cast<Application *>(pointer)->preferences;
}
}
