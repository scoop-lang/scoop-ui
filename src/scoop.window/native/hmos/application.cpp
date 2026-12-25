#include "window.h"
#include <scoop_rt.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <sys/syscall.h>
#include <unistd.h>

[[noreturn]] void swh_failure(const char *message) {
  std::fprintf(stderr, "Scoop mobile window: %s\n", message);
  std::abort();
}
SWEventHeader swh_header(SWHWindow *window, int32_t kind) {
  timespec now{};
  if (clock_gettime(CLOCK_MONOTONIC, &now))
    swh_failure("input clock failed");
  return {window->identity, kind, now.tv_sec, now.tv_nsec};
}
void swh_enqueue(SWHApplication *app, std::unique_ptr<SWHEvent> event) {
  std::lock_guard lock(app->mutex);
  if (!app->callback)
    return;
  auto *value = event.release();
  if (app->last)
    app->last->next = value;
  else
    app->first = value;
  app->last = value;
  if (uv_async_send(&app->async))
    swh_failure("owner wake failed");
}
void swh_emit(SWHWindow *window, int32_t kind) {
  if (kind == 2 || kind == 4 || kind == 5 || kind == 6)
    swh_ax_refresh(window);
  auto event = std::make_unique<SWHEvent>();
  event->header = swh_header(window, kind);
  event->snapshot = swh_snapshot(window);
  swh_enqueue(window->app, std::move(event));
}
static void deliver(SWHApplication *app, int stage) {
  if (app->callback) {
    scoop_rt_attach_foreign_thread();
    if (!app->callback(app->context, stage))
      swh_failure("unhandled application callback failure");
  }
}
static void closed(uv_handle_t *handle) {
  auto *app = static_cast<SWHApplication *>(handle->data);
  if (--app->handles == 0)
    delete app;
}
extern "C" {
int32_t scoop_window_is_main_thread(void) {
  return syscall(SYS_gettid) == getpid();
}
void *scoop_window_mobile_application_create(void *loop, SWHCallback callback,
                                           void *context) {
  if (!loop || !callback || !scoop_window_is_main_thread())
    return nullptr;
  auto *app = new (std::nothrow) SWHApplication;
  if (!app)
    return nullptr;
  app->loop = static_cast<uv_loop_t *>(loop);
  app->owner = uv_thread_self();
  app->context = context;
  if (uv_async_init(app->loop, &app->async, [](uv_async_t *handle) {
        deliver(static_cast<SWHApplication *>(handle->data), 0);
      })) {
    delete app;
    return nullptr;
  }
  app->async.data = app;
  app->handles = 1;
  if (uv_timer_init(app->loop, &app->timer)) {
    uv_close(reinterpret_cast<uv_handle_t *>(&app->async), closed);
    return nullptr;
  }
  app->timer.data = app;
  ++app->handles;
  app->callback = callback;
  return app;
}
void scoop_window_application_wake(void *pointer) {
  auto *app = static_cast<SWHApplication *>(pointer);
  if (uv_async_send(&app->async))
    swh_failure("owner wake failed");
}
void scoop_window_application_deadline(void *pointer, double seconds) {
  auto *app = static_cast<SWHApplication *>(pointer);
  uv_timer_stop(&app->timer);
  if (seconds < 0 || !std::isfinite(seconds) || !app->callback)
    return;
  double milliseconds = std::ceil(seconds * 1000.0);
  if (milliseconds >= static_cast<double>(UINT64_MAX))
    swh_failure("invalid deadline");
  if (uv_timer_start(
          &app->timer,
          [](uv_timer_t *handle) {
            deliver(static_cast<SWHApplication *>(handle->data), 1);
          },
          static_cast<uint64_t>(milliseconds), 0))
    swh_failure("deadline scheduling failed");
}
void scoop_window_mobile_application_destroy(void *pointer) {
  auto *app = static_cast<SWHApplication *>(pointer);
  {
    std::lock_guard lock(app->mutex);
    app->callback = nullptr;
    while (app->first) {
      auto *event = app->first;
      app->first = event->next;
      delete event;
    }
    app->last = nullptr;
  }
  uv_timer_stop(&app->timer);
  uv_close(reinterpret_cast<uv_handle_t *>(&app->timer), closed);
  uv_close(reinterpret_cast<uv_handle_t *>(&app->async), closed);
}
void *scoop_window_next_event(void *pointer) {
  auto *app = static_cast<SWHApplication *>(pointer);
  std::lock_guard lock(app->mutex);
  auto *event = app->first;
  if (!event)
    return nullptr;
  app->first = event->next;
  event->next = nullptr;
  if (!app->first)
    app->last = nullptr;
  return event;
}
SWEventHeader scoop_window_event_header(void *event) {
  return static_cast<SWHEvent *>(event)->header;
}
SWEventData scoop_window_event_data(void *event) {
  return static_cast<SWHEvent *>(event)->data;
}
SWHSnapshot scoop_window_mobile_event_snapshot(void *event) {
  return static_cast<SWHEvent *>(event)->snapshot;
}
SWPointerData scoop_window_event_pointer(void *event) {
  return static_cast<SWHEvent *>(event)->pointer;
}
SWContactData scoop_window_event_contact(void *event) {
  return static_cast<SWHEvent *>(event)->contact;
}
SWKeyboardData scoop_window_event_keyboard(void *pointer) {
  auto *event = static_cast<SWHEvent *>(pointer);
  auto result = event->keyboard;
  result.text = reinterpret_cast<const uint8_t *>(event->text.data());
  result.text_length = static_cast<int64_t>(event->text.size());
  return result;
}
int64_t scoop_window_event_modifiers(void *event) {
  return static_cast<SWHEvent *>(event)->keyboard.modifiers;
}
void scoop_window_event_release(void *event) {
  delete static_cast<SWHEvent *>(event);
}
SWInteractionPreferences scoop_window_interaction_preferences(void *pointer) {
  return static_cast<SWHApplication *>(pointer)->preferences;
}
}
