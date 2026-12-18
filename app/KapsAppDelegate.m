#import "KapsAppDelegate.h"

#import "KapsPower.h"
#ifdef KAPS_DEV
#import "KapsScreenshot.h"
#endif
#import "KapsShellController.h"
#include "redirect.h"
#include "version.h"

/* The SpringBoard tweak posts this when Home is pressed while Kaps is in front. */
static void on_show_home(CFNotificationCenterRef center, void *observer, CFStringRef name, const void *object,
                         CFDictionaryRef info) {
  [(KapsAppDelegate *)observer showHome];
}

@implementation KapsAppDelegate

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options {
  power = [[KapsPower alloc] init];
  shell = [[KapsShellController alloc] initWithPower:power];

  window = [[UIWindow alloc] initWithFrame:[[UIScreen mainScreen] bounds]];
  window.backgroundColor = [UIColor blackColor];
  window.rootViewController = shell;
  [window makeKeyAndVisible];

  CFNotificationCenterAddObserver(CFNotificationCenterGetDarwinNotifyCenter(), self, on_show_home,
                                  CFSTR(KAPS_NOTIFY_SHOW_HOME), NULL,
                                  CFNotificationSuspensionBehaviorDeliverImmediately);
#ifdef KAPS_DEV
  [KapsScreenshot listen];
#endif
  NSLog(@"Kaps %s started", kaps_version_string());
  return YES;
}

- (void)showHome {
  [shell showHome];
}

/* Unlocked, or back in front: the clock is right at once and the timers run. */
- (void)applicationDidBecomeActive:(UIApplication *)application {
  /* Tells the tweak Kaps is open again, which ends Exit to iOS. */
  CFNotificationCenterPostNotification(CFNotificationCenterGetDarwinNotifyCenter(), CFSTR(KAPS_NOTIFY_KAPS_OPENED),
                                       NULL, NULL, true);
  power.locked = NO;
  [shell setClockRunning:YES];
}

/* Locked, or leaving: every timer stops. */
- (void)applicationWillResignActive:(UIApplication *)application {
  [shell setClockRunning:NO];
  power.locked = YES;
}

- (void)applicationWillTerminate:(UIApplication *)application {
  [power restoreSystemBrightness];
}

- (void)dealloc {
  CFNotificationCenterRemoveEveryObserver(CFNotificationCenterGetDarwinNotifyCenter(), self);
  [window release];
  [shell release];
  [power release];
  [super dealloc];
}

@end
