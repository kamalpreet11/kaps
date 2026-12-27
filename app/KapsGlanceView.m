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
#define CORNER 10

static UIColor *tile_colour(void) { return [UIColor colorWithRed:0.09f green:0.102f blue:0.133f alpha:1]; }
static UIColor *colour(kaps_rgb c) { return [UIColor colorWithRed:c.r / 255.0f green:c.g / 255.0f blue:c.b / 255.0f alpha:1]; }
static UIColor *quiet(void) { return [UIColor colorWithRed:0.604f green:0.627f blue:0.678f alpha:1]; }

/* A tile: a rounded rectangle in one colour, or shaded from a left colour to a
 * right one. It paints its own corners. Rounded by its layer instead, a tile
 * comes out with one edge half see-through on this iPod, and the screen shows
 * that edge as a stripe. */
@interface KapsGlanceTile : UIControl {
  UIColor *left, *right;
}
- (void)showLeft:(UIColor *)leftColour right:(UIColor *)rightColour;
@end

@implementation KapsGlanceTile

- (id)initWithFrame:(CGRect)frame {
  if ((self = [super initWithFrame:frame])) {
    self.opaque = NO;
    self.backgroundColor = [UIColor clearColor];
    self.contentMode = UIViewContentModeRedraw;
  }
  return self;
}

- (void)dealloc {
  [left release];
  [right release];
  [super dealloc];
}

- (void)showLeft:(UIColor *)leftColour right:(UIColor *)rightColour {
  [leftColour retain];
  [rightColour retain];
  [left release];
  [right release];
  left = leftColour;
  right = rightColour;
  [self setNeedsDisplay];
}

- (void)drawRect:(CGRect)rect {
  if (left == nil) return;
  CGContextRef c = UIGraphicsGetCurrentContext();
  [[UIBezierPath bezierPathWithRoundedRect:self.bounds cornerRadius:CORNER] addClip];
  if (right == nil || [left isEqual:right]) {
    [left setFill];
    CGContextFillRect(c, self.bounds);
    return;
  }
  CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
  CGGradientRef shade = CGGradientCreateWithColors(space, (CFArrayRef)[NSArray arrayWithObjects:(id)left.CGColor, (id)right.CGColor, nil], NULL);
  CGContextDrawLinearGradient(c, shade, CGPointZero, CGPointMake(self.bounds.size.width, 0), 0);
  CGGradientRelease(shade);
  CGColorSpaceRelease(space);
}

@end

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

- (KapsGlanceTile *)tileIn:(UIColor *)colour {
  KapsGlanceTile *tile = [[KapsGlanceTile alloc] initWithFrame:CGRectZero];
  [tile showLeft:colour right:nil];
  [content addSubview:tile];
  return tile; /* retained: the caller keeps it in an ivar */
}

