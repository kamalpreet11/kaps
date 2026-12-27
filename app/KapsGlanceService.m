#import "KapsGlanceService.h"

#import "KapsHTTPS.h"
#import "KapsSummonService.h"
#import "KapsWeatherService.h"

#include <time.h>
#ifdef KAPS_DEV
#include <notify.h>
#endif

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

- (const kaps_meetings *)meetings {
  return &meetings;
}

/* Takes a list as the phone sent it. One that can't be read changes nothing. */
- (void)takeMeetings:(NSData *)payload save:(BOOL)save {
  if (!kaps_meetings_read([payload bytes], [payload length], &meetings)) return;
  if (save) [payload writeToFile:meetingsFile atomically:YES];
  [self changed];
}

- (void)brokerSaid:(NSNotification *)note {
  if (![[[note userInfo] objectForKey:KapsBrokerMessageTopic] isEqualToString:@KAPS_MEETINGS_TOPIC]) return;
  [self takeMeetings:[[note userInfo] objectForKey:KapsBrokerMessagePayload] save:YES];
}

#ifdef KAPS_DEV
/* Developer builds: `kaps-notify dev.kaps.meeting <minutes>` stands in for the
 * phone with one half-hour meeting that many minutes away. 0 is a meeting that
 * is on for two more minutes, and 9999 is an empty list. Nothing is saved. */
- (void)listenForDeveloper {
  int token;
  notify_register_dispatch("dev.kaps.meeting", &token, dispatch_get_main_queue(), ^(int t) {
    uint64_t minutes = 0;
    notify_get_state(t, &minutes);
    long now = (long)time(NULL);
    long start = minutes == 0 ? now - 60 : now + (long)minutes * 60;
    long end = minutes == 0 ? now + 120 : start + 1800;
    NSString *list = minutes == 9999 ? [NSString stringWithFormat:@"{\"v\":1,\"updated\":%ld,\"events\":[]}", now]
                                     : [NSString stringWithFormat:@"{\"v\":1,\"updated\":%ld,\"events\":[{\"start\":%ld,\"end\":%ld}]}", now, start, end];
    [self takeMeetings:[list dataUsingEncoding:NSUTF8StringEncoding] save:NO];
  });
}
#endif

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
    meetingsFile = [[directory stringByAppendingPathComponent:@"meetings.json"] retain];
    NSData *last = [NSData dataWithContentsOfFile:meetingsFile];
    if (last) kaps_meetings_read([last bytes], [last length], &meetings);
    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(brokerSaid:) name:KapsBrokerMessageNotification object:nil];
#ifdef KAPS_DEV
    [self listenForDeveloper];
#endif
  }
  return self;
}

- (void)dealloc {
  [[NSNotificationCenter defaultCenter] removeObserver:self];
  [timer invalidate];
  [meetingsFile release];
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
