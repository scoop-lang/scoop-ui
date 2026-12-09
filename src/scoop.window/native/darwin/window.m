#import "window.h"
#include <math.h>
#include <time.h>

@interface SWAppKitWindow : NSWindow
@end

@implementation SWAppKitWindow
- (BOOL)canBecomeKeyWindow {
  return sw_window_input_allowed(self);
}
- (BOOL)canBecomeMainWindow {
  return sw_window_input_allowed(self);
}
- (BOOL)worksWhenModal {
  return sw_window_modal_eligible(self);
}
- (void)sendEvent:(NSEvent *)event {
  if (sw_window_input_allowed(self) || !sw_window_input_event(event))
    [super sendEvent:event];
}
@end

@interface SWAppKitPanel : NSPanel
@end
@implementation SWAppKitPanel
- (BOOL)canBecomeKeyWindow {
  return sw_window_input_allowed(self);
}
- (BOOL)canBecomeMainWindow {
  return NO;
}
- (BOOL)worksWhenModal {
  return sw_window_modal_eligible(self);
}
- (void)sendEvent:(NSEvent *)event {
  if (sw_window_input_allowed(self) || !sw_window_input_event(event))
    [super sendEvent:event];
}
@end

double sw_desktop_top(void) {
  return NSMaxY(NSScreen.screens.firstObject.frame);
}

static BOOL sw_is_fullscreen(SWWindow *owner) {
  if (owner.fullscreenTransition != 0)
    return owner.fullscreenTransition < 0;
  return (owner.window.styleMask & NSWindowStyleMaskFullScreen) != 0;
}

SWSnapshot sw_snapshot(SWWindow *owner) {
  NSWindow *window = owner.window;
  NSRect logical = owner.view.bounds;
  NSRect pixels = [owner.view convertRectToBacking:logical];
  NSRect frame = window.frame;
  SWSnapshot result = {0};
  result.width = logical.size.width;
  result.height = logical.size.height;
  result.pixel_width = ceil(pixels.size.width);
  result.pixel_height = ceil(pixels.size.height);
  result.scale = window.backingScaleFactor;
  result.x = frame.origin.x;
  result.y = sw_desktop_top() - NSMaxY(frame);
  result.outer_width = frame.size.width;
  result.outer_height = frame.size.height;
  result.visible = window.visible;
  result.occluded = !(window.occlusionState & NSWindowOcclusionStateVisible);
  result.focused = window.keyWindow;
  result.minimized = window.miniaturized;
  result.maximized = window.zoomed;
  result.fullscreen = sw_is_fullscreen(owner);
  NSAppearanceName appearance =
      [owner.view.effectiveAppearance bestMatchFromAppearancesWithNames:@[
        NSAppearanceNameAqua, NSAppearanceNameDarkAqua
      ]];
  result.dark = [appearance isEqualToString:NSAppearanceNameDarkAqua];
  return result;
}

void sw_stamp_event(SWEventHeader *data) {
  struct timespec time;
  if (clock_gettime(CLOCK_MONOTONIC, &time) != 0) {
    data->time_seconds = 0;
    data->time_nanoseconds = -1;
    return;
  }
  data->time_seconds = time.tv_sec;
  data->time_nanoseconds = time.tv_nsec;
}

SWEvent *sw_event(SWWindow *window, int32_t kind) {
  SWEvent *event = [SWEvent new];
  SWEventHeader header = {.window = window.identity, .kind = kind};
  if (kind == SWKeyboard || kind == SWPointer || kind == SWGesture ||
      kind == SWContact)
    sw_stamp_event(&header);
  event.header = header;
  return event;
}

@implementation SWView
- (BOOL)isAccessibilityElement {
  return self.semanticRoot ? NO : [super isAccessibilityElement];
}
- (NSArray *)accessibilityChildren {
  return self.semanticRoot ? @[ self.semanticRoot ]
                           : [super accessibilityChildren];
}
- (id)accessibilityFocusedUIElement {
  return self.semanticRoot ? sw_accessibility_focused(self)
                           : [super accessibilityFocusedUIElement];
}
- (id)accessibilityHitTest:(NSPoint)point {
  return self.semanticRoot ? [self.semanticRoot accessibilityHitTest:point]
                           : [super accessibilityHitTest:point];
}
- (BOOL)isFlipped {
  return YES;
}
- (BOOL)mouseDownCanMoveWindow {
  return NO;
}
- (BOOL)acceptsFirstResponder {
  return !self.owner.inputBlocked;
}
- (void)viewDidChangeEffectiveAppearance {
  [super viewDidChangeEffectiveAppearance];
  [self.owner emit:6];
}
@end

