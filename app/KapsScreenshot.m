#import "KapsScreenshot.h"

#ifdef KAPS_DEV

#import <UIKit/UIKit.h>
#include <dlfcn.h>

#define SCREENSHOT_NOTIFICATION "dev.kaps.screenshot"
#define SCREENSHOT_PATH @"/var/mobile/Library/Caches/kaps-screenshot.png"

static void on_screenshot(CFNotificationCenterRef center, void *observer, CFStringRef name, const void *object,
                          CFDictionaryRef info) {
  /* UIGetScreenImage is private to iOS 3 and 4, so it is looked up at runtime. */
  CGImageRef (*get_screen_image)(void) = (CGImageRef (*)(void))dlsym(RTLD_DEFAULT, "UIGetScreenImage");
  if (get_screen_image == NULL) {
    NSLog(@"Kaps: screenshot unavailable on this iOS");
    return;
  }
  CGImageRef screen = get_screen_image();
  NSData *png = UIImagePNGRepresentation([UIImage imageWithCGImage:screen]);
  CGImageRelease(screen);
  [png writeToFile:SCREENSHOT_PATH atomically:YES];
  NSLog(@"Kaps: saved a screenshot to %@", SCREENSHOT_PATH);
}

@implementation KapsScreenshot

+ (void)listen {
  CFNotificationCenterAddObserver(CFNotificationCenterGetDarwinNotifyCenter(), NULL, on_screenshot,
                                  CFSTR(SCREENSHOT_NOTIFICATION), NULL,
                                  CFNotificationSuspensionBehaviorDeliverImmediately);
}

@end

#endif
