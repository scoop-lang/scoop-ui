#import <UIKit/UIKit.h>
#include <math.h>
#include <stdint.h>

typedef int32_t (*PrintCallback)(void *, int32_t);

// The UIKit print controller is shared across all the application's scenes.
@interface ScoopPrintPopover : NSObject <UIPrintInteractionControllerDelegate>
@property(nonatomic, weak) UIViewController *parent;
@property(nonatomic, strong) NSData *item;
@property(nonatomic) PrintCallback notify;
@property(nonatomic) void *context;
@property(nonatomic) int64_t serial;
@property(nonatomic) BOOL started;
@property(nonatomic) BOOL closing;
@end

static ScoopPrintPopover *active;
static int64_t nextSerial;

@implementation ScoopPrintPopover
- (UIViewController *)printInteractionControllerParentViewController:
    (UIPrintInteractionController *)controller {
    (void)controller;
    return self.parent;
}

- (void)printInteractionControllerWillStartJob:(UIPrintInteractionController *)controller {
    (void)controller;
    self.started = YES;
}

- (void)finish:(int32_t)result {
    if (self != active) return;
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    UIPrintInteractionController *controller = UIPrintInteractionController.sharedPrintController;
    if (controller.delegate == self) {
        controller.delegate = nil;
        if (!controller.printingItem || controller.printingItem == self.item) {
            controller.printingItem = nil;
            controller.printInfo = nil;
        }
    }
    PrintCallback notify = self.notify;
    void *context = self.context;
    self.notify = NULL;
    active = nil;
    if (notify) notify(context, result);
}

- (void)close:(NSNotification *)notification {
    if (self != active) return;
    if (!self.closing) {
        self.closing = YES;
        UIPrintInteractionController *controller = UIPrintInteractionController.sharedPrintController;
        // UIKit may consume and clear printingItem while the panel is still onscreen.
        if (controller.delegate == self &&
            (!controller.printingItem || controller.printingItem == self.item))
            [controller dismissAnimated:NO];
    }
    // UIKit can enter the job delegate while preparing the preview. Let its asynchronous
    // completion distinguish a cancelled panel from a real job before retiring the lease.
    if ([notification.name isEqualToString:UIApplicationWillTerminateNotification]) {
        [self finish:5];
    } else {
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
            [self finish:5]; // No acknowledgement. Never claim cancellation or retry.
        });
    }
}
@end

int64_t scoop_ios_print_present(void *owner, void *content, const void *bytes, int64_t count,
                                const char *name, int32_t hasAnchor,
                                double x, double y, double width, double height,
                                PrintCallback notify, void *context) {
    @autoreleasepool {
        if (!NSThread.isMainThread || !UIPrintInteractionController.isPrintingAvailable) return 0;
        if (active) return -1;
        UIWindow *window = (__bridge UIWindow *)owner;
        UIView *view = (__bridge UIView *)content;
        UIViewController *parent = window.rootViewController;
        if (!parent || !window.windowScene || view.window != window || window.hidden || window.alpha <= 0 ||
            window.windowScene.activationState != UISceneActivationStateForegroundActive ||
            parent.presentedViewController || CGRectIsEmpty(view.bounds)) return 0;
        UIPrintInteractionController *controller = UIPrintInteractionController.sharedPrintController;
        if (controller.delegate || controller.printingItem || controller.printingItems ||
            controller.printFormatter || controller.printPageRenderer) return -1;
        if (!bytes || count <= 0 || !notify) return 0;
        BOOL tablet = view.traitCollection.userInterfaceIdiom == UIUserInterfaceIdiomPad;
        CGRect anchor = CGRectMake(CGRectGetMidX(view.bounds), CGRectGetMidY(view.bounds), 1, 1);
        if (tablet && hasAnchor) {
            if (!isfinite(x) || !isfinite(y) || !isfinite(width) || !isfinite(height) ||
                width <= 0 || height <= 0) return -2;
            anchor = CGRectIntersection(CGRectMake(x, y, width, height), view.bounds);
            if (CGRectIsEmpty(anchor)) return -2;
        }
        NSData *item = [NSData dataWithBytes:bytes length:(NSUInteger)count];
        if (![UIPrintInteractionController canPrintData:item]) return -3;
        ScoopPrintPopover *panel = [ScoopPrintPopover new];
        panel.item = item;
        panel.parent = parent;
        panel.context = context;
        panel.notify = notify;
        if (nextSerial == INT64_MAX) nextSerial = 0;
        panel.serial = ++nextSerial;
        active = panel;
        @try {
            UIPrintInfo *info = UIPrintInfo.printInfo;
            info.jobName = [NSString stringWithUTF8String:name];
            controller.printInfo = info;
            controller.printingItem = item;
            controller.delegate = panel;
            NSNotificationCenter *center = NSNotificationCenter.defaultCenter;
            [center addObserver:panel selector:@selector(close:)
                           name:UISceneDidDisconnectNotification object:window.windowScene];
            [center addObserver:panel selector:@selector(close:)
                           name:UIApplicationWillTerminateNotification object:nil];
            UIPrintInteractionCompletionHandler done =
                ^(UIPrintInteractionController *sender, BOOL completed, NSError *error) {
                    (void)sender;
                    [panel finish:error ? (panel.started ? 5 : 0) : completed ? 1 : 4];
                };
            BOOL shown = tablet
                ? [controller presentFromRect:anchor inView:view animated:YES completionHandler:done]
                : [controller presentAnimated:YES completionHandler:done];
            if (shown) return panel.serial;
        } @catch (NSException *exception) {
            (void)exception;
        }
        // A synchronous completion may already have consumed the OneShot callback.
        if (panel != active) return panel.serial;
        panel.notify = NULL;
        [panel finish:0];
        return 0;
    }
}

void scoop_ios_print_cancel(int64_t serial) {
    if (NSThread.isMainThread && active.serial == serial) [active close:nil];
}
