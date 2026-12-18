#import <UIKit/UIKit.h>

/* Home: the wallpaper layer at the back, and the clock on top. */
@interface KapsHomeView : UIView {
  UIImageView *wallpaper;
  UILabel *timeLabel;
  UILabel *dateLabel;
  NSTimer *tickTimer;
  BOOL running;
}

/* Starts or stops the minute tick. Starting updates the clock at once. */
- (void)setClockRunning:(BOOL)running;

@end
