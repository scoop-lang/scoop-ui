#include <cerrno>
#include <scoop_rt.h>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <mutex>
#include <new>
#include <poll.h>
#include <sys/eventfd.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <uv.h>

namespace {
using Notify = int (*)(void *);
using Observe = int (*)(void *, int);
struct Watch {
  uv_async_t wake{};
  uv_thread_t waiter{};
  std::mutex mutex;
  std::condition_variable resume;
  int descriptor = -1, stop = -1;
  bool pending = false, stopping = false, exited = false;
  Notify ready{}, removed{};
  Observe observe{};
  void *readyContext{}, *removedContext{}, *observerContext{};

  ~Watch() {
    if (stop >= 0)
      close(stop);
  }
};
struct Created {
  void *pointer;
  int32_t status;
};
void dispose(uv_handle_t *handle) {
  auto *watch = static_cast<Watch *>(handle->data);
  if (watch->removed) {
    scoop_rt_attach_foreign_thread();
    watch->removed(watch->removedContext);
    watch->observe(watch->observerContext, 1);
  }
  delete watch;
}
void wake(Watch *watch) {
  if (uv_async_send(&watch->wake))
    std::abort();
}
[[noreturn]] void failed(const char *operation, int status) {
  std::fprintf(stderr, "Scoop Harmony asyncio %s: %s\n", operation,
               uv_strerror(status));
  std::abort();
}
void waitForReady(void *pointer) {
  auto *watch = static_cast<Watch *>(pointer);
  pollfd descriptors[] = {{watch->descriptor, POLLIN, 0},
                          {watch->stop, POLLIN, 0}};
  for (;;) {
    int status;
    do {
      status = poll(descriptors, 2, -1);
    } while (status < 0 && errno == EINTR);
    if (status < 0)
      failed("wait", uv_translate_sys_error(errno));
    std::unique_lock lock(watch->mutex);
    if (watch->stopping)
      break;
    if (descriptors[0].revents & (POLLERR | POLLHUP | POLLNVAL))
      failed("descriptor", UV_EBADF);
    if (!(descriptors[0].revents & POLLIN))
      continue;
    watch->pending = true;
    wake(watch);
    // The owner drains its own epoll backend. Do not spin on level readiness
    // while its callback is queued or running, and never enter managed code
    // here.
    watch->resume.wait(lock,
                       [watch] { return watch->stopping || !watch->pending; });
    if (watch->stopping)
      break;
  }
  {
    std::lock_guard lock(watch->mutex);
    watch->exited = true;
  }
  wake(watch);
}
void dispatch(uv_async_t *handle) {
  auto *watch = static_cast<Watch *>(handle->data);
  bool stopping;
  {
    std::lock_guard lock(watch->mutex);
    stopping = watch->stopping;
    if (stopping ? !watch->exited : !watch->pending)
      return;
  }
  if (stopping) {
    if (uv_thread_join(&watch->waiter))
      std::abort();
    uv_close(reinterpret_cast<uv_handle_t *>(&watch->wake), dispose);
    return;
  }
  scoop_rt_attach_foreign_thread();
  watch->ready(watch->readyContext);
  watch->observe(watch->observerContext, 0);
  {
    std::lock_guard lock(watch->mutex);
    watch->pending = false;
  }
  watch->resume.notify_one();
}
} // namespace

extern "C" {
bool scoop_window_io_scene_main_thread() {
  return syscall(SYS_gettid) == getpid();
}
Created scoop_window_io_scene_watch(void *loop, int32_t descriptor, Notify ready,
                                   void *readyContext, Observe observe,
                                   void *observerContext) {
  if (fcntl(descriptor, F_GETFD) < 0)
    return {nullptr, uv_translate_sys_error(errno)};
  auto *watch = new (std::nothrow) Watch;
  if (!watch)
    return {nullptr, UV_ENOMEM};
  watch->descriptor = descriptor;
  watch->stop = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
  if (watch->stop < 0) {
    const int status = uv_translate_sys_error(errno);
    delete watch;
    return {nullptr, status};
  }
  int status =
      uv_async_init(static_cast<uv_loop_t *>(loop), &watch->wake, dispatch);
  if (status) {
    delete watch;
    return {nullptr, status};
  }
  watch->wake.data = watch;
  watch->ready = ready;
  watch->readyContext = readyContext;
  watch->observe = observe;
  watch->observerContext = observerContext;
  status = uv_thread_create(&watch->waiter, waitForReady, watch);
  if (status) {
    // Flush close processing even when ArkUI is otherwise idle.
    wake(watch);
    uv_close(reinterpret_cast<uv_handle_t *>(&watch->wake), dispose);
    return {nullptr, status};
  }
  return {watch, 0};
}
void scoop_window_io_scene_remove(void *pointer, Notify removed, void *context) {
  auto *watch = static_cast<Watch *>(pointer);
  watch->removed = removed;
  watch->removedContext = context;
  {
    std::lock_guard lock(watch->mutex);
    watch->stopping = true;
  }
  const uint64_t one = 1;
  ssize_t written;
  do {
    written = write(watch->stop, &one, sizeof(one));
  } while (written < 0 && errno == EINTR);
  if (written != sizeof(one))
    failed("stop", uv_translate_sys_error(errno));
  watch->resume.notify_one();
}
}
