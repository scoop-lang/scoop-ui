#import <AppKit/AppKit.h>
#include <stdint.h>

static id document_element(id node) {
  if ([[node accessibilityLabel] isEqualToString:@"Markdown document"])
    return node;
  for (id child in [node accessibilityChildren]) {
    id match = document_element(child);
    if (match) return match;
  }
  return nil;
}

double scoop_markdown_test_page_width(void *handle) {
  NSView *view = (__bridge NSView *)handle;
  id page = document_element(view);
  return page ? NSWidth([page accessibilityFrame]) : 0;
}

double scoop_markdown_test_page_center(void *handle) {
  NSView *view = (__bridge NSView *)handle;
  id page = document_element(view);
  if (!page) return -1;
  return NSMidX([page accessibilityFrame]) - NSMidX(view.window.frame);
}

static id vertical_scrollbar(id node) {
  if ([[node accessibilityRole] isEqualToString:NSAccessibilityScrollBarRole] &&
      [node accessibilityOrientation] == NSAccessibilityOrientationVertical)
    return node;
  for (id child in [node accessibilityChildren]) {
    id found = vertical_scrollbar(child);
    if (found) return found;
  }
  return nil;
}

double scoop_markdown_test_page_scrollbar_inset(void *handle) {
  NSView *view = (__bridge NSView *)handle;
  id bar = vertical_scrollbar(document_element(view));
  if (!bar) return -1000;
  return NSMaxX(view.window.frame) - NSMaxX([bar accessibilityFrame]);
}

void scoop_markdown_test_accept_export(void *handle) {
  NSView *view = (__bridge NSView *)handle;
  __block NSUInteger attempts = 0;
  [NSTimer scheduledTimerWithTimeInterval:0.12 repeats:YES block:^(NSTimer *timer) {
    if (++attempts > 80) { [timer invalidate]; return; }
    NSWindow *sheet = view.window.attachedSheet;
    if (![sheet isKindOfClass:NSSavePanel.class]) return;
    [timer invalidate];
    [view.window endSheet:sheet returnCode:NSModalResponseOK];
  }];
}
