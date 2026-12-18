#import <Foundation/Foundation.h>

/* Developer aid: when the dev.kaps.screenshot notification arrives (sent by
 * `make screenshot` through kaps-notify), saves the screen as a PNG in
 * /var/mobile/Media/kaps-screenshot.png. */
@interface KapsScreenshot : NSObject

+ (void)listen;

@end
