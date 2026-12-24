#ifndef SCOOP_WINDOW_ANDROID_WINDOW_H
#define SCOOP_WINDOW_ANDROID_WINDOW_H

#include "../egl/include/scoop_window_egl.h"
#include "../events.h"
#include "../preferences.h"
#include "include/scoop_window_android.h"
#include <android/looper.h>
#include <android/native_window.h>
#include <deque>
#include <jni.h>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace android_scene {
using Callback = int32_t (*)(void *, int32_t);
struct Snapshot {
  double width, height, scale, top, left, bottom, right;
  int32_t visible, focused, occluded, dark, pixelWidth, pixelHeight;
};
struct Edit {
  SWTextEditData data{};
  std::string text;
};
struct Event {
  SWEventHeader header{};
  SWEventData data{};
  SWContactData contact{};
  SWPointerData pointer{};
  SWKeyboardData key{};
  Snapshot snapshot{};
  std::string text;
  std::vector<Edit> edits;
};
struct Application {
  ALooper *loop = nullptr;
  int wake = -1, timer = -1;
  Callback callback;
  void *context;
  std::deque<std::unique_ptr<Event>> events;
  SWInteractionPreferences preferences = sw_unknown_preferences();
  ~Application();
  void signal();
};
using Input = ScoopAndroidInput;
struct Keyboard {
  int32_t state;
  double x, y, width, height;
};
struct Editor {
  bool active = false;
  int purpose = 0;
  int64_t id = 0, revision = -1, sequence = 0, applied = 0;
};
struct Key {
  SWKeyboardData data{};
  std::string text;
};
struct Menu;
struct Accessible;
struct Window {
  Application *app = nullptr;
  int64_t id = 0;
  // All View calls run on the Java main thread that bound this scene.
  JNIEnv *env = nullptr;
  jobject view = nullptr;
  ANativeWindow *surface = nullptr;
  void *renderer = nullptr;
  int (*retire)(void *) = nullptr;
  uint64_t generation = 0;
  int width = 0, height = 0;
  double scale = 1;
  bool focused = false, foreground = false, dark = false;
  int64_t nextContact = 1, modifiers = 0;
  std::unordered_map<int, SWContactData> contacts;
  std::unordered_map<int, Key> keys;
  int32_t commands = 0;
  Keyboard keyboard{1, 0, 0, 0, 0};
  Editor editor;
  Menu *menu = nullptr;
  std::weak_ptr<Accessible> accessible;

  Snapshot snapshot() const;
  Event &emit(int kind);
  bool clearException() const;
  jmethodID method(const char *name, const char *signature) const;
  template <typename... Args>
  bool invoke(const char *name, const char *signature, Args... args) const {
    auto id = method(name, signature);
    if (!id)
      return false;
    env->CallVoidMethod(view, id, args...);
    return !clearException();
  }
  jbyteArray bytes(const uint8_t *text, int64_t length) const;
  void unbind();
  void loseSurface();
  void activity(Snapshot previous);
  void cancel(int reason);
  void disableEditor();
  void contact(const Input &input);
  void key(const Input &input, const uint8_t *bytes, int64_t length);
  void text(const Input &input, const uint8_t *bytes, int64_t length);
  void keyboardChanged(const Input &input);
  void activateMenu(int command);
  void dismissMenu();
  bool accessibleAction(const Input &input);
};
Window *current();
[[noreturn]] void failure(const char *message);
} // namespace android_scene
#endif
