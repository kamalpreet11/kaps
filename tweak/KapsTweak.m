/* KapsTweak: MobileSubstrate loads it into SpringBoard only (see KapsTweak.plist).
 *
 * It opens Kaps after boot, after unlock, and when Home is pressed, following
 * the rule in lib/kaps/redirect.h. When Home is pressed while Kaps is already in
 * front, it keeps Kaps open and tells it to show its Home page. System > Settings >
 * Exit to iOS turns all of this off until Kaps is opened again, or the next reboot or respring.
 *
 * Hooks use the Objective-C runtime directly. If a method is missing, the hook is
 * skipped and SpringBoard keeps its stock behaviour. Method names come from
 * SpringBoard on iOS 4.2.1. */
#import <Foundation/Foundation.h>
#import <UIKit/UIKit.h>
#include <objc/runtime.h>

#include "redirect.h"

/* The SpringBoard methods the tweak calls. They exist only inside SpringBoard. */
@interface NSObject (KapsSpringBoard)
+ (id)sharedInstance;
- (id)applicationWithDisplayIdentifier:(NSString *)identifier;
- (void)activateApplicationAnimated:(id)application;
- (void)activateApplicationFromSwitcher:(id)application;
- (id)_accessibilityFrontMostApplication;
- (NSString *)displayIdentifier;
- (BOOL)isLocked;
@end

static int exit_to_ios = 0;

static id kaps_application(void) {
  id controller = [objc_getClass("SBApplicationController") sharedInstance];
  return [controller applicationWithDisplayIdentifier:@KAPS_BUNDLE_ID];
}

static id front_application(void) { return [[UIApplication sharedApplication] _accessibilityFrontMostApplication]; }

static kaps_redirect_state current_state(void) {
  id front = front_application();
  kaps_redirect_state state;
  state.kaps_installed = kaps_application() != nil;
  state.kaps_in_front = front != nil && [[front displayIdentifier] isEqualToString:@KAPS_BUNDLE_ID];
  state.exit_to_ios = exit_to_ios;
  return state;
}

static void open_kaps(void) {
  id kaps = kaps_application();
  if (kaps == nil) return;
  id ui = [objc_getClass("SBUIController") sharedInstance];
  if (front_application() != nil) {
    [ui activateApplicationFromSwitcher:kaps];
  } else {
    [ui activateApplicationAnimated:kaps];
  }
}

static void show_kaps_home(void) {
  CFNotificationCenterPostNotification(CFNotificationCenterGetDarwinNotifyCenter(), CFSTR(KAPS_NOTIFY_SHOW_HOME), NULL,
                                       NULL, true);
}

/* Runs the rule for boot and unlock, a moment later so SpringBoard settles first. */
/* Whole milliseconds: the armv6 SDK has no helper for double-to-int64 conversion. */
static void open_kaps_soon(kaps_event event, int64_t milliseconds) {
  dispatch_after(dispatch_time(DISPATCH_TIME_NOW, milliseconds * (int64_t)NSEC_PER_MSEC), dispatch_get_main_queue(), ^{
    if ([[UIApplication sharedApplication] isLocked]) return;
    if (kaps_redirect(event, current_state()) == KAPS_ACTION_OPEN_KAPS) open_kaps();
  });
}

/* -[SpringBoard applicationDidFinishLaunching:] */
static void (*orig_did_finish_launching)(id, SEL, id);
static void kaps_did_finish_launching(id self, SEL cmd, id application) {
  orig_did_finish_launching(self, cmd, application);
  open_kaps_soon(KAPS_EVENT_BOOT_FINISHED, 1000);
}

/* -[SBAwayController _unlockWithSound:isAutoUnlock:] */
static void (*orig_unlock)(id, SEL, BOOL, BOOL);
static void kaps_unlock(id self, SEL cmd, BOOL sound, BOOL autoUnlock) {
  orig_unlock(self, cmd, sound, autoUnlock);
  open_kaps_soon(KAPS_EVENT_UNLOCKED, 500);
}

