#ifndef SCOOP_HARMONY_APP_API_H
#define SCOOP_HARMONY_APP_API_H
#include <stdint.h>

enum ScoopHostOperation {
  ScoopBind = 1,
  ScoopUpdate,
  ScoopUnbind,
  ScoopClose,
  ScoopKey,
  ScoopKeyboard,
  ScoopKeyboardVisible
};
typedef struct {
  void *loop, *environment;
  void (*report_error)(const uint8_t *, int64_t);
} ScoopHostApi;
typedef struct {
  int32_t (*invoke)(int32_t operation, const void *input, void *context);
  void *context;
} ScoopSceneApi;
typedef struct {
  void *component, *context, *surface;
} ScoopBinding;
typedef struct {
  double scale, textScale, x, y, top, left, bottom, right;
  int32_t width, height, foreground, focused, dark, reduced, rtl;
  const uint8_t *language;
  int64_t languageLength;
} ScoopView;
typedef struct {
  uint32_t code;
  int32_t pressed;
  uint32_t unicode;
  int32_t flags;
} ScoopKeyInput;
typedef struct {
  int32_t state;
  double x, y, width, height;
} ScoopKeyboardInput;
#endif