- (id)initWithFrame:(CGRect)frame services:(KapsCoreServices *)services {
  if ((self = [super initWithFrame:frame])) {
    summon = [[services serviceWithId:@"summon"] retain];
    weather = [[services serviceWithId:@"weather"] retain];
    glance = [[services serviceWithId:@"glance"] retain];
    self.backgroundColor = [UIColor colorWithRed:0.043f green:0.051f blue:0.071f alpha:1];
    self.clipsToBounds = YES;
    content = [[UIView alloc] initWithFrame:self.bounds];
    [self addSubview:content];

    ownerTile = [self tileIn:tile_colour()];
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

    dialTile = [self tileIn:[UIColor blackColor]];
    dial = [[KapsSolarDialView alloc] initWithFrame:CGRectMake(0, 0, DIAL, DIAL)];
    [dialTile addSubview:dial];
    dialMessage = [self labelIn:dialTile font:[UIFont systemFontOfSize:15] colour:quiet()];
    dialMessage.textAlignment = UITextAlignmentCenter;
    dialMessage.numberOfLines = 2;

    for (int i = 0; i < KAPS_GLANCE_CLOCKS; i++) {
      KapsGlanceTile *tile = [self tileIn:tile_colour()];
      tile.tag = i;
      [tile addTarget:self action:@selector(clockTapped:) forControlEvents:UIControlEventTouchUpInside];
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
    [[UIDevice currentDevice] beginGeneratingDeviceOrientationNotifications];
    [center addObserver:self selector:@selector(turned) name:UIDeviceOrientationDidChangeNotification object:nil];
    [self turned];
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
  notify_register_dispatch("dev.kaps.city.turn", &token, dispatch_get_main_queue(), ^(int t) { [self turned]; });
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
  [smallPicture release];
  [smallSource release];
  [initialLabel release];
  [nameLabel release];
  [dateLabel release];
  [badgeLabel release];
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
  [content release];
  [super dealloc];
}

/* The iPod was turned: lay the page out for that way up. Lying flat keeps the last one. */
- (void)turned {
  int now = turn;
  switch ([UIDevice currentDevice].orientation) {
    case UIDeviceOrientationPortrait: now = 0; break;
    case UIDeviceOrientationLandscapeLeft: now = 1; break;   /* Home button on the right */
    case UIDeviceOrientationLandscapeRight: now = -1; break; /* Home button on the left */
    default: break;
  }
#ifdef KAPS_DEV
  { /* the City wallpaper's stand-in for turning the iPod turns this page too: `kaps-notify dev.kaps.city.turn 1` */
    static int token = -1;
    uint64_t asked = 0;
    if (token == -1) notify_register_check("dev.kaps.city.turn", &token);
    if (token != -1 && notify_get_state(token, &asked) == NOTIFY_STATUS_OK && asked > 0) now = asked == 3 ? 0 : (asked == 2 ? -1 : 1);
  }
#endif
  if (now == turn) return;
  turn = now;
  [self setNeedsLayout];
}

/* The owner's picture drawn once at the circle's size. Left to the screen, a
 * picture several times the circle's size comes out jagged, so it is halved
 * until it is near and then drawn with the best scaling. */
- (UIImage *)pictureAt:(CGFloat)side {
  UIImage *full = summon.picture;
  if (full == nil || side < 1) return nil;
  if (smallPicture != nil && smallSource == full && smallSide == side) return smallPicture;
  UIImage *image = full;
  CGFloat width = full.size.width, height = full.size.height;
  CGFloat fill = MAX(side / width, side / height); /* fills the circle, as aspect fill does */
  while (fill < 0.5f) {
    width = ceilf(width / 2);
    height = ceilf(height / 2);
    UIGraphicsBeginImageContextWithOptions(CGSizeMake(width, height), YES, 1);
    CGContextSetInterpolationQuality(UIGraphicsGetCurrentContext(), kCGInterpolationHigh);
    [image drawInRect:CGRectMake(0, 0, width, height)];
    image = UIGraphicsGetImageFromCurrentImageContext();
    UIGraphicsEndImageContext();
    fill = MAX(side / width, side / height);
  }
  UIGraphicsBeginImageContextWithOptions(CGSizeMake(side, side), YES, 0);
  CGContextSetInterpolationQuality(UIGraphicsGetCurrentContext(), kCGInterpolationHigh);
  [image drawInRect:CGRectMake((side - width * fill) / 2, (side - height * fill) / 2, width * fill, height * fill)];
  UIImage *small = UIGraphicsGetImageFromCurrentImageContext();
  UIGraphicsEndImageContext();
  [smallPicture release];
  smallPicture = [small retain];
  [smallSource release];
  smallSource = [full retain];
  smallSide = side;
  return smallPicture;
}

/* Upright: the owner's tile, the dial and the two clocks, top to bottom.
 * On its side: the dial on the left and the other three down the right. */
- (void)layoutSubviews {
  [super layoutSubviews];
  CGSize screen = self.bounds.size;
  BOOL sideways = turn != 0;
  content.transform = CGAffineTransformIdentity;
  content.bounds = sideways ? CGRectMake(0, 0, screen.height, screen.width) : CGRectMake(0, 0, screen.width, screen.height);
  content.center = CGPointMake(screen.width / 2, screen.height / 2);
  if (sideways) content.transform = CGAffineTransformMakeRotation(turn > 0 ? (CGFloat)M_PI_2 : (CGFloat)-M_PI_2);
  CGFloat width = content.bounds.size.width, height = content.bounds.size.height;

  CGRect clocks[KAPS_GLANCE_CLOCKS];
  if (sideways) {
    CGFloat left = MARGIN + DIAL_TILE + MARGIN, column = width - left - MARGIN;
    CGFloat row = floorf((height - 4 * MARGIN) / 3);
    dialTile.frame = CGRectMake(MARGIN, MARGIN, DIAL_TILE, height - 2 * MARGIN);
    ownerTile.frame = CGRectMake(left, MARGIN, column, row);
    clocks[0] = CGRectMake(left, MARGIN + row + MARGIN, column, row);
    CGFloat last = MARGIN + 2 * (row + MARGIN);
    clocks[1] = CGRectMake(left, last, column, height - MARGIN - last);
  } else {
    CGFloat inner = width - 2 * MARGIN;
    CGFloat ownerHeight = height < COMPACT_BELOW ? OWNER_TILE_COMPACT : OWNER_TILE;
    CGFloat clocksTop = MARGIN + ownerHeight + MARGIN + DIAL_TILE + MARGIN;
    CGFloat clockWidth = (inner - MARGIN) / 2;
    ownerTile.frame = CGRectMake(MARGIN, MARGIN, inner, ownerHeight);
    dialTile.frame = CGRectMake(MARGIN, MARGIN + ownerHeight + MARGIN, inner, DIAL_TILE);
    for (int i = 0; i < KAPS_GLANCE_CLOCKS; i++) {
      clocks[i] = CGRectMake(MARGIN + i * (clockWidth + MARGIN), clocksTop, clockWidth, height - clocksTop - MARGIN);
    }
  }

  /* The owner's tile: the picture, then the name, the badge and the line under it. */
  CGSize owner = ownerTile.bounds.size;
  CGFloat circle = sideways ? 56 : owner.height - 24;
  CGFloat pictureLeft = sideways ? 10 : 14;
  CGRect picture = CGRectMake(pictureLeft, roundf((owner.height - circle) / 2), circle, circle);
  pictureView.frame = picture;
  pictureView.image = [self pictureAt:circle];
  initialLabel.frame = picture;
  pictureView.layer.cornerRadius = circle / 2;
  initialLabel.layer.cornerRadius = circle / 2;
  CGFloat textLeft = pictureLeft + circle + (sideways ? 12 : 18);
  CGFloat textWidth = owner.width - textLeft - (sideways ? 10 : 12);
  /* Two lines, or three when the badge sits between the name and the line under it. */
  CGFloat textTop = roundf((owner.height - (hasBadge ? 72 : 46)) / 2);
  nameLabel.frame = CGRectMake(textLeft, textTop, textWidth, 26);
  /* The pill reaches BADGE_PAD past the text on each side, so its words start
   * on the same line down the tile as the name above and the time below. */
  if (hasBadge) {
    /* Its words get smaller, down to 10 points, until they fit with the pill's
     * padding on both sides: a long countdown in the narrow tile needs it. */
    CGFloat size = sideways ? 12 : 13, room = textWidth - BADGE_PAD;
    UIFont *font = [UIFont boldSystemFontOfSize:size];
    while (size > 10 && [badgeLabel.text sizeWithFont:font].width > room) {
      size -= 0.5f;
      font = [UIFont boldSystemFontOfSize:size];
    }
    badgeLabel.font = font;
    CGFloat words = MIN(ceilf([badgeLabel.text sizeWithFont:font].width), room);
    badgeLabel.frame = CGRectMake(textLeft - BADGE_PAD, textTop + 28, words + 2 * BADGE_PAD, 22);
  }
  dateLabel.frame = CGRectMake(textLeft, textTop + (hasBadge ? 52 : 26), textWidth, 20);

  dial.frame = CGRectMake(roundf((dialTile.bounds.size.width - DIAL) / 2), roundf((dialTile.bounds.size.height - DIAL) / 2), DIAL, DIAL);
  dialMessage.frame = CGRectInset(dialTile.bounds, 20, 0);

  for (int i = 0; i < KAPS_GLANCE_CLOCKS; i++) {
    clockTiles[i].frame = clocks[i];
    CGFloat clockWidth = clocks[i].size.width, clockHeight = clocks[i].size.height;
    CGFloat top = roundf((clockHeight - 70) / 2);
    cityLabels[i].frame = CGRectMake(12, top, clockWidth - 24, 16);
    CGFloat timeWidth = MIN([timeLabels[i].text sizeWithFont:timeLabels[i].font].width, clockWidth - 24);
    timeLabels[i].frame = CGRectMake(12, top + 16, timeWidth, 36);
    suffixLabels[i].frame = CGRectMake(12 + timeWidth + 4, top + 31, clockWidth - 28 - timeWidth, 16);
    detailLabels[i].frame = CGRectMake(12, top + 54, clockWidth - 24, 16);
    emptyLabels[i].frame = CGRectMake(8, 0, clockWidth - 16, clockHeight);
  }
  picker.frame = self.bounds; /* the city search stays upright */
}

#pragma mark What the tiles show

- (void)refreshOwner {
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
  [ownerTile showLeft:colour(look.left) right:colour(look.right)];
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

- (BOOL)busy {
  return picker != nil;
}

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
