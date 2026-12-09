#import <AppKit/AppKit.h>
#import <objc/runtime.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

@interface MarkdownFileDrag : NSObject
@property(nonatomic, strong) NSPasteboard *draggingPasteboard;
@property(nonatomic) NSPoint draggingLocation;
@end
@implementation MarkdownFileDrag
- (NSDragOperation)draggingSourceOperationMask { return NSDragOperationCopy; }
- (id)draggingSource { return nil; }
- (NSInteger)draggingSequenceNumber { return 764; }
@end

static int drop_result;
static int drop_files(NSView *view, NSString *directory) {
  @autoreleasepool {
    NSPasteboard *board = [NSPasteboard pasteboardWithUniqueName];
    @try {
      NSURL *one = [NSURL fileURLWithPath:[directory stringByAppendingPathComponent:@"a/photo.png"]];
      NSURL *two = [NSURL fileURLWithPath:[directory stringByAppendingPathComponent:@"b/photo.png"]];
      if (![board writeObjects:@[one, two]]) return -2;
      MarkdownFileDrag *drag = [MarkdownFileDrag new];
      drag.draggingPasteboard = board;
      id<NSDraggingInfo> info = (id<NSDraggingInfo>)drag;
      id target = [view valueForKey:@"dropTarget"];
      if (!target) return -3;
      if (![[target valueForKey:@"enabled"] boolValue]) return -4;
      if (!view.window.visible) return -5;
      if (board.pasteboardItems.count != 2) return -6;
      for (NSPasteboardItem *item in board.pasteboardItems)
        if (![item.types containsObject:NSPasteboardTypeFileURL]) return -7;
      int stage = 1;
      for (NSUInteger row = 1; row < 18; row++) {
        NSPoint point = NSMakePoint(NSWidth(view.bounds) * .66, NSHeight(view.bounds) * row / 18);
        drag.draggingLocation = [view convertPoint:point toView:nil];
        if ([view draggingEntered:info] == NSDragOperationCopy) {
          stage = MAX(stage, 2);
          if ([view prepareForDragOperation:info]) {
            stage = 3;
            if ([view performDragOperation:info]) return 0;
          }
        }
        [view draggingExited:info];
      }
      return stage;
    } @finally {
      [board releaseGlobally];
    }
  }
}

int scoop_markdown_test_file_drop(void *handle, const uint8_t *bytes, int64_t length) {
  NSView *view = (__bridge NSView *)handle;
  NSString *dir = [[NSString alloc] initWithBytes:bytes length:(NSUInteger)length encoding:NSUTF8StringEncoding];
  if (!dir) return -1;
  drop_result = -100;
  dispatch_async(dispatch_get_main_queue(), ^{
    drop_result = drop_files(view, dir);
    [NSApp postEvent:[NSEvent otherEventWithType:NSEventTypeApplicationDefined location:NSZeroPoint
        modifierFlags:0 timestamp:0 windowNumber:0 context:nil subtype:0 data1:0 data2:0] atStart:NO];
  });
  return 0;
}
int scoop_markdown_test_drop_result(void) { return drop_result; }

bool scoop_markdown_test_clipboard_image(void) {
  @autoreleasepool {
    NSBitmapImageRep *image = [[NSBitmapImageRep alloc]
        initWithBitmapDataPlanes:NULL pixelsWide:2 pixelsHigh:2 bitsPerSample:8
        samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace
        bytesPerRow:8 bitsPerPixel:32];
    if (!image) return false;
    memset(image.bitmapData, 255, 16);
    NSPasteboard *board = NSPasteboard.generalPasteboard;
    [board clearContents];
    return [board setData:image.TIFFRepresentation forType:NSPasteboardTypeTIFF];
  }
}


static IMP original_open_url;
static bool received_url;
static BOOL observe_open_url(id workspace, SEL selector, NSURL *address) {
  received_url = [address.absoluteString isEqualToString:@"https://example.org/guide?a=1#section"];
  return received_url;
}

void scoop_markdown_test_begin_web(void) {
  Method method = class_getInstanceMethod(NSWorkspace.class, @selector(openURL:));
  received_url = false;
  original_open_url = method_setImplementation(method, (IMP)observe_open_url);
}

bool scoop_markdown_test_end_web(void) {
  Method method = class_getInstanceMethod(NSWorkspace.class, @selector(openURL:));
  method_setImplementation(method, original_open_url);
  return received_url;
}