@implementation SWWindow
- (void)emit:(int32_t)kind {
  if (kind == 2)
    sw_frame_geometry(self);
  SWEvent *event = sw_event(self, kind);
  SWEventData data = event.data;
  SWSnapshot value = sw_snapshot(self);
  data.x = value.width;
  data.y = value.height;
  data.z = value.pixel_width;
  data.w = value.pixel_height;
  data.scale = value.scale;
  if (kind == 3) {
    data.x = value.x;
    data.y = value.y;
  }
  if (kind == 4)
    data.flags = value.focused;
  if (kind == 5)
    data.flags = value.occluded;
  if (kind == 6)
    data.flags = value.dark;
  if (kind == 19)
    data.flags = self.inputBlocked;
  event.data = data;
  [self.application enqueue:event];
}
- (BOOL)windowShouldClose:(NSWindow *)sender {
  if (!self.inputBlocked)
    [self emit:1];
  return NO;
}
- (void)windowDidResize:(NSNotification *)notification {
  [self emit:2];
}
- (void)windowDidChangeBackingProperties:(NSNotification *)notification {
  [self emit:2];
}
- (void)windowDidChangeScreen:(NSNotification *)notification {
  [self emit:2];
}
- (void)windowDidMove:(NSNotification *)notification {
  [self emit:3];
}
- (void)windowDidBecomeKey:(NSNotification *)notification {
  [self.view activateInput];
  [self emit:4];
}
- (void)windowDidResignKey:(NSNotification *)notification {
  [self.view deactivateInput];
  [self emit:4];
}
- (void)windowDidChangeOcclusionState:(NSNotification *)notification {
  [self emit:5];
}
- (void)windowDidMiniaturize:(NSNotification *)notification {
  [self emit:5];
}
- (void)windowDidDeminiaturize:(NSNotification *)notification {
  [self emit:5];
  [self emit:2];
}
- (void)windowWillEnterFullScreen:(NSNotification *)notification {
  self.fullscreenTransition = 1;
}
- (void)windowWillExitFullScreen:(NSNotification *)notification {
  self.fullscreenTransition = -1;
}
- (void)windowDidEnterFullScreen:(NSNotification *)notification {
  self.fullscreenTransition = 0;
  sw_frame_invalidate(self);
}
- (void)windowDidExitFullScreen:(NSNotification *)notification {
  self.fullscreenTransition = 0;
  sw_frame_invalidate(self);
}
- (void)windowDidFailToEnterFullScreen:(NSWindow *)window {
  self.fullscreenTransition = 0;
}
- (void)windowDidFailToExitFullScreen:(NSWindow *)window {
  self.fullscreenTransition = 0;
}
@end

SWResult scoop_window_create(void *application, int64_t identity,
                             const uint8_t *title, int64_t length, double width,
                             double height, int32_t flags, void *parent,
                             int32_t role) {
  @autoreleasepool {
    SWApplication *app = (__bridge SWApplication *)application;
    SWWindow *owner = [SWWindow new];
    owner.application = app;
    owner.identity = identity;
    owner.owningWindow = (__bridge SWWindow *)parent;
    NSWindowStyleMask style = NSWindowStyleMaskBorderless;
    if (flags & 1)
      style |= NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
               NSWindowStyleMaskMiniaturizable;
    if (flags & 2)
      style |= NSWindowStyleMaskResizable;
    if (role && (flags & 1))
      style |= NSWindowStyleMaskUtilityWindow;
    Class windowClass = role ? SWAppKitPanel.class : SWAppKitWindow.class;
    owner.window =
        [[windowClass alloc] initWithContentRect:NSMakeRect(0, 0, width, height)
                                       styleMask:style
                                         backing:NSBackingStoreBuffered
                                           defer:NO];
    if (!owner.window)
      return (SWResult){NULL, 0};
    if (!role && !parent)
      owner.window.collectionBehavior |=
          NSWindowCollectionBehaviorFullScreenPrimary;
    owner.view = [[SWView alloc] initWithFrame:NSMakeRect(0, 0, width, height)];
    owner.view.owner = owner;
    [owner.view installInput];
    owner.window.acceptsMouseMovedEvents = YES;
    owner.view.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    NSView *content = [[NSView alloc] initWithFrame:owner.view.frame];
    [content addSubview:owner.view];
    owner.window.contentView = content;
    owner.window.delegate = owner;
    owner.window.releasedWhenClosed = NO;
    owner.window.title = [[NSString alloc] initWithBytes:title
                                                  length:(NSUInteger)length
                                                encoding:NSUTF8StringEncoding];
    if (flags & 4) {
      owner.transparent = YES;
      owner.window.opaque = NO;
      owner.window.backgroundColor = NSColor.clearColor;
    }
    [owner.window center];
    if (role) {
      ((NSPanel *)owner.window).floatingPanel = NO;
      ((NSPanel *)owner.window).becomesKeyOnlyIfNeeded = NO;
      owner.window.hidesOnDeactivate = NO;
    }
    [owner.window orderOut:nil];
    app.windows[@(identity)] = owner;
    [owner.window makeFirstResponder:owner.view];
    if (flags & 8) {
      if (flags & 16)
        [owner.window makeKeyAndOrderFront:nil];
      else
        [owner.window orderFront:nil];
    }
    [owner emit:2];
    return (SWResult){(__bridge void *)owner, 0};
  }
}

