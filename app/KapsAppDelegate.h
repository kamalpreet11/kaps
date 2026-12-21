#import <UIKit/UIKit.h>

@class KapsCoreServices, KapsPower, KapsShellController;

@interface KapsAppDelegate : NSObject <UIApplicationDelegate> {
  UIWindow *window;
  KapsPower *power;
  KapsCoreServices *services;
  KapsShellController *shell;
}

- (void)showHome;

@end
