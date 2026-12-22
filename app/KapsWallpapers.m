#import "KapsWallpapers.h"

#import "KapsCityWallpaper.h"
#import "KapsHomeView.h"
#import "KapsServices.h"
#import "KapsWeatherService.h"

#include <time.h>

#include "clock.h"
#include "forecast_text.h"
#include "wallpapers.h"

NSString *const KapsWallpaperDidChangeNotification = @"KapsWallpaperDidChange";
NSString *const KapsWallpaperSettingsDidChangeNotification = @"KapsWallpaperSettingsDidChange";

static NSString *const chosen_key = @"wallpaper";

static UIImageView *still_image(CGRect frame) {
  UIImageView *image = [[[UIImageView alloc] initWithFrame:frame] autorelease];
  image.image = [UIImage imageNamed:@"Wallpaper.png"];
  image.contentMode = UIViewContentModeScaleAspectFill;
  image.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
  return image;
}

/* Still: today's image. */
@interface KapsStillWallpaper : UIView <KapsWallpaperView>
@end

@implementation KapsStillWallpaper

- (id)initWithFrame:(CGRect)frame {
  if ((self = [super initWithFrame:frame])) {
    self.clipsToBounds = YES;
    [self addSubview:still_image(self.bounds)];
  }
  return self;
}

- (void)setRunning:(BOOL)running {
}

@end

/* Weather (text): the weather service's data as plain lines below the clock,
 * over a darkened Still image. The first real weather design replaces it. */
@interface KapsWeatherTextWallpaper : UIView <KapsWallpaperView> {
  KapsWeatherService *weather;
  UILabel *label;
  NSTimer *tick;
  BOOL running;
}
- (id)initWithFrame:(CGRect)frame weather:(KapsWeatherService *)weather;
- (void)update;
@end

@implementation KapsWeatherTextWallpaper

- (id)initWithFrame:(CGRect)frame weather:(KapsWeatherService *)aWeather {
  if ((self = [super initWithFrame:frame])) {
    weather = [aWeather retain];
    self.clipsToBounds = YES;
    [self addSubview:still_image(self.bounds)];
    UIView *shade = [[[UIView alloc] initWithFrame:self.bounds] autorelease];
    shade.backgroundColor = [UIColor colorWithWhite:0 alpha:0.45f];
    shade.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    [self addSubview:shade];

    /* Below Home's clock and date, which end at y = 230. */
    label = [[UILabel alloc] initWithFrame:CGRectMake(20, 240, frame.size.width - 40, frame.size.height - 250)];
    label.numberOfLines = 0;
    label.font = [UIFont systemFontOfSize:15];
    label.textColor = [UIColor whiteColor];
    label.backgroundColor = [UIColor clearColor];
    label.shadowColor = [UIColor colorWithWhite:0 alpha:0.6f];
    label.shadowOffset = CGSizeMake(0, 1);
    label.autoresizingMask = UIViewAutoresizingFlexibleWidth;
    [self addSubview:label];

    [[NSNotificationCenter defaultCenter] addObserver:self
                                             selector:@selector(update)
                                                 name:KapsServiceDidChangeNotification
                                               object:weather];
    [self update];
  }
  return self;
}

- (void)dealloc {
  [[NSNotificationCenter defaultCenter] removeObserver:self];
  [tick invalidate];
  [weather release];
  [label release];
  [super dealloc];
}

/* The city's clock moves, so the lines are redrawn each minute while running. */
- (void)setRunning:(BOOL)value {
  running = value;
  [tick invalidate];
  tick = nil;
  if (running) [self update];
}

- (void)update {
  long now = (long)time(NULL);
  kaps_buf text;
  kaps_buf_init(&text);
  kaps_forecast_text_input in = {[weather.city UTF8String], weather.forecast, weather.fetched, weather.units,
                                 KapsUses24HourClock()};
  kaps_forecast_text(&in, now, &text);
  NSString *lines = [NSString stringWithUTF8String:kaps_buf_cstr(&text)];
  kaps_buf_free(&text);
  label.text = lines;
  CGRect frame = label.frame;
  frame.size = [lines sizeWithFont:label.font constrainedToSize:CGSizeMake(frame.size.width, self.bounds.size.height - 250)];
  label.frame = frame;

  [tick invalidate];
  tick = nil;
  if (running) {
    NSTimeInterval delay = kaps_clock_delay_to_next_minute([[NSDate date] timeIntervalSince1970]) + 0.05;
    tick = [NSTimer scheduledTimerWithTimeInterval:delay target:self selector:@selector(update) userInfo:nil repeats:NO];
  }
}