SWSnapshot scoop_window_snapshot(void *pointer) {
  return sw_snapshot((__bridge SWWindow *)pointer);
}

SWActivity scoop_window_activity(void *pointer) {
  NSWindow *window = ((__bridge SWWindow *)pointer).window;
  return (SWActivity){window.keyWindow, window.visible,
                      !(window.occlusionState & NSWindowOcclusionStateVisible)};
}

int32_t scoop_window_drawable(void *pointer) {
  SWWindow *owner = (__bridge SWWindow *)pointer;
  const NSSize size = owner.view.bounds.size;
  return owner.window.visible &&
         (owner.window.occlusionState & NSWindowOcclusionStateVisible) &&
         size.width > 0 && size.height > 0;
}

int64_t scoop_window_fullscreen(void *pointer, int32_t value) {
  SWWindow *owner = (__bridge SWWindow *)pointer;
  NSWindow *window = owner.window;
  int32_t direction = value ? 1 : -1;
  if (owner.fullscreenTransition != 0)
    return owner.fullscreenTransition == direction ? 0 : -5;
  if (sw_is_fullscreen(owner) == (value != 0))
    return 0;
  if (!window.visible || window.miniaturized)
    return -4;
  if (window.inLiveResize)
    return -5;

  owner.fullscreenTransition = direction;
  [window toggleFullScreen:nil];
  return 0;
}

void scoop_window_destroy(void *pointer) {
  SWWindow *owner = (__bridge SWWindow *)pointer;
  owner.destroying = YES;
  [owner.window.parentWindow removeChildWindow:owner.window];
  [owner.view resetInput];
  if (owner.attentionRequest)
    [NSApp cancelUserAttentionRequest:owner.attentionRequest];
  owner.window.delegate = nil;
  owner.view.owner = nil;
  [owner.window orderOut:nil];
  [owner.window close];
  [owner.application.windows removeObjectForKey:@(owner.identity)];
}

void *scoop_window_ns_window(void *pointer) {
  return (__bridge void *)((__bridge SWWindow *)pointer).window;
}
void *scoop_window_ns_view(void *pointer) {
  return (__bridge void *)((__bridge SWWindow *)pointer).view;
}

int64_t scoop_window_title(void *pointer, const uint8_t *text, int64_t length) {
  ((__bridge SWWindow *)pointer).window.title =
      [[NSString alloc] initWithBytes:text
                               length:(NSUInteger)length
                             encoding:NSUTF8StringEncoding];
  return 0;
}
int64_t scoop_window_size(void *pointer, double width, double height) {
  SWWindow *owner = (__bridge SWWindow *)pointer;
  [owner.window setContentSize:NSMakeSize(width, height)];
  [owner emit:2];
  return 0;
}
int64_t scoop_window_visible(void *pointer, int32_t value) {
  SWWindow *owner = (__bridge SWWindow *)pointer;
  if (value)
    sw_show_owned_window(owner, NO);
  else
    [owner.window orderOut:nil];
  [owner emit:5];
  return 0;
}

int64_t scoop_window_focus(void *pointer) {
  SWWindow *owner = (__bridge SWWindow *)pointer;
  [NSApp activate];
  sw_show_owned_window(owner, YES);
  return 0;
}
