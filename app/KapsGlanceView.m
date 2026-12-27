#import "KapsGlanceView.h"

#import <QuartzCore/QuartzCore.h>

#import "KapsCityPicker.h"
#import "KapsHomeView.h"
#import "KapsServices.h"
#import "KapsSolarDialView.h"
#import "KapsSummonService.h"
#import "KapsWeatherService.h"

#include <time.h>
#ifdef KAPS_DEV
#include <notify.h>
#endif

#include "clock.h"
#include "meetings.h"
#include "world_clock.h"

#define MARGIN 8
#define DIAL_TILE 244
#define DIAL 236
#define OWNER_TILE 100
#define OWNER_TILE_COMPACT 84 /* under the summon banner the page is 32 points shorter */
#define COMPACT_BELOW 470
#define BADGE_PAD 8 /* the badge's pill, either side of its words */

static UIColor *tile_colour(void) { return [UIColor colorWithRed:0.09f green:0.102f blue:0.133f alpha:1]; }
static UIColor *colour(kaps_rgb c) { return [UIColor colorWithRed:c.r / 255.0f green:c.g / 255.0f blue:c.b / 255.0f alpha:1]; }
static UIColor *quiet(void) { return [UIColor colorWithRed:0.604f green:0.627f blue:0.678f alpha:1]; }

@interface KapsGlanceView ()
- (void)refresh;
- (void)tick;
@end

@implementation KapsGlanceView

- (UILabel *)labelIn:(UIView *)parent font:(UIFont *)font colour:(UIColor *)colour {
  UILabel *label = [[UILabel alloc] initWithFrame:CGRectZero];
  label.font = font;
  label.textColor = colour;
  label.backgroundColor = [UIColor clearColor];
  label.adjustsFontSizeToFitWidth = YES;
  label.minimumFontSize = 10;
  [parent addSubview:label];
  return label; /* retained: the caller keeps it in an ivar */
}

- (void)roundTile:(UIView *)tile {
  tile.layer.cornerRadius = 10;
  tile.layer.masksToBounds = YES;
  [self addSubview:tile];
}

