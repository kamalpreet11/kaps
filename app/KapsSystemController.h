#import <UIKit/UIKit.h>

@class KapsPower;

/* The System page (swipe down from Home): Apps, Gallery, Wallpapers, Settings
 * and Power. Its view is a navigation stack; showList returns to the list. */
@interface KapsSystemController : NSObject {
  UINavigationController *navigation;
}

- (id)initWithPower:(KapsPower *)power;
- (UIView *)view;
- (void)showList;
- (void)willAppear;

@end
