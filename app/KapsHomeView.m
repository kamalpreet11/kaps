#import "KapsHomeView.h"

#include <time.h>

#include "clock.h"

static UILabel *clock_label(CGRect frame, UIFont *font) {
  UILabel *label = [[[UILabel alloc] initWithFrame:frame] autorelease];
  label.font = font;
  label.textColor = [UIColor whiteColor];
  label.backgroundColor = [UIColor clearColor];
  label.textAlignment = UITextAlignmentCenter;
  label.shadowColor = [UIColor colorWithWhite:0 alpha:0.5f];
  label.shadowOffset = CGSizeMake(0, 1);
  label.adjustsFontSizeToFitWidth = YES;
  label.autoresizingMask = UIViewAutoresizingFlexibleWidth;
  return label;
}

/* Whether the iPod's region and 24-Hour Time setting ask for a 24-hour clock. */
static BOOL uses_24_hour_clock(void) {
  NSString *format = [NSDateFormatter dateFormatFromTemplate:@"j" options:0 locale:[NSLocale currentLocale]];
  return [format rangeOfString:@"a"].location == NSNotFound;
}

@interface KapsHomeView ()
- (void)tick;
@end

@implementation KapsHomeView

- (id)initWithFrame:(CGRect)frame {
  if ((self = [super initWithFrame:frame])) {
    self.backgroundColor = [UIColor blackColor];
    wallpaper = [[UIImageView alloc] initWithFrame:self.bounds];
    wallpaper.image = [UIImage imageNamed:@"Wallpaper.png"];
    wallpaper.contentMode = UIViewContentModeScaleAspectFill;
    wallpaper.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    [self addSubview:wallpaper];

    CGFloat width = self.bounds.size.width;
    timeLabel = [clock_label(CGRectMake(10, 120, width - 20, 80), [UIFont boldSystemFontOfSize:64]) retain];
    dateLabel = [clock_label(CGRectMake(10, 200, width - 20, 30), [UIFont systemFontOfSize:20]) retain];
    [self addSubview:timeLabel];
    [self addSubview:dateLabel];

    NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
    [center addObserver:self selector:@selector(tick) name:UIApplicationSignificantTimeChangeNotification object:nil];
    [center addObserver:self selector:@selector(tick) name:NSCurrentLocaleDidChangeNotification object:nil];
  }
  return self;
}

- (void)dealloc {
  [[NSNotificationCenter defaultCenter] removeObserver:self];
  [tickTimer invalidate];
  [wallpaper release];
  [timeLabel release];
  [dateLabel release];
  [super dealloc];
}

- (void)setClockRunning:(BOOL)value {
  running = value;
  [tickTimer invalidate];
  tickTimer = nil;
  if (running) [self tick];
}

/* Shows the time, then waits until just after the next minute starts. */
- (void)tick {
  time_t now = time(NULL);
  struct tm local;
  localtime_r(&now, &local);
  char text[64];
  kaps_clock_time_text(&local, uses_24_hour_clock(), text, sizeof text);
  timeLabel.text = [NSString stringWithUTF8String:text];
  kaps_clock_date_text(&local, text, sizeof text);
  dateLabel.text = [NSString stringWithUTF8String:text];

  [tickTimer invalidate];
  tickTimer = nil;
  if (running) {
    NSTimeInterval delay = kaps_clock_delay_to_next_minute([[NSDate date] timeIntervalSince1970]) + 0.05;
    tickTimer = [NSTimer scheduledTimerWithTimeInterval:delay
                                                 target:self
                                               selector:@selector(tick)
                                               userInfo:nil
                                                repeats:NO];
  }
}

@end
