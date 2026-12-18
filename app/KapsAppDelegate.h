#import <UIKit/UIKit.h>

@class KapsPower, KapsShellController;

@interface KapsAppDelegate : NSObject <UIApplicationDelegate> {
  UIWindow *window;
  KapsPower *power;
  KapsShellController *shell;
}

- (void)showHome;

@end
