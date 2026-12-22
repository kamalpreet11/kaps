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

BOOL KapsUses24HourClock(void) {
  NSString *format = [NSDateFormatter dateFormatFromTemplate:@"j" options:0 locale:[NSLocale currentLocale]];
  return [format rangeOfString:@"a"].location == NSNotFound;
}

@interface KapsHomeView ()
- (void)tick;
- (void)showWallpaper;
@end

@implementation KapsHomeView

- (id)initWithFrame:(CGRect)frame services:(KapsCoreServices *)coreServices {
  if ((self = [super initWithFrame:frame])) {
    services = [coreServices retain];
    self.backgroundColor = [UIColor blackColor];
    [self showWallpaper];

    CGFloat width = self.bounds.size.width;
    timeLabel = [clock_label(CGRectMake(10, 120, width - 20, 80), [UIFont boldSystemFontOfSize:64]) retain];
    dateLabel = [clock_label(CGRectMake(10, 200, width - 20, 30), [UIFont systemFontOfSize:20]) retain];
    [self addSubview:timeLabel];
    [self addSubview:dateLabel];
    timeLabel.hidden = dateLabel.hidden = [KapsWallpapers currentDrawsClock];

    NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
    [center addObserver:self selector:@selector(tick) name:UIApplicationSignificantTimeChangeNotification object:nil];
    [center addObserver:self selector:@selector(tick) name:NSCurrentLocaleDidChangeNotification object:nil];
    [center addObserver:self selector:@selector(showWallpaper) name:KapsWallpaperDidChangeNotification object:nil];
  }
  return self;
}

- (void)dealloc {
  [[NSNotificationCenter defaultCenter] removeObserver:self];
  [tickTimer invalidate];
  [wallpaper release];
  [services release];
  [timeLabel release];
  [dateLabel release];
  [super dealloc];
}

/* Puts the chosen wallpaper at the back, in place of the old one. */
- (void)showWallpaper {
  UIView<KapsWallpaperView> *next = [KapsWallpapers viewForId:[KapsWallpapers currentId]
                                                        frame:self.bounds
                                                     services:services];
  next.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
  [self insertSubview:next atIndex:0];
  [wallpaper setRunning:NO];
  [wallpaper removeFromSuperview];
  [wallpaper release];
  wallpaper = [next retain];
  [wallpaper setRunning:running];
  /* A wallpaper that shows the time itself takes the clock's place. */
  timeLabel.hidden = dateLabel.hidden = [KapsWallpapers currentDrawsClock];
}

- (void)setClockRunning:(BOOL)value {
  running = value;
  [wallpaper setRunning:running];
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
  kaps_clock_time_text(&local, KapsUses24HourClock(), text, sizeof text);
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