- (id)initWithFrame:(CGRect)frame services:(KapsCoreServices *)services {
  if ((self = [super initWithFrame:frame])) {
    summon = [[services serviceWithId:@"summon"] retain];
    weather = [[services serviceWithId:@"weather"] retain];
    glance = [[services serviceWithId:@"glance"] retain];
    self.backgroundColor = [UIColor colorWithRed:0.043f green:0.051f blue:0.071f alpha:1];
    self.clipsToBounds = YES;

    ownerTile = [[UIView alloc] initWithFrame:CGRectZero];
    ownerTile.backgroundColor = tile_colour();
    [self roundTile:ownerTile];
    ownerGradient = [[CAGradientLayer layer] retain];
    ownerGradient.startPoint = CGPointMake(0, 0.5f);
    ownerGradient.endPoint = CGPointMake(1, 0.5f);
    [ownerTile.layer insertSublayer:ownerGradient atIndex:0];
    initialLabel = [self labelIn:ownerTile font:[UIFont boldSystemFontOfSize:34] colour:[UIColor colorWithRed:0.9f green:0.945f blue:0.984f alpha:1]];
    initialLabel.textAlignment = UITextAlignmentCenter;
    initialLabel.backgroundColor = [UIColor colorWithRed:0.149f green:0.255f blue:0.373f alpha:1];
    pictureView = [[UIImageView alloc] initWithFrame:CGRectZero];
    pictureView.contentMode = UIViewContentModeScaleAspectFill;
    [ownerTile addSubview:pictureView];
    for (UIView *view in [NSArray arrayWithObjects:initialLabel, pictureView, nil]) {
      view.layer.masksToBounds = YES;
      view.layer.borderWidth = 2;
      view.layer.borderColor = [UIColor colorWithRed:0.937f green:0.624f blue:0.153f alpha:1].CGColor;
    }
    nameLabel = [self labelIn:ownerTile font:[UIFont boldSystemFontOfSize:20] colour:[UIColor whiteColor]];
    dateLabel = [self labelIn:ownerTile font:[UIFont systemFontOfSize:14] colour:quiet()];
    badgeLabel = [self labelIn:ownerTile font:[UIFont boldSystemFontOfSize:13] colour:[UIColor blackColor]];
    badgeLabel.textAlignment = UITextAlignmentCenter;
    badgeLabel.layer.cornerRadius = 11;
    badgeLabel.layer.masksToBounds = YES;

    dialTile = [[UIView alloc] initWithFrame:CGRectZero];
    dialTile.backgroundColor = [UIColor blackColor];
    [self roundTile:dialTile];
    dial = [[KapsSolarDialView alloc] initWithFrame:CGRectMake(0, 0, DIAL, DIAL)];
    [dialTile addSubview:dial];
    dialMessage = [self labelIn:dialTile font:[UIFont systemFontOfSize:15] colour:quiet()];
    dialMessage.textAlignment = UITextAlignmentCenter;
    dialMessage.numberOfLines = 2;

    for (int i = 0; i < KAPS_GLANCE_CLOCKS; i++) {
      UIControl *tile = [[UIControl alloc] initWithFrame:CGRectZero];
      tile.backgroundColor = tile_colour();
      tile.tag = i;
      [tile addTarget:self action:@selector(clockTapped:) forControlEvents:UIControlEventTouchUpInside];
      [self roundTile:tile];
      clockTiles[i] = tile;
      cityLabels[i] = [self labelIn:tile font:[UIFont systemFontOfSize:13] colour:quiet()];
      timeLabels[i] = [self labelIn:tile font:[UIFont boldSystemFontOfSize:30] colour:[UIColor whiteColor]];
      suffixLabels[i] = [self labelIn:tile font:[UIFont systemFontOfSize:13] colour:quiet()];
      detailLabels[i] = [self labelIn:tile font:[UIFont systemFontOfSize:13] colour:quiet()];
      emptyLabels[i] = [self labelIn:tile font:[UIFont systemFontOfSize:13] colour:quiet()];
      emptyLabels[i].textAlignment = UITextAlignmentCenter;
      emptyLabels[i].numberOfLines = 2;
      emptyLabels[i].text = @"Tap to choose\na city";
    }

    NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
    for (id service in [NSArray arrayWithObjects:summon, weather, glance, nil]) {
      [center addObserver:self selector:@selector(refresh) name:KapsServiceDidChangeNotification object:service];
    }
    [center addObserver:self selector:@selector(tick) name:UIApplicationSignificantTimeChangeNotification object:nil];
    [center addObserver:self selector:@selector(tick) name:NSCurrentLocaleDidChangeNotification object:nil];
    [center addObserver:self selector:@selector(tick) name:UIApplicationDidBecomeActiveNotification object:nil];
    [self refresh];
#ifdef KAPS_DEV
    [self listenForDeveloper];
#endif
  }
  return self;
}

#ifdef KAPS_DEV
/* Developer builds: `kaps-notify dev.kaps.clock <n>` opens clock n's city
 * search, looks a city up and takes the first match, standing in for the taps. */
- (void)listenForDeveloper {
  int token;
  notify_register_dispatch("dev.kaps.clock", &token, dispatch_get_main_queue(), ^(int t) {
    uint64_t n = 0;
    notify_get_state(t, &n);
    if (self.window == nil || n >= KAPS_GLANCE_CLOCKS || picker != nil) return;
    [self clockTapped:clockTiles[n]];
    [picker developerSearch:n == 0 ? @"Delhi" : @"London"];
  });
}
#endif

- (void)dealloc {
  [[NSNotificationCenter defaultCenter] removeObserver:self];
  [tickTimer invalidate];
  [summon release];
  [weather release];
  [glance release];
  [ownerTile release];
  [pictureView release];
  [initialLabel release];
  [nameLabel release];
  [dateLabel release];
  [badgeLabel release];
  [ownerGradient release];
  [dialTile release];
  [dial release];
  [dialMessage release];
  for (int i = 0; i < KAPS_GLANCE_CLOCKS; i++) {
    [clockTiles[i] release];
    [cityLabels[i] release];
    [timeLabels[i] release];
    [suffixLabels[i] release];
    [detailLabels[i] release];
    [emptyLabels[i] release];
  }
  [picker release];
  [super dealloc];
}

