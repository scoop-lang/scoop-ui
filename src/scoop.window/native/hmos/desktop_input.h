#ifndef SCOOP_WINDOW_HMOS_DESKTOP_INPUT_H
#define SCOOP_WINDOW_HMOS_DESKTOP_INPUT_H

#include "../clicks.h"
#include "../input.h"

/* Ctrl chords can report uppercase letters or control characters even with
 * Shift up. Derive the shortcut from KeyCode and keep the modifiers separate.
 * Ctrl+Alt and ordinary typing retain the active keyboard layout. */
static inline uint32_t swh_key_scalar(uint32_t code, uint32_t scalar,
                                      int64_t modifiers) {
  bool ctrl = (modifiers & (1 | 4)) == 1;
  if (ctrl && code >= 2017 && code <= 2042)
    return 'a' + code - 2017;
  if (ctrl && code >= 2000 && code <= 2009)
    return '0' + code - 2000;
  if (scalar >= 0x20 && scalar != 0x7f)
    return scalar;
  if (code >= 2000 && code <= 2009 && !(modifiers & 23))
    return '0' + code - 2000;
  if (code >= 2103 && code <= 2112 && (modifiers & 64) && !(modifiers & 23))
    return '0' + code - 2103;
  return scalar;
}

static inline bool swh_should_commit(uint32_t code, uint32_t scalar,
                                     int64_t modifiers, bool active,
                                     bool composing) {
  if (!active || composing || (modifiers & (1 | 4 | 8 | 16)) || scalar < 0x20 ||
      (scalar >= 0x7f && scalar <= 0x9f))
    return false;
  /* Named editing/navigation keys already have a command path. */
  return !(code >= 2012 && code <= 2015) && code != 2049 && code != 2054 &&
         code != 2055 && !(code >= 2067 && code <= 2102) && code != 2119;
}

typedef struct {
  SWClicks clicks;
  int32_t pressed[5];
  int64_t touch; /* zero for hardware, positive contact ID for emulated mouse */
} SWHPointerState;

static inline bool swh_pressed(const SWHPointerState *state) {
  for (int i = 0; i < 5; ++i)
    if (state->pressed[i])
      return true;
  return false;
}

static inline bool swh_cancel_pointer(SWHPointerState *state) {
  bool active = swh_pressed(state);
  sw_clicks_reset(&state->clicks);
  state->touch = 0;
  for (int i = 0; i < 5; ++i)
    state->pressed[i] = 0;
  return active;
}

/* One stream owns a drag until release or cancellation. Mouse events are
 * independent of synthetic touch contacts forwarded by some XComponents. */
static inline bool swh_route_pointer(SWHPointerState *state, int64_t touch,
                                     uint32_t ms, SWPointerData *event) {
  if (touch != state->touch) {
    if (!touch || event->kind != SWPointerPressed || swh_pressed(state))
      return false;
    state->touch = touch;
  }
  if (event->kind == SWPointerCancelled)
    return swh_cancel_pointer(state);
  if (event->kind == SWPointerMoved)
    sw_clicks_move(&state->clicks, event->x, event->y, 5, 5);
  if (event->kind != SWPointerPressed && event->kind != SWPointerReleased)
    return true;
  int button = event->button;
  if (button < 0 || button >= 5)
    return false;
  if (event->kind == SWPointerPressed) {
    if (state->pressed[button])
      return false;
    state->pressed[button] =
        sw_clicks_press(&state->clicks, ms, touch ? 5 : button, event->x,
                        event->y, 450, 10, 10, false);
    event->click_count = state->pressed[button];
  } else {
    if (!state->pressed[button])
      return false;
    event->click_count = state->pressed[button];
    state->pressed[button] = 0;
    state->touch = 0;
  }
  return true;
}

#endif
