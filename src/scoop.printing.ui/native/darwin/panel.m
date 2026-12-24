#import <AppKit/AppKit.h>
#import <PDFKit/PDFKit.h>
#include <stdint.h>

typedef int32_t (*PrintCallback)(void *, int32_t);

@interface ScoopPrintSheet : NSObject
@property(nonatomic, strong) PDFDocument *document;
@property(nonatomic, strong) NSPrintOperation *operation;
@property(nonatomic, weak) NSWindow *owner;
@property(nonatomic, weak) NSWindow *sheet;
@property(nonatomic) PrintCallback notify;
@property(nonatomic) void *context;
@end

@implementation ScoopPrintSheet
- (void)didRun:(NSPrintOperation *)operation
       success:(BOOL)success
   contextInfo:(void *)unused {
  (void)unused;
  PrintCallback callback = self.notify;
  self.notify = NULL;
  if (!callback) return;
  NSString *disposition = operation.printInfo.jobDisposition;
  int32_t result = 5; // AppKit's false also includes driver errors.
  if ([disposition isEqualToString:NSPrintCancelJob]) result = 4;
  else if (success) {
    if ([disposition isEqualToString:NSPrintSaveJob]) result = 2;
    else if ([disposition isEqualToString:NSPrintPreviewJob]) result = 3;
    else result = 1;
  }
  callback(self.context, result);
}
@end

static NSPrintOperation *printPDF(PDFDocument *document, NSPrintInfo *info) {
  if (!document.pageCount || document.isLocked || !document.allowsPrinting)
    return nil;
  return [document printOperationForPrintInfo:info
                                 scalingMode:kPDFPrintPageScaleDownToFit
                                  autoRotate:YES];
}

void *scoop_print_panel_begin(void *parent, const void *bytes, int64_t count,
                              const char *name, PrintCallback callback, void *context) {
  @autoreleasepool {
    NSWindow *window = (__bridge NSWindow *)parent;
    if (![NSThread isMainThread] || !window.isVisible || window.attachedSheet ||
        !bytes || count <= 0 || !callback) return NULL;
    @try {
      ScoopPrintSheet *sheet = [ScoopPrintSheet new];
      NSData *data = [NSData dataWithBytes:bytes length:(NSUInteger)count];
      sheet.document = [[PDFDocument alloc] initWithData:data];
      NSPrintInfo *info = [NSPrintInfo.sharedPrintInfo copy];
      info.jobDisposition = NSPrintSpoolJob;
      [info.dictionary removeObjectForKey:NSPrintJobSavingURL];
      info.dictionary[NSPrintAllPages] = @YES;
      [info.dictionary removeObjectForKey:NSPrintFirstPage];
      [info.dictionary removeObjectForKey:NSPrintLastPage];
      sheet.operation = printPDF(sheet.document, info);
      if (!sheet.operation) return NULL;
      sheet.operation.jobTitle = [NSString stringWithUTF8String:name];
      sheet.operation.showsPrintPanel = YES;
      sheet.owner = window;
      sheet.notify = callback;
      sheet.context = context;
      [sheet.operation runOperationModalForWindow:window
                                         delegate:sheet
                                   didRunSelector:@selector(didRun:success:contextInfo:)
                                      contextInfo:NULL];
      sheet.sheet = window.attachedSheet;
      return (__bridge_retained void *)sheet;
    } @catch (NSException *exception) {
      (void)exception;
      return NULL;
    }
  }
}

void scoop_print_panel_cancel(void *pointer) {
  ScoopPrintSheet *session = (__bridge ScoopPrintSheet *)pointer;
  NSWindow *sheet = session.sheet;
  NSWindow *owner = session.owner;
  if (session.notify && sheet && owner.attachedSheet == sheet)
    [owner endSheet:sheet returnCode:NSModalResponseCancel];
}

void scoop_print_panel_release(void *pointer) {
  (void)CFBridgingRelease(pointer);
}
