#include "../dialogs.h"
#import "window.h"
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <errno.h>
#include <string.h>

@interface SWFileDialog : NSObject <NSOpenSavePanelDelegate>
@property(nonatomic, strong) SWApplication *application;
@property(nonatomic, strong) SWWindow *owner;
@property(nonatomic, strong) NSSavePanel *panel;
@property(nonatomic, strong) NSMutableArray<UTType *> *types;
@property(nonatomic, strong) NSMutableArray<NSString *> *extensions;
@property(nonatomic, copy) NSString *suggestedName;
@property(nonatomic, strong) NSMutableArray<NSData *> *paths;
@property(nonatomic, strong) NSData *domain;
@property(nonatomic) int kind, outcome;
@property(nonatomic) int64_t error;
@property(nonatomic) BOOL started, cancelled, running, failed;
@end
@implementation SWFileDialog
- (NSString *)choiceTitle:(NSUInteger)index {
  NSString *ext = self.extensions[index];
  NSString *title = self.types[index].localizedDescription;
  if (!title.length || self.types[index].dynamic)
    title = ext.uppercaseString;
  NSString *suffix = [NSString stringWithFormat:@"(.%@)", ext];
  if ([title.lowercaseString hasSuffix:suffix.lowercaseString])
    return title;
  return [NSString stringWithFormat:@"%@ %@", title, suffix];
}

// Change the visible name before the panel performs its overwrite check.
// Only replace a suffix offered by the picker, preserving names like a.b.v2.
- (void)selectExtension:(NSUInteger)index {
  if (index >= self.extensions.count)
    return;
  NSString *name = self.panel.nameFieldStringValue;
  if (!name.length)
    return;
  NSString *suffix = name.pathExtension;
  for (NSString *ext in self.extensions) {
    if ([suffix caseInsensitiveCompare:ext] == NSOrderedSame) {
      if ([ext isEqualToString:self.extensions[index]])
        return;
      name = name.stringByDeletingPathExtension;
      break;
    }
  }
  self.panel.nameFieldStringValue =
      [name stringByAppendingPathExtension:self.extensions[index]];
}

- (NSString *)panel:(id)sender displayNameForType:(UTType *)type {
  NSUInteger index = [self.types indexOfObject:type];
  return index == NSNotFound ? nil : [self choiceTitle:index];
}

- (void)panel:(id)sender didSelectType:(UTType *)type {
  if (type)
    [self selectExtension:[self.types indexOfObject:type]];
}

- (void)chooseFormat:(NSPopUpButton *)sender {
  NSUInteger index = (NSUInteger)sender.indexOfSelectedItem;
  if (index < self.types.count) {
    self.panel.allowedContentTypes = @[ self.types[index] ];
    [self selectExtension:index];
  }
}

- (void)prepareSaveFormats {
  if (self.kind != 2 || self.types.count < 2)
    return;
  self.panel.canSelectHiddenExtension = NO;
  self.panel.extensionHidden = NO;
#if __MAC_OS_X_VERSION_MAX_ALLOWED >= 150000
  if (@available(macOS 15.0, *)) {
    self.panel.delegate = self;
    self.panel.currentContentType = self.types.firstObject;
    self.panel.showsContentTypes = YES;
    return;
  }
#endif
  // Older AppKit releases have no built-in content type picker.
  NSPopUpButton *picker = [[NSPopUpButton alloc]
      initWithFrame:NSMakeRect(0, 0, 300, 28) pullsDown:NO];
  for (NSUInteger i = 0; i < self.types.count; ++i)
    [picker addItemWithTitle:[self choiceTitle:i]];
  picker.target = self;
  picker.action = @selector(chooseFormat:);
  self.panel.allowedContentTypes = @[ self.types.firstObject ];
  self.panel.accessoryView = picker;
}
@end

static void fail(SWFileDialog *session, int64_t code, NSString *domain) {
  session.error = code;
  session.domain = [domain dataUsingEncoding:NSUTF8StringEncoding];
  session.outcome = 3;
}

static void finish(SWFileDialog *session, NSModalResponse response) {
  [session.panel orderOut:nil];
  if (session.failed) {
    session.outcome = 3;
  } else if (session.cancelled || response == NSModalResponseCancel) {
    session.outcome = 2;
  } else if (response != NSModalResponseOK) {
    fail(session, response, @"AppKit");
  } else {
    NSArray<NSURL *> *urls =
        session.kind == 2 ? (session.panel.URL ? @[ session.panel.URL ] : @[])
                          : ((NSOpenPanel *)session.panel).URLs;
    session.paths = [NSMutableArray new];
    for (NSURL *url in urls) {
      const char *path = url.isFileURL ? url.fileSystemRepresentation : NULL;
      if (!path) {
        fail(session, -1, nil);
        break;
      }
      [session.paths addObject:[NSData dataWithBytes:path length:strlen(path)]];
    }
    if (!session.outcome) {
      if (!session.paths.count)
        fail(session, 1, @"AppKit");
      else
        session.outcome = 1;
    }
  }
  sw_modal_resume_ending(session.application);
  sw_wake(session.application);
}

