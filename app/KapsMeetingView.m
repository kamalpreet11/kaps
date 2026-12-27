#import "KapsMeetingView.h"

#import "KapsHomeView.h"
#import "KapsServices.h"
#import "KapsSummonView.h"

#include <time.h>

#include "clock.h"

#define SUMMON_HEIGHT 190

static UIColor *ink(void) { return [UIColor colorWithRed:0.255f green:0.141f blue:0.008f alpha:1]; }

@implementation KapsMeetingView

- (UILabel *)labelAt:(CGFloat)y height:(CGFloat)height font:(UIFont *)font {
  UILabel *label = [[UILabel alloc] initWithFrame:CGRectMake(12, y, self.bounds.size.width - 24, height)];
  label.font = font;
  label.textColor = ink();
  label.backgroundColor = [UIColor clearColor];
  label.textAlignment = UITextAlignmentCenter;
  label.adjustsFontSizeToFitWidth = YES;
  label.minimumFontSize = 14;
  [self addSubview:label];
  return label; /* retained: kept in an ivar */
}

- (id)initWithFrame:(CGRect)frame services:(KapsCoreServices *)services {
  if ((self = [super initWithFrame:frame])) {
    self.backgroundColor = [UIColor colorWithRed:0.937f green:0.624f blue:0.153f alpha:1];
    timeLabel = [self labelAt:52 height:50 font:[UIFont boldSystemFontOfSize:42]];
    titleLabel = [self labelAt:108 height:34 font:[UIFont boldSystemFontOfSize:27]];
    titleLabel.text = @"In Meeting";
    backLabel = [self labelAt:168 height:20 font:[UIFont systemFontOfSize:15]];
    backLabel.text = @"Back at";
    backLabel.textColor = [UIColor colorWithRed:0.388f green:0.22f blue:0.024f alpha:1];
    endLabel = [self labelAt:188 height:32 font:[UIFont boldSystemFontOfSize:25]];
    summon = [[KapsSummonView alloc] initWithFrame:CGRectMake(0, frame.size.height - SUMMON_HEIGHT, frame.size.width, SUMMON_HEIGHT)
                                           service:[services serviceWithId:@"summon"]
                                   onMeetingScreen:YES];
    [self addSubview:summon];
  }
  return self;
}

- (void)dealloc {
  [timer invalidate];
  [timeLabel release];
  [titleLabel release];
  [backLabel release];
  [endLabel release];
  [summon release];
  [super dealloc];
}

/* "1:18:42 PM", or "13:18:42" in 24 hour style. */
- (void)tick {
  time_t now = time(NULL);
  struct tm local;
  localtime_r(&now, &local);
  char text[16];
  BOOL use24 = KapsUses24HourClock();
  kaps_clock_time_text(&local, use24, text, sizeof text);
  NSArray *parts = [[NSString stringWithUTF8String:text] componentsSeparatedByString:@" "];
  NSString *suffix = [parts count] > 1 ? [@" " stringByAppendingString:[parts objectAtIndex:1]] : @"";
  timeLabel.text = [NSString stringWithFormat:@"%@:%02d%@", [parts objectAtIndex:0], local.tm_sec, suffix];

  time_t end = (time_t)blockEnd;
  localtime_r(&end, &local);
  kaps_clock_time_text(&local, use24, text, sizeof text);
  endLabel.text = [NSString stringWithUTF8String:text];
}

- (void)showBlockEnd:(long)end {
  blockEnd = end;
  [self tick];
}

/* The seconds tick only while the screen is up. */
- (void)didMoveToWindow {
  [super didMoveToWindow];
  [timer invalidate];
  timer = nil;
  if (self.window == nil) return;
  [self tick];
  timer = [NSTimer scheduledTimerWithTimeInterval:1 target:self selector:@selector(tick) userInfo:nil repeats:YES];
}

@end
