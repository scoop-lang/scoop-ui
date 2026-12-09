#import "../../../scoop.window/native/darwin/window.h"

bool scoop_markdown_test_cursor(void *pointer, bool text) {
  SWView *view = (__bridge SWView *)pointer;
  NSCursor *expected = text ? NSCursor.IBeamCursor : NSCursor.arrowCursor;
  return [view.cursor isEqual:expected] &&
         (!view.pointerInside || [NSCursor.currentCursor isEqual:expected]);
}