@end

@implementation KapsWallpapers

+ (NSString *)currentId {
  NSString *saved = [[NSUserDefaults standardUserDefaults] stringForKey:chosen_key];
  return [NSString stringWithUTF8String:kaps_wallpaper_lookup([saved UTF8String])->id];
}

+ (void)setCurrentId:(NSString *)wallpaperId {
  NSString *known = [NSString stringWithUTF8String:kaps_wallpaper_lookup([wallpaperId UTF8String])->id];
  if ([known isEqualToString:[self currentId]]) return;
  NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
  [defaults setObject:known forKey:chosen_key];
  [defaults synchronize];
  [[NSNotificationCenter defaultCenter] postNotificationName:KapsWallpaperDidChangeNotification object:nil];
}

+ (BOOL)currentDrawsClock {
  return kaps_wallpaper_lookup([[self currentId] UTF8String])->draws_clock != 0;
}

/* Each choice is saved under "wallpaper.<id>.<key>". */
static NSString *choice_key(NSString *wallpaperId, NSString *key) {
  return [NSString stringWithFormat:@"wallpaper.%@.%@", wallpaperId, key];
}

+ (NSString *)choiceFor:(NSString *)key ofWallpaper:(NSString *)wallpaperId {
  const kaps_wallpaper_info *info = kaps_wallpaper_lookup([wallpaperId UTF8String]);
  const kaps_wallpaper_setting *setting = kaps_wallpaper_setting_lookup(info, [key UTF8String]);
  if (setting == NULL) return nil;
  NSString *saved = [[NSUserDefaults standardUserDefaults] stringForKey:choice_key(wallpaperId, key)];
  return [NSString stringWithUTF8String:kaps_wallpaper_option_lookup(setting, [saved UTF8String])->id];
}

+ (void)setChoice:(NSString *)optionId for:(NSString *)key ofWallpaper:(NSString *)wallpaperId {
  NSString *before = [self choiceFor:key ofWallpaper:wallpaperId];
  if (before == nil || [before isEqualToString:optionId]) return;
  NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
  [defaults setObject:optionId forKey:choice_key(wallpaperId, key)];
  [defaults synchronize];
  [[NSNotificationCenter defaultCenter] postNotificationName:KapsWallpaperSettingsDidChangeNotification object:wallpaperId];
}

+ (UIView<KapsWallpaperView> *)viewForId:(NSString *)wallpaperId
                                   frame:(CGRect)frame
                                services:(KapsCoreServices *)services {
  const kaps_wallpaper_info *info = kaps_wallpaper_lookup([wallpaperId UTF8String]);
  if (strcmp(info->id, "weather-text") == 0) {
    KapsWeatherService *weather = [services serviceWithId:@"weather"];
    if (weather != nil) return [[[KapsWeatherTextWallpaper alloc] initWithFrame:frame weather:weather] autorelease];
  }
  if (strcmp(info->id, "city") == 0) {
    UIView<KapsWallpaperView> *city = [[[KapsCityWallpaperView alloc] initWithFrame:frame
                                                                           weather:[services serviceWithId:@"weather"]] autorelease];
    if (city != nil) return city; /* nil when OpenGL or its pictures can't be had: Still stands in */
  }
  return [[[KapsStillWallpaper alloc] initWithFrame:frame] autorelease];
}

@end

@implementation KapsWallpapersController

- (id)init {
  if ((self = [super initWithStyle:UITableViewStyleGrouped])) {
    self.title = @"Wallpapers";
  }
  return self;
}

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
  return kaps_wallpaper_count();
}

/* A wallpaper's page may have changed which one is current. */
- (void)viewWillAppear:(BOOL)animated {
  [super viewWillAppear:animated];
  [self.tableView reloadData];
}

- (NSString *)tableView:(UITableView *)tableView titleForFooterInSection:(NSInteger)section {
  return @"Shows behind the clock on Home. A wallpaper with an arrow has settings of its own.";
}

- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)indexPath {
  UITableViewCell *cell = [[[UITableViewCell alloc] initWithStyle:UITableViewCellStyleValue1 reuseIdentifier:nil] autorelease];
  const kaps_wallpaper_info *info = kaps_wallpaper_at(indexPath.row);
  cell.textLabel.text = [NSString stringWithUTF8String:info->title];
  BOOL current = [[KapsWallpapers currentId] isEqualToString:[NSString stringWithUTF8String:info->id]];
  if (kaps_wallpaper_setting_count(info) > 0) {
    cell.detailTextLabel.text = current ? @"Current" : nil;
    cell.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
  } else {
    cell.accessoryType = current ? UITableViewCellAccessoryCheckmark : UITableViewCellAccessoryNone;
  }
  return cell;
}

- (void)tableView:(UITableView *)tableView didSelectRowAtIndexPath:(NSIndexPath *)indexPath {
  [tableView deselectRowAtIndexPath:indexPath animated:YES];
  const kaps_wallpaper_info *info = kaps_wallpaper_at(indexPath.row);
  NSString *chosen = [NSString stringWithUTF8String:info->id];
  if (kaps_wallpaper_setting_count(info) > 0) {
    [self.navigationController pushViewController:[[[KapsWallpaperPageController alloc] initWithWallpaperId:chosen] autorelease]
                                         animated:YES];
    return;
  }
  [KapsWallpapers setCurrentId:chosen];
  [tableView reloadData];
}

@end

@implementation KapsWallpaperPageController

- (id)initWithWallpaperId:(NSString *)anId {
  if ((self = [super initWithStyle:UITableViewStyleGrouped])) {
    wallpaperId = [anId copy];
    self.title = [NSString stringWithUTF8String:kaps_wallpaper_lookup([wallpaperId UTF8String])->title];
  }
  return self;
}

- (void)dealloc {
  [wallpaperId release];
  [super dealloc];
}

- (const kaps_wallpaper_info *)info {
  return kaps_wallpaper_lookup([wallpaperId UTF8String]);
}

/* The first section chooses the wallpaper; each setting then has a section of its choices. */
- (NSInteger)numberOfSectionsInTableView:(UITableView *)tableView {
  return 1 + kaps_wallpaper_setting_count([self info]);
}

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
  return section == 0 ? 1 : kaps_wallpaper_option_count(kaps_wallpaper_setting_at([self info], section - 1));
}

- (NSString *)tableView:(UITableView *)tableView titleForHeaderInSection:(NSInteger)section {
  return section == 0 ? nil : [NSString stringWithUTF8String:kaps_wallpaper_setting_at([self info], section - 1)->title];
}

- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)indexPath {
  UITableViewCell *cell = [[[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil] autorelease];
  BOOL ticked;
  if (indexPath.section == 0) {
    cell.textLabel.text = @"Use as wallpaper";
    ticked = [[KapsWallpapers currentId] isEqualToString:wallpaperId];
  } else {
    const kaps_wallpaper_setting *setting = kaps_wallpaper_setting_at([self info], indexPath.section - 1);
    const kaps_wallpaper_option *option = kaps_wallpaper_option_at(setting, indexPath.row);
    NSString *key = [NSString stringWithUTF8String:setting->key];
    cell.textLabel.text = [NSString stringWithUTF8String:option->title];
    ticked = [[KapsWallpapers choiceFor:key ofWallpaper:wallpaperId] isEqualToString:[NSString stringWithUTF8String:option->id]];
  }
  cell.accessoryType = ticked ? UITableViewCellAccessoryCheckmark : UITableViewCellAccessoryNone;
  return cell;
}

- (void)tableView:(UITableView *)tableView didSelectRowAtIndexPath:(NSIndexPath *)indexPath {
  [tableView deselectRowAtIndexPath:indexPath animated:YES];
  if (indexPath.section == 0) {
    [KapsWallpapers setCurrentId:wallpaperId];
  } else {
    const kaps_wallpaper_setting *setting = kaps_wallpaper_setting_at([self info], indexPath.section - 1);
    [KapsWallpapers setChoice:[NSString stringWithUTF8String:kaps_wallpaper_option_at(setting, indexPath.row)->id]
                          for:[NSString stringWithUTF8String:setting->key]
                  ofWallpaper:wallpaperId];
  }
  [tableView reloadData];
}

@end