SWResult scoop_window_file_create(void *application, void *owner,
                                  int32_t kind) {
  @try {
    SWFileDialog *session = [SWFileDialog new];
    session.application = (__bridge SWApplication *)application;
    session.owner = (__bridge SWWindow *)owner;
    session.kind = kind;
    session.types = [NSMutableArray new];
    session.extensions = [NSMutableArray new];
    session.panel =
        kind == 2 ? [NSSavePanel savePanel] : [NSOpenPanel openPanel];
    if (!session.panel)
      return (SWResult){NULL, -2};
    if (kind != 2) {
      NSOpenPanel *panel = (NSOpenPanel *)session.panel;
      panel.canChooseFiles = kind != 3;
      panel.canChooseDirectories = kind == 3;
      panel.allowsMultipleSelection = kind == 1;
    }
    return (SWResult){(__bridge_retained void *)session, 0};
  } @catch (NSException *exception) {
    return (SWResult){NULL, 1};
  }
}

int64_t scoop_window_file_option(void *pointer, int32_t field,
                                 const uint8_t *data, int64_t length) {
  SWFileDialog *session = (__bridge SWFileDialog *)pointer;
  @try {
    if (field == 0 || field == 3) {
      NSString *text = [[NSString alloc] initWithBytes:data
                                                length:(NSUInteger)length
                                              encoding:NSUTF8StringEncoding];
      if (!text)
        return -1;
      if (!field)
        session.panel.title = text;
      else {
        UTType *type = [UTType typeWithFilenameExtension:text
                                        conformingToType:UTTypeData];
        if (!type)
          return -1;
        [session.types addObject:type];
        [session.extensions addObject:text];
        session.panel.allowedContentTypes = session.types;
        session.panel.allowsOtherFileTypes = NO;
      }
    } else if (field == 1) {
      NSMutableData *terminated =
          [NSMutableData dataWithBytes:data length:(NSUInteger)length];
      [terminated increaseLengthBy:1];
      NSURL *url = [NSURL fileURLWithFileSystemRepresentation:terminated.bytes
                                                  isDirectory:YES
                                                relativeToURL:nil];
      if (!url)
        return -1;
      session.panel.directoryURL = url;
    } else if (field == 2) {
      NSString *name = [[NSFileManager defaultManager]
          stringWithFileSystemRepresentation:(const char *)data
                                      length:(NSUInteger)length];
      if (!name)
        return -1;
      session.suggestedName = name;
    } else
      return -4;
    return 0;
  } @catch (NSException *exception) {
    return 1;
  }
}

void scoop_window_file_start(void *pointer) {
  SWFileDialog *session = (__bridge SWFileDialog *)pointer;
  if (session.outcome)
    return;
  session.started = YES;
  @try {
    [session prepareSaveFormats];
    // AppKit otherwise treats a dynamic type's suffix as part of the stem
    // and appends it twice when the panel opens.
    if (session.suggestedName)
      session.panel.nameFieldStringValue = session.suggestedName;
    if (session.owner) {
      if (session.owner.window.attachedSheet) {
        fail(session, -5, nil);
        sw_wake(session.application);
        return;
      }
      [session.panel beginSheetModalForWindow:session.owner.window
                            completionHandler:^(NSModalResponse response) {
                              finish(session, response);
                            }];
    } else {
      session.running = YES;
      NSModalResponse response;
      @try {
        response = [session.panel runModal];
      } @finally {
        session.running = NO;
      }
      finish(session, response);
    }
  } @catch (NSException *exception) {
    if (session.panel.sheetParent) {
      session.failed = YES;
      session.error = 1;
      session.domain = [exception.name dataUsingEncoding:NSUTF8StringEncoding];
      [session.panel.sheetParent endSheet:session.panel
                               returnCode:NSModalResponseAbort];
    } else {
      [session.panel orderOut:nil];
      fail(session, 1, exception.name);
      sw_modal_resume_ending(session.application);
    }
    sw_wake(session.application);
  }
}

int32_t scoop_window_file_cancel(void *pointer) {
  SWFileDialog *session = (__bridge SWFileDialog *)pointer;
  if (session.outcome || session.cancelled || session.failed)
    return 0;
  session.cancelled = YES;
  if (!session.started)
    session.outcome = 2;
  else
    [session.panel cancel:nil];
  sw_wake(session.application);
  return 1;
}

SWFileResult scoop_window_file_result(void *pointer) {
  SWFileDialog *session = (__bridge SWFileDialog *)pointer;
  return (SWFileResult){session.outcome, session.error,
                        (int64_t)session.paths.count, session.domain.bytes,
                        (int64_t)session.domain.length};
}
SWFilePath scoop_window_file_path(void *pointer, int64_t index) {
  NSData *path = ((__bridge SWFileDialog *)pointer).paths[(NSUInteger)index];
  return (SWFilePath){path.bytes, (int64_t)path.length};
}
void scoop_window_file_release(void *pointer) {
  (void)CFBridgingRelease(pointer);
}