- (void)layoutSubviews {
  [super layoutSubviews];
  CGFloat width = self.bounds.size.width - 2 * MARGIN;
  CGFloat ownerHeight = self.bounds.size.height < COMPACT_BELOW ? OWNER_TILE_COMPACT : OWNER_TILE;
  CGFloat clocksTop = MARGIN + ownerHeight + MARGIN + DIAL_TILE + MARGIN;
  CGFloat clocksHeight = self.bounds.size.height - clocksTop - MARGIN;

  ownerTile.frame = CGRectMake(MARGIN, MARGIN, width, ownerHeight);
  CGFloat circle = ownerHeight - 24;
  CGRect picture = CGRectMake(14, 12, circle, circle);
  pictureView.frame = picture;
  initialLabel.frame = picture;
  pictureView.layer.cornerRadius = circle / 2;
  initialLabel.layer.cornerRadius = circle / 2;
  [CATransaction begin];
  [CATransaction setDisableActions:YES];
  ownerGradient.frame = ownerTile.bounds;
  [CATransaction commit];
  CGFloat textLeft = 14 + circle + 18;
  CGFloat textWidth = width - textLeft - 12;
  /* Two lines, or three when the badge sits between the name and the line under it. */
  CGFloat textTop = roundf((ownerHeight - (hasBadge ? 72 : 46)) / 2);
  nameLabel.frame = CGRectMake(textLeft, textTop, textWidth, 26);
  /* The pill reaches BADGE_PAD past the text on each side, so its words start
   * on the same line down the tile as the name above and the time below. */
  CGFloat badgeWidth = MIN([badgeLabel.text sizeWithFont:badgeLabel.font].width, textWidth - BADGE_PAD) + 2 * BADGE_PAD;
  badgeLabel.frame = CGRectMake(textLeft - BADGE_PAD, textTop + 28, badgeWidth, 22);
  dateLabel.frame = CGRectMake(textLeft, textTop + (hasBadge ? 52 : 26), textWidth, 20);

  dialTile.frame = CGRectMake(MARGIN, MARGIN + ownerHeight + MARGIN, width, DIAL_TILE);
  dial.frame = CGRectMake(roundf((width - DIAL) / 2), (DIAL_TILE - DIAL) / 2, DIAL, DIAL);
  dialMessage.frame = CGRectMake(20, 0, width - 40, DIAL_TILE);

  CGFloat clockWidth = (width - MARGIN) / 2;
  for (int i = 0; i < KAPS_GLANCE_CLOCKS; i++) {
    clockTiles[i].frame = CGRectMake(MARGIN + i * (clockWidth + MARGIN), clocksTop, clockWidth, clocksHeight);
    CGFloat top = roundf((clocksHeight - 70) / 2);
    cityLabels[i].frame = CGRectMake(12, top, clockWidth - 24, 16);
    CGFloat timeWidth = MIN([timeLabels[i].text sizeWithFont:timeLabels[i].font].width, clockWidth - 24);
    timeLabels[i].frame = CGRectMake(12, top + 16, timeWidth, 36);
    suffixLabels[i].frame = CGRectMake(12 + timeWidth + 4, top + 31, clockWidth - 28 - timeWidth, 16);
    detailLabels[i].frame = CGRectMake(12, top + 54, clockWidth - 24, 16);
    emptyLabels[i].frame = CGRectMake(8, 0, clockWidth - 16, clocksHeight);
  }
  picker.frame = self.bounds;
}

#pragma mark What the tiles show

- (void)refreshOwner {
  pictureView.image = summon.picture;
  pictureView.hidden = summon.picture == nil;
  initialLabel.text = summon.initial;
  nameLabel.text = summon.owner;

  /* With a meeting ahead: the badge and its start time. Without: today's date. */
  long now = (long)time(NULL);
  const kaps_meetings *meetings = glance.meetings;
  const kaps_meeting *next = kaps_meetings_next(meetings, now);
  char text[64];
  hasBadge = next != NULL;
  badgeLabel.hidden = !hasBadge;
  if (next) {
    kaps_meetings_countdown(next->start - now, text, sizeof text);
    badgeLabel.text = [NSString stringWithFormat:@"Next meeting in %s", text];
    kaps_meetings_at_text(next->start, now, (long)[[NSTimeZone localTimeZone] secondsFromGMT], KapsUses24HourClock(), text, sizeof text);
    dateLabel.text = kaps_meetings_stale(meetings, now) ? [NSString stringWithFormat:@"%s · not updated", text]
                                                         : [NSString stringWithUTF8String:text];
  } else {
    time_t t = (time_t)now;
    struct tm local;
    localtime_r(&t, &local);
    kaps_clock_date_text(&local, text, sizeof text);
    dateLabel.text = [NSString stringWithUTF8String:text];
  }

  /* The tile's colours for the time left (lib/kaps/meetings.c). */
  kaps_tile_look look;
  kaps_meetings_tile_look(next ? next->start - now : -1, &look);
  [CATransaction begin];
  [CATransaction setDisableActions:YES];
  ownerGradient.colors = [NSArray arrayWithObjects:(id)colour(look.left).CGColor, (id)colour(look.right).CGColor, nil];
  [CATransaction commit];
  nameLabel.textColor = colour(look.text);
  dateLabel.textColor = colour(look.quiet);
  badgeLabel.backgroundColor = colour(look.badge);
  badgeLabel.textColor = colour(look.badge_text);
  pictureView.layer.borderColor = initialLabel.layer.borderColor = colour(look.ring).CGColor;
  [self setNeedsLayout];
}