/* -[SBUIController clickedMenuButton]: a single Home click. */
static BOOL (*orig_clicked_menu_button)(id, SEL);
static BOOL kaps_clicked_menu_button(id self, SEL cmd) {
  if ([[UIApplication sharedApplication] isLocked]) return orig_clicked_menu_button(self, cmd);
  switch (kaps_redirect(KAPS_EVENT_HOME_PRESSED, current_state())) {
    case KAPS_ACTION_OPEN_KAPS:
      open_kaps();
      return YES;
    case KAPS_ACTION_SHOW_KAPS_HOME:
      show_kaps_home();
      return YES;
    case KAPS_ACTION_NONE:
      break;
  }
  return orig_clicked_menu_button(self, cmd);
}

static void on_exit_to_ios(CFNotificationCenterRef center, void *observer, CFStringRef name, const void *object,
                           CFDictionaryRef info) {
  exit_to_ios = kaps_exit_to_ios_after(exit_to_ios, KAPS_SIGNAL_EXIT_TO_IOS);
  NSLog(@"KapsTweak: Exit to iOS, Home goes to iOS until Kaps opens again");
}

static void on_kaps_opened(CFNotificationCenterRef center, void *observer, CFStringRef name, const void *object,
                           CFDictionaryRef info) {
  if (exit_to_ios) NSLog(@"KapsTweak: Kaps opened, Home goes to Kaps again");
  exit_to_ios = kaps_exit_to_ios_after(exit_to_ios, KAPS_SIGNAL_KAPS_OPENED);
}

#ifdef KAPS_DEV
/* Developer builds: `kaps-notify dev.kaps.open` over SSH brings Kaps to the front,
 * so a new build can be tried without touching the iPod (make reload). */
static void on_dev_open(CFNotificationCenterRef center, void *observer, CFStringRef name, const void *object,
                        CFDictionaryRef info) {
  open_kaps();
}
#endif

static void hook(const char *class_name, SEL selector, IMP replacement, IMP *original) {
  Class cls = objc_getClass(class_name);
  Method method = cls ? class_getInstanceMethod(cls, selector) : NULL;
  if (method == NULL) {
    NSLog(@"KapsTweak: -[%s %s] not found, leaving it alone", class_name, sel_getName(selector));
    return;
  }
  *original = method_setImplementation(method, replacement);
}

__attribute__((constructor)) static void kaps_tweak_init(void) {
  NSAutoreleasePool *pool = [[NSAutoreleasePool alloc] init];
  hook("SpringBoard", @selector(applicationDidFinishLaunching:), (IMP)kaps_did_finish_launching,
       (IMP *)&orig_did_finish_launching);
  hook("SBAwayController", @selector(_unlockWithSound:isAutoUnlock:), (IMP)kaps_unlock, (IMP *)&orig_unlock);
  hook("SBUIController", @selector(clickedMenuButton), (IMP)kaps_clicked_menu_button,
       (IMP *)&orig_clicked_menu_button);
  CFNotificationCenterAddObserver(CFNotificationCenterGetDarwinNotifyCenter(), NULL, on_exit_to_ios,
                                  CFSTR(KAPS_NOTIFY_EXIT_TO_IOS), NULL,
                                  CFNotificationSuspensionBehaviorDeliverImmediately);
  CFNotificationCenterAddObserver(CFNotificationCenterGetDarwinNotifyCenter(), NULL, on_kaps_opened,
                                  CFSTR(KAPS_NOTIFY_KAPS_OPENED), NULL,
                                  CFNotificationSuspensionBehaviorDeliverImmediately);
#ifdef KAPS_DEV
  CFNotificationCenterAddObserver(CFNotificationCenterGetDarwinNotifyCenter(), NULL, on_dev_open, CFSTR("dev.kaps.open"), NULL,
                                  CFNotificationSuspensionBehaviorDeliverImmediately);
#endif
  NSLog(@"KapsTweak loaded");
  [pool release];
}
