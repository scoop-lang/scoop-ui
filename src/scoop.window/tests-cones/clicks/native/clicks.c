#include "../../../native/clicks.h"
#include "../../../native/hmos/desktop_input.h"

int32_t scoop_test_click_sequence(int32_t scenario);
int32_t scoop_test_harmony_input(int32_t scenario);

#define CHECK(value)                                                           \
  do {                                                                         \
    if (!(value))                                                              \
      return __LINE__;                                                         \
  } while (0)

static int press(SWClicks *clicks, uint32_t time, int button, double x,
                 double y, bool twice) {
  return sw_clicks_press(clicks, time, button, x, y, 500, 4, 6, twice);
}

int32_t scoop_test_click_sequence(int32_t scenario) {
  SWClicks clicks = {0};
  switch (scenario) {
  case 0:
    CHECK(press(&clicks, 100, 0, 20, 30, false) == 1);
    CHECK(press(&clicks, 120, 0, 20, 30, true) == 2);
    CHECK(press(&clicks, 140, 0, 20, 30, false) == 3);
    CHECK(press(&clicks, 160, 0, 20, 30, true) == 4);
    clicks = (SWClicks){0};
    CHECK(press(&clicks, 200, 0, 20, 30, true) == 2);
    CHECK(press(&clicks, 220, 0, 20, 30, false) == 3);
    break;
  case 1:
    CHECK(press(&clicks, 100, 0, 0, 0, false) == 1);
    CHECK(press(&clicks, 600, 0, 0, 0, false) == 2);
    CHECK(press(&clicks, 1101, 0, 0, 0, false) == 1);
    clicks = (SWClicks){0};
    CHECK(press(&clicks, UINT32_MAX - 15, 0, 0, 0, false) == 1);
    CHECK(press(&clicks, 32, 0, 0, 0, false) == 2);
    CHECK(press(&clicks, 31, 0, 0, 0, false) == 1);
    break;
  case 2:
    CHECK(press(&clicks, 100, 0, 20, 30, false) == 1);
    CHECK(press(&clicks, 120, 0, 18, 27, false) == 2);
    CHECK(press(&clicks, 140, 0, 20, 27, false) == 1);
    CHECK(press(&clicks, 160, 0, 20, 30, false) == 1);
    CHECK(press(&clicks, 180, 0, 40, 60, false) == 1);
    CHECK(press(&clicks, 200, 0, 40, 60, true) == 2);
    break;
  case 3:
    CHECK(press(&clicks, 100, 0, 20, 30, false) == 1);
    sw_clicks_move(&clicks, 24, 33, 4, 3);
    CHECK(clicks.count == 1);
    sw_clicks_move(&clicks, 24.5, 30, 4, 3);
    CHECK(clicks.count == 0);
    sw_clicks_move(&clicks, 20, 30, 4, 3);
    CHECK(press(&clicks, 120, 0, 20, 30, true) == 1);
    CHECK(press(&clicks, 140, 0, 20, 30, false) == 2);
    sw_clicks_move(&clicks, 20, 33.5, 4, 3);
    CHECK(press(&clicks, 160, 0, 20, 30, false) == 1);
    break;
  case 4:
    CHECK(press(&clicks, 100, 0, 20, 30, false) == 1);
    CHECK(press(&clicks, 120, 0, 20, 30, true) == 2);
    sw_clicks_reset(&clicks);
    CHECK(press(&clicks, 140, 0, 20, 30, true) == 1);
    CHECK(press(&clicks, 160, 1, 20, 30, false) == 1);
    CHECK(press(&clicks, 180, 0, 20, 30, false) == 1);
    clicks.count = INT_MAX;
    CHECK(press(&clicks, 200, 0, 20, 30, false) == INT_MAX);
    break;
  case 5:
    CHECK(sw_clicks_press(&clicks, 100, 0, 20, 30, 100, 4, 6, false) == 1);
    CHECK(sw_clicks_press(&clicks, 400, 0, 27, 30, 500, 16, 6, false) == 2);
    CHECK(sw_clicks_press(&clicks, 450, 0, 30, 30, 100, 4, 6, false) == 1);
    CHECK(sw_clicks_press(&clicks, 551, 0, 30, 30, 100, 4, 6, false) == 1);
    break;
  default:
    return -1;
  }
  return 0;
}