- (void)refreshDial {
  const kaps_forecast *forecast = weather.forecast;
  if (forecast == NULL) {
    dial.hidden = YES;
    dialMessage.hidden = NO;
    dialMessage.text = weather.city ? @"Waiting for the weather" : @"Set a city in\nSettings → Weather";
    return;
  }
  long now = (long)time(NULL);
  /* Today's row: the day the city's clock is in now, or the first if the forecast is old. */
  const kaps_om_day *today = forecast->day_count ? &forecast->days[0] : NULL;
  for (size_t i = 0; i < forecast->day_count; i++) {
    if (now >= forecast->days[i].time && now < forecast->days[i].time + 86400) today = &forecast->days[i];
  }
  dial.hidden = NO;
  dialMessage.hidden = YES;
  [dial showSunrise:today ? today->sunrise : 0
             sunset:today ? today->sunset : 0
              phase:today ? today->moon_phase : kaps_om_missing()
          utcOffset:forecast->utc_offset
               city:weather.city
                now:now];
}

- (void)refreshClocks {
  long now = (long)time(NULL);
  long local = (long)[[NSTimeZone localTimeZone] secondsFromGMT];
  BOOL use24 = KapsUses24HourClock();
  for (int i = 0; i < KAPS_GLANCE_CLOCKS; i++) {
    NSString *city = [glance cityAt:i];
    BOOL set = city != nil;
    emptyLabels[i].hidden = set;
    cityLabels[i].hidden = timeLabels[i].hidden = suffixLabels[i].hidden = detailLabels[i].hidden = !set;
    if (!set) continue;
    cityLabels[i].text = city;
    if (![glance hasOffsetAt:i]) {
      timeLabels[i].text = @"--:--";
      suffixLabels[i].text = nil;
      detailLabels[i].text = @"Finding its time…";
      continue;
    }
    long offset = [glance offsetAt:i];
    char text[32];
    kaps_world_clock_time(now, offset, use24, text, sizeof text);
    NSArray *parts = [[NSString stringWithUTF8String:text] componentsSeparatedByString:@" "];
    timeLabels[i].text = [parts objectAtIndex:0];
    suffixLabels[i].text = [parts count] > 1 ? [parts objectAtIndex:1] : nil;
    kaps_world_clock_difference(offset, local, text, sizeof text);
    detailLabels[i].text = [NSString stringWithFormat:@"%s, %s", kaps_world_clock_day(now, offset, local), text];
  }
  [self setNeedsLayout]; /* the suffix sits after the time, whose width just changed */
}

- (void)refresh {
  [self refreshOwner];
  [self refreshDial];
  [self refreshClocks];
}

#pragma mark The minute tick

- (void)tick {
  [tickTimer invalidate];
  tickTimer = nil;
  if (self.window == nil) return;
  [self refresh];
  NSTimeInterval delay = kaps_clock_delay_to_next_minute([[NSDate date] timeIntervalSince1970]) + 0.05;
  tickTimer = [NSTimer scheduledTimerWithTimeInterval:delay target:self selector:@selector(tick) userInfo:nil repeats:NO];
}

/* The page ticks only while it is on screen. */
- (void)didMoveToWindow {
  [super didMoveToWindow];
  [self tick];
}

#pragma mark Choosing a city

- (void)closePicker {
  [picker removeFromSuperview];
  [picker release];
  picker = nil;
}

- (void)clockTapped:(UIControl *)tile {
  if (picker != nil) return;
  NSUInteger index = (NSUInteger)tile.tag;
  picker = [[KapsCityPicker alloc] initWithFrame:self.bounds
                                           title:[NSString stringWithFormat:@"World clock %lu", (unsigned long)index + 1]
                                         weather:weather
                                      completion:^(NSDictionary *place) {
                                        if (place) [glance choosePlace:place forClockAt:index];
                                        [self closePicker];
                                      }];
  [self addSubview:picker];
}

/* Leaving the page drops a search that was open. */
- (void)willMoveToSuperview:(UIView *)next {
  [super willMoveToSuperview:next];
  if (next == nil) [self closePicker];
}

@end
