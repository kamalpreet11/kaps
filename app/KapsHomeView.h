#import <UIKit/UIKit.h>

#import "KapsWallpapers.h"

@class KapsCoreServices;

/* Whether the iPod's region and 24-Hour Time setting ask for a 24-hour clock. */
BOOL KapsUses24HourClock(void);

/* Home: the chosen wallpaper at the back (KapsWallpapers), and the clock on top. */
@interface KapsHomeView : UIView {
  KapsCoreServices *services;
  UIView<KapsWallpaperView> *wallpaper;
  UILabel *timeLabel;
  UILabel *dateLabel;
  NSTimer *tickTimer;
  BOOL running;
}

- (id)initWithFrame:(CGRect)frame services:(KapsCoreServices *)services;

/* Starts or stops the minute tick and the wallpaper. Starting updates the clock at once. */
- (void)setClockRunning:(BOOL)running;

@end