int32_t scoop_test_harmony_input(int32_t scenario) {
  SWHPointerState mouse = {0};
  SWPointerData event = {0};
  event.kind = SWPointerPressed;
  switch (scenario) {
  case 0:
    event.button = -1;
    CHECK(!swh_route_pointer(&mouse, 0, 0, &event));
    event.button = 5;
    CHECK(!swh_route_pointer(&mouse, 0, 0, &event));
    event.button = 1;
    CHECK(swh_route_pointer(&mouse, 0, 0, &event));
    CHECK(event.click_count == 1);
    CHECK(!swh_route_pointer(&mouse, 0, 5, &event));
    event.kind = SWPointerReleased;
    CHECK(swh_route_pointer(&mouse, 0, 10, &event));
    event.kind = SWPointerPressed;
    CHECK(swh_route_pointer(&mouse, 0, 80, &event));
    CHECK(event.click_count == 2);
    event.button = 2;
    CHECK(swh_route_pointer(&mouse, 0, 85, &event));
    CHECK(event.click_count == 1);
    event.kind = SWPointerReleased;
    event.button = 1;
    CHECK(swh_route_pointer(&mouse, 0, 90, &event));
    CHECK(event.click_count == 2);
    event.kind = SWPointerCancelled;
    CHECK(swh_route_pointer(&mouse, 0, 100, &event));
    CHECK(!swh_route_pointer(&mouse, 0, 110, &event));
    event.kind = SWPointerReleased;
    event.button = 2;
    CHECK(!swh_route_pointer(&mouse, 0, 115, &event));
    break;
  case 1:
    CHECK(swh_route_pointer(&mouse, 1, 10, &event));
    CHECK(!swh_route_pointer(&mouse, 2, 20, &event));
    CHECK(!swh_route_pointer(&mouse, 0, 25, &event));
    event.kind = SWPointerMoved;
    CHECK(!swh_route_pointer(&mouse, 2, 30, &event));
    CHECK(swh_route_pointer(&mouse, 1, 35, &event));
    event.kind = SWPointerCancelled;
    CHECK(swh_route_pointer(&mouse, 1, 40, &event));
    event.kind = SWPointerPressed;
    CHECK(swh_route_pointer(&mouse, 0, 45, &event));
    CHECK(event.click_count == 1);
    CHECK(!swh_route_pointer(&mouse, 3, 50, &event));
    event.kind = SWPointerReleased;
    CHECK(swh_route_pointer(&mouse, 0, 55, &event));
    event.scale = 2.0;
    sw_pointer_scroll(&event, true, -3, 5, SWScrollNone, SWScrollNone);
    CHECK(swh_route_pointer(&mouse, 0, 60, &event));
    CHECK(fabs(event.delta_x + 6.0) < 1e-8 &&
          fabs(event.delta_y - 10.0) < 1e-8);
    break;
  case 2:
    for (uint32_t i = 0; i < 10; ++i) {
      CHECK(swh_key_scalar(2000 + i, 0, 0) == '0' + i);
      CHECK(swh_key_scalar(2000 + i, 0, 1) == '0' + i);
      CHECK(swh_should_commit(2000 + i, '0' + i, 0, true, false));
      CHECK(!swh_should_commit(2000 + i, '0' + i, 1, true, false));
      CHECK(!swh_should_commit(2000 + i, '0' + i, 0, true, true));
      CHECK(!swh_should_commit(2000 + i, '0' + i, 0, false, false));
    }
    CHECK(swh_key_scalar(2035, 19, 1) == 's');
    CHECK(swh_key_scalar(2031, 0, 1) == 'o');
    CHECK(swh_key_scalar(2042, 26, 3) == 'z');
    CHECK(swh_key_scalar(2001, 0, 2) == 0);
    CHECK(swh_key_scalar(2001, '!', 2) == '!');
    CHECK(swh_key_scalar(2104, 0, 64) == '1');
    CHECK(swh_key_scalar(2104, 0, 0) == 0);
    CHECK(!swh_should_commit(2054, '\r', 0, true, false));
    CHECK(!swh_should_commit(2035, 's', 4, true, false));
    CHECK(swh_should_commit(2017, 0x1f600, 0, true, false));
    break;
  case 3:
    CHECK(swh_key_scalar(2035, 83, 1) == 's');
    CHECK(swh_key_scalar(2031, 'O', 1) == 'o');
    CHECK(swh_key_scalar(2002, 64, 1) == '2');
    for (uint32_t i = 0; i < 26; ++i) {
      CHECK(swh_key_scalar(2017 + i, 'A' + i, 1 | 2) == 'a' + i);
      CHECK(swh_key_scalar(2017 + i, 'A' + i, 1 | 32) == 'a' + i);
      CHECK(swh_key_scalar(2017 + i, 'A' + i, 2) == 'A' + i);
    }
    for (uint32_t i = 0; i < 10; ++i) {
      CHECK(swh_key_scalar(2000 + i, '!', 1 | 2) == '0' + i);
      CHECK(swh_key_scalar(2000 + i, '!', 2) == '!');
    }
    CHECK(swh_key_scalar(2035, 0x00df, 1 | 4) == 0x00df);
    CHECK(swh_key_scalar(2002, '@', 1 | 4) == '@');
    CHECK(!swh_should_commit(2035, 's', 1 | 2, true, false));
    break;
  default:
    return -1;
  }
  return 0;
}
