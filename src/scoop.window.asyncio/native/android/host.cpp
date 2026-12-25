#include <android/looper.h>
#include <cerrno>
#include <cstdint>
#include <memory>
#include <new>
#include <scoop_rt.h>
#include <unistd.h>
#include <unordered_map>

namespace {
using Notify = int (*)(void *);
using Observe = int (*)(void *, int);
struct Watch {
  ALooper *loop;
  int descriptor;
  Notify ready;
  void *context;
  Observe observe;
  void *observer;
  Notify removed = nullptr;
  void *removal = nullptr;
  bool dispatching = false;
};
struct Created {
  void *pointer;
  int32_t status;
};

// ALooper may already have selected this callback when another source
// closes the scope. Look up the live watch before dereferencing its address.
thread_local std::unordered_map<int, Watch *> watches;

void dispose(Watch *watch) {
  watches.erase(watch->descriptor);
  std::unique_ptr<Watch> owner(watch);
  scoop_rt_attach_foreign_thread();
  watch->removed(watch->removal);
  watch->observe(watch->observer, 1);
}

int readable(int fd, int, void *pointer) {
  auto entry = watches.find(fd);
  if (entry == watches.end() || entry->second != pointer)
    return 0;
  auto *watch = static_cast<Watch *>(pointer);
  watch->dispatching = true;
  scoop_rt_attach_foreign_thread();
  watch->ready(watch->context);
  watch->observe(watch->observer, 0);
  watch->dispatching = false;
  if (!watch->removed)
    return 1;
  dispose(watch);
  return 0;
}
} // namespace

extern "C" {
bool scoop_window_io_scene_main_thread() { return gettid() == getpid(); }
Created scoop_window_io_scene_watch(void *host, int32_t descriptor,
                                    Notify ready, void *context,
                                    Observe observe, void *observer) {
  auto *loop = ALooper_forThread();
  if (!loop || loop != host || !scoop_window_io_scene_main_thread())
    return {nullptr, EINVAL};
  std::unique_ptr<Watch> watch(new (std::nothrow) Watch{
      loop, descriptor, ready, context, observe, observer});
  if (!watch)
    return {nullptr, ENOMEM};
  if (!watches.emplace(descriptor, watch.get()).second)
    return {nullptr, EBUSY};
  if (ALooper_addFd(loop, descriptor, ALOOPER_POLL_CALLBACK,
                    ALOOPER_EVENT_INPUT, readable, watch.get()) < 0) {
    watches.erase(descriptor);
    return {nullptr, errno ? errno : EIO};
  }
  return {watch.release(), 0};
}

void scoop_window_io_scene_remove(void *pointer, Notify removed,
                                  void *context) {
  auto *watch = static_cast<Watch *>(pointer);
  watch->removed = removed;
  watch->removal = context;
  if (watch->dispatching)
    return;
  ALooper_removeFd(watch->loop, watch->descriptor);
  dispose(watch);
}
}
