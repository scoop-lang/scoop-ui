#import "../../../native/darwin/notification.h"

@interface SNAuthorizationProbe : NSObject
@property(nonatomic) UNAuthorizationOptions options;
@end

@implementation SNAuthorizationProbe
- (void)requestAuthorizationWithOptions:(UNAuthorizationOptions)options
                      completionHandler:(void (^)(BOOL, NSError *))completion {
  self.options = options;
}
@end

bool scoop_test_notification_requests_badge(void) {
  SNAuthorizationProbe *probe = [SNAuthorizationProbe new];
  SNMac *owner = [SNMac new];
  owner.center = (UNUserNotificationCenter *)probe;
  scoop_notification_settings((__bridge void *)owner, 1, 1);
  return probe.options ==
         (UNAuthorizationOptionAlert | UNAuthorizationOptionSound |
          UNAuthorizationOptionBadge);
}
