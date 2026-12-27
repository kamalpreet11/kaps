#import <UIKit/UIKit.h>

@class KapsCoreServices;
@class KapsSummonView;

/* The meeting screen: amber over every page while a meeting is on. It shows
 * the time with seconds, "In Meeting", and when the block ends, and keeps the
 * owner's picture in reach so someone can still summon them. The shell decides
 * when it shows (lib/kaps/meetings.c); this view ticks while it is on screen. */
@interface KapsMeetingView : UIView {
  UILabel *timeLabel;
  UILabel *titleLabel;
  UILabel *backLabel;
  UILabel *endLabel;
  KapsSummonView *summon;
  NSTimer *timer;
  long blockEnd;
}

- (id)initWithFrame:(CGRect)frame services:(KapsCoreServices *)services;

/* When the block of meetings ends, in seconds since the epoch. */
- (void)showBlockEnd:(long)blockEnd;

@end
