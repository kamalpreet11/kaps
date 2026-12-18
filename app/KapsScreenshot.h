#import <Foundation/Foundation.h>

/* Developer aid, built only with make DEV=1: when the dev.kaps.screenshot
 * notification arrives (sent by `make screenshot` through kaps-notify), saves
 * the screen as a PNG in /var/mobile/Library/Caches/kaps-screenshot.png, which
 * a computer can't read over USB. Any process can post the notification, so it
 * stays out of everyday builds. */
@interface KapsScreenshot : NSObject

+ (void)listen;

@end
