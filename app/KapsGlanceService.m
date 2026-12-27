#import "KapsGlanceService.h"

#import "KapsHTTPS.h"
#import "KapsWeatherService.h"

#include <time.h>

#include "openmeteo.h"
#include "world_clock.h"

#define FETCH_TIMEOUT_MS 20000
#define CHECK_SECONDS 60

static NSString *const Offset = @"offset";
static NSString *const Fetched = @"fetched";

@interface KapsGlanceService ()
- (void)refreshDue;
- (void)fetchClockAt:(NSUInteger)index;
- (void)save;
- (void)changed;
@end

@implementation KapsGlanceService

- (id)initWithServices:(KapsCoreServices *)services stateDirectory:(NSString *)directory {
  if ((self = [super init])) {
    file = [[directory stringByAppendingPathComponent:@"clocks.plist"] retain];
    NSArray *saved = [NSArray arrayWithContentsOfFile:file];
    clocks = [[NSMutableArray alloc] init];
    for (NSUInteger i = 0; i < KAPS_GLANCE_CLOCKS; i++) {
      NSDictionary *clock = i < [saved count] ? [saved objectAtIndex:i] : nil;
      BOOL usable = [clock isKindOfClass:[NSDictionary class]] &&
                    [[clock objectForKey:KapsWeatherPlaceName] isKindOfClass:[NSString class]] &&
                    [[clock objectForKey:KapsWeatherPlaceLatitude] isKindOfClass:[NSNumber class]] &&
                    [[clock objectForKey:KapsWeatherPlaceLongitude] isKindOfClass:[NSNumber class]];
      [clocks addObject:usable ? clock : [NSDictionary dictionary]];
    }
  }
  return self;
}

- (void)dealloc {
  [timer invalidate];
  [file release];
  [clocks release];
  [super dealloc];
}

- (NSString *)cityAt:(NSUInteger)index {
  return index < KAPS_GLANCE_CLOCKS ? [[clocks objectAtIndex:index] objectForKey:KapsWeatherPlaceName] : nil;
}

- (BOOL)hasOffsetAt:(NSUInteger)index {
  return index < KAPS_GLANCE_CLOCKS && [[clocks objectAtIndex:index] objectForKey:Offset] != nil;
}

- (long)offsetAt:(NSUInteger)index {
  return index < KAPS_GLANCE_CLOCKS ? [[[clocks objectAtIndex:index] objectForKey:Offset] longValue] : 0;
}

- (void)choosePlace:(NSDictionary *)place forClockAt:(NSUInteger)index {
  if (index >= KAPS_GLANCE_CLOCKS || place == nil) return;
  NSDictionary *clock = [NSDictionary dictionaryWithObjectsAndKeys:
                                          [place objectForKey:KapsWeatherPlaceName], KapsWeatherPlaceName,
                                          [place objectForKey:KapsWeatherPlaceLatitude], KapsWeatherPlaceLatitude,
                                          [place objectForKey:KapsWeatherPlaceLongitude], KapsWeatherPlaceLongitude, nil];
  [clocks replaceObjectAtIndex:index withObject:clock];
  generation[index]++;
  attempted[index] = 0;
  fetching[index] = NO;
  [self save];
  [self changed];
  [self fetchClockAt:index];
}

- (void)start {
  [timer invalidate];
  timer = [NSTimer scheduledTimerWithTimeInterval:CHECK_SECONDS target:self selector:@selector(refreshDue) userInfo:nil repeats:YES];
  [self refreshDue];
}

/* A request under way finishes; nothing new starts. */
- (void)stop {
  [timer invalidate];
  timer = nil;
}

/* Asks again for each city whose offset is due (lib/kaps/world_clock.c). */
- (void)refreshDue {
  long now = (long)time(NULL);
  for (NSUInteger i = 0; i < KAPS_GLANCE_CLOCKS; i++) {
    if ([self cityAt:i] == nil || fetching[i]) continue;
    long fetched = [[[clocks objectAtIndex:i] objectForKey:Fetched] longValue];
    if (kaps_world_clock_offset_due(fetched, attempted[i], now)) [self fetchClockAt:i];
  }
}

- (void)fetchClockAt:(NSUInteger)index {
  NSDictionary *clock = [clocks objectAtIndex:index];
  kaps_buf url;
  kaps_buf_init(&url);
  kaps_om_zone_url(&url, [[clock objectForKey:KapsWeatherPlaceLatitude] doubleValue],
                   [[clock objectForKey:KapsWeatherPlaceLongitude] doubleValue]);
  NSString *address = [NSString stringWithUTF8String:kaps_buf_cstr(&url)];
  kaps_buf_free(&url);

  fetching[index] = YES;
  NSUInteger asked = generation[index];
  [KapsHTTPS fetch:address
            method:@"GET"
           headers:nil
              body:nil
        clientCert:nil
               key:nil
           timeout:FETCH_TIMEOUT_MS
        completion:^(KapsHTTPSResult *result) {
          if (asked != generation[index]) return; /* the city changed while this was out */
          fetching[index] = NO;
          attempted[index] = (long)time(NULL);
          long offset = 0;
          char err[160] = "";
          if (!result.ok || result.status != 200 ||
              kaps_om_parse_zone([result.body bytes], [result.body length], &offset, err, sizeof err) != 0) {
            NSLog(@"Kaps glance: no offset for %@: %@ %s", [self cityAt:index], result.ok ? @"" : result.message, err);
            return;
          }
          NSMutableDictionary *updated = [NSMutableDictionary dictionaryWithDictionary:[clocks objectAtIndex:index]];
          [updated setObject:[NSNumber numberWithLong:offset] forKey:Offset];
          [updated setObject:[NSNumber numberWithLong:attempted[index]] forKey:Fetched];
          [clocks replaceObjectAtIndex:index withObject:updated];
          [self save];
          [self changed];
        }];
}

- (void)save {
  [clocks writeToFile:file atomically:YES];
}

- (void)changed {
  [[NSNotificationCenter defaultCenter] postNotificationName:KapsServiceDidChangeNotification object:self];
}

@end
