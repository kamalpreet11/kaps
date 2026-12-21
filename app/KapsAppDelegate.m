#import "KapsAppDelegate.h"

#import "KapsHTTPS.h"
#import "KapsPower.h"
#import "KapsServices.h"
#ifdef KAPS_DEV
#import "KapsScreenshot.h"
#endif
#import "KapsShellController.h"
#include "config.h"
#include "redirect.h"
#include "tls.h"
#include "version.h"

/* The SpringBoard tweak posts this when Home is pressed while Kaps is in front. */
static void on_show_home(CFNotificationCenterRef center, void *observer, CFStringRef name, const void *object,
                         CFDictionaryRef info) {
  [(KapsAppDelegate *)observer showHome];
}

@implementation KapsAppDelegate

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options {
  power = [[KapsPower alloc] init];
  services = [[KapsCoreServices alloc] initWithRoot:@KAPS_CONFIG_DIR];
  shell = [[KapsShellController alloc] initWithPower:power services:services];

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
  if ([KapsHTTPS caBundlePath] == nil) NSLog(@"Kaps: the CA bundle is missing from the app");
  if (kaps_tls_ca_bundle_stale(KAPS_CA_BUNDLE_TIME, time(NULL))) {
    NSLog(@"Kaps: the CA bundle is over a year old; update CA_BUNDLE_DATE in the Makefile");
  }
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
  [services setInFront:YES locked:NO];
}

/* Locked, or leaving: every timer stops. */
- (void)applicationWillResignActive:(UIApplication *)application {
  [services setInFront:NO locked:YES];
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
  [services release];
  [power release];
  [super dealloc];
}

@end
