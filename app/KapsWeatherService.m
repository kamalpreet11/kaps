#import "KapsWeatherService.h"

#import "KapsHTTPS.h"

#include <time.h>

#define FETCH_TIMEOUT_MS 20000

NSString *const KapsWeatherPlaceName = @"name";
NSString *const KapsWeatherPlaceLabel = @"label";
NSString *const KapsWeatherPlaceLatitude = @"latitude";
NSString *const KapsWeatherPlaceLongitude = @"longitude";

static long now_seconds(void) { return (long)time(NULL); }

/* The error in a reply that isn't a forecast: Open-Meteo's reason, or the HTTP status. */
static NSString *reply_error(KapsHTTPSResult *result, const char *parse_error) {
  if (!result.ok) return result.message;
  if (parse_error[0] && strncmp(parse_error, "bad reply", 9) != 0) {
    return [@"Open-Meteo: " stringByAppendingString:[NSString stringWithUTF8String:parse_error]];
  }
  if (result.status != 200) return [NSString stringWithFormat:@"Open-Meteo replied with HTTP %ld.", (long)result.status];
  return @"Open-Meteo sent a reply Kaps couldn't read.";
}

@interface KapsWeatherService ()
- (NSString *)path:(NSString *)name;
- (void)saveSettings;
- (void)saveStatus;
- (void)loadForecast;
- (void)schedule;
- (void)fetch;
- (void)changed;
@end

@implementation KapsWeatherService

@synthesize place, units, forecast, fetched, lastError, updating;

- (id)initWithServices:(KapsCoreServices *)services stateDirectory:(NSString *)dir {
  if ((self = [super init])) {
    directory = [dir copy];
    NSDictionary *settings = [NSDictionary dictionaryWithContentsOfFile:[self path:@"settings.plist"]];
    NSDictionary *saved = [settings objectForKey:@"place"];
    if ([saved isKindOfClass:[NSDictionary class]] && [saved objectForKey:KapsWeatherPlaceLatitude]) {
      place = [saved copy];
    }
    NSString *unitsId = [settings objectForKey:@"units"];
    units = kaps_units_from_id([unitsId isKindOfClass:[NSString class]] ? [unitsId UTF8String] : NULL);

    NSDictionary *status = [NSDictionary dictionaryWithContentsOfFile:[self path:@"status.plist"]];
    fetched = [[status objectForKey:@"fetched"] longValue];
    lastAttempt = [[status objectForKey:@"attempt"] longValue];
    lastFailed = [[status objectForKey:@"failed"] boolValue];
    NSString *error = [status objectForKey:@"error"];
    if ([error isKindOfClass:[NSString class]]) lastError = [error copy];
    if (place != nil) [self loadForecast];
  }
  return self;
}

- (void)dealloc {
  [timer invalidate];
  free(forecast);
  [directory release];
  [place release];
  [lastError release];
  [super dealloc];
}

- (NSString *)path:(NSString *)name {
  return [directory stringByAppendingPathComponent:name];
}

/* The last good reply, read again, so the forecast is there offline after a relaunch. */
- (void)loadForecast {
  NSData *body = [NSData dataWithContentsOfFile:[self path:@"forecast.json"]];
  if (body == nil) return;
  kaps_forecast *parsed = calloc(1, sizeof *parsed);
  char err[160];
  if (parsed && kaps_om_parse_forecast([body bytes], [body length], parsed, err, sizeof err) == 0) {
    free(forecast);
    forecast = parsed;
  } else {
    free(parsed);
    fetched = 0;
  }
}

- (void)saveSettings {
  NSMutableDictionary *settings = [NSMutableDictionary dictionary];
  if (place) [settings setObject:place forKey:@"place"];
  [settings setObject:[NSString stringWithUTF8String:kaps_units_id(units)] forKey:@"units"];
  [settings writeToFile:[self path:@"settings.plist"] atomically:YES];
}

- (void)saveStatus {
  NSMutableDictionary *status = [NSMutableDictionary dictionary];
  [status setObject:[NSNumber numberWithLong:fetched] forKey:@"fetched"];
  [status setObject:[NSNumber numberWithLong:lastAttempt] forKey:@"attempt"];
  [status setObject:[NSNumber numberWithBool:lastFailed] forKey:@"failed"];
  if (lastError) [status setObject:lastError forKey:@"error"];
  [status writeToFile:[self path:@"status.plist"] atomically:YES];
}

- (NSString *)city {
  return [place objectForKey:KapsWeatherPlaceName];
}

- (BOOL)stale {
  return kaps_weather_is_stale(forecast ? fetched : 0, now_seconds()) ? YES : NO;
}

- (void)setUnits:(kaps_units)value {
  if (value == units) return;
  units = value;
  [self saveSettings];
  [self changed];
}

- (void)start {
  running = YES;
  [self schedule];
}

/* A request under way finishes; nothing new starts. */
- (void)stop {
  running = NO;
  [timer invalidate];
  timer = nil;
}

/* Sets the timer for the next fetch, from the rules in lib/kaps/weather.c. */
- (void)schedule {
  [timer invalidate];
  timer = nil;
  if (updating) return;
  kaps_weather_state state = {place != nil, running, forecast ? fetched : 0, lastAttempt, lastFailed};
  long wait = kaps_weather_next_refresh(&state, now_seconds());
  if (wait < 0) return;
  if (wait == 0) {
    [self fetch];
    return;
  }
  timer = [NSTimer scheduledTimerWithTimeInterval:wait target:self selector:@selector(fetch) userInfo:nil repeats:NO];
}

- (void)refreshNow {
  if (place == nil || updating) return;
  [timer invalidate];
  timer = nil;
  [self fetch];
}

- (void)choosePlace:(NSDictionary *)newPlace {
  if (newPlace == nil) return;
  [place release];
  place = [newPlace copy];
  generation++;
  free(forecast);
  forecast = NULL;
  fetched = 0;
  lastFailed = NO;
  [lastError release];
  lastError = nil;
  updating = NO;
  [[NSFileManager defaultManager] removeItemAtPath:[self path:@"forecast.json"] error:NULL];
  [self saveSettings];
  [self saveStatus];
  [self changed];
  [self refreshNow];
}

- (void)fetch {
  timer = nil;
  if (place == nil || updating) return;
  kaps_buf url;
  kaps_buf_init(&url);
  kaps_om_forecast_url(&url, [[place objectForKey:KapsWeatherPlaceLatitude] doubleValue],
                       [[place objectForKey:KapsWeatherPlaceLongitude] doubleValue]);
  NSString *address = [NSString stringWithUTF8String:kaps_buf_cstr(&url)];
  kaps_buf_free(&url);

  updating = YES;
  [self changed];
  NSUInteger asked = generation;
  [KapsHTTPS fetch:address
            method:@"GET"
           headers:nil
              body:nil
        clientCert:nil
               key:nil
           timeout:FETCH_TIMEOUT_MS
        completion:^(KapsHTTPSResult *result) {
          if (asked != generation) return; /* the city changed while this was out */
          updating = NO;
          lastAttempt = now_seconds();
          kaps_forecast *parsed = calloc(1, sizeof *parsed);
          char err[160] = "";
          BOOL good = parsed && result.ok && result.status == 200 &&
                      kaps_om_parse_forecast([result.body bytes], [result.body length], parsed, err, sizeof err) == 0;
          if (!good && parsed && result.ok) {
            kaps_om_parse_forecast([result.body bytes], [result.body length], parsed, err, sizeof err);
          }
          [lastError release];
          if (good) {
            free(forecast);
            forecast = parsed;
            fetched = lastAttempt;
            lastFailed = NO;
            lastError = nil;
            [result.body writeToFile:[self path:@"forecast.json"] atomically:YES];
          } else {
            free(parsed);
            lastFailed = YES;
            lastError = [reply_error(result, err) copy];
          }
          NSLog(@"Kaps weather: %@ in %ld ms", good ? @"updated" : lastError, result.elapsedMs);
          [self saveStatus];
          [self changed];
          [self schedule];
        }];
}

- (void)search:(NSString *)text completion:(void (^)(NSArray *places, NSString *error))completion {
  kaps_buf url;
  kaps_buf_init(&url);
  kaps_om_geocode_url(&url, [text UTF8String]);
  NSString *address = [NSString stringWithUTF8String:kaps_buf_cstr(&url)];
  kaps_buf_free(&url);
  completion = [[completion copy] autorelease];
  [KapsHTTPS fetch:address
            method:@"GET"
           headers:nil
              body:nil
        clientCert:nil
               key:nil
           timeout:FETCH_TIMEOUT_MS
        completion:^(KapsHTTPSResult *result) {
          kaps_places *found = calloc(1, sizeof *found);
          char err[160] = "";
          if (!result.ok || found == NULL ||
              kaps_om_parse_places([result.body bytes], [result.body length], found, err, sizeof err) != 0) {
            completion(nil, reply_error(result, err));
            free(found);
            return;
          }
          NSMutableArray *list = [NSMutableArray array];
          for (size_t i = 0; i < found->count; i++) {
            const kaps_place *p = &found->places[i];
            char label[300];
            kaps_om_place_label(p, label, sizeof label);
            [list addObject:[NSDictionary dictionaryWithObjectsAndKeys:
                                              [NSString stringWithUTF8String:p->name], KapsWeatherPlaceName,
                                              [NSString stringWithUTF8String:label], KapsWeatherPlaceLabel,
                                              [NSNumber numberWithDouble:p->latitude], KapsWeatherPlaceLatitude,
                                              [NSNumber numberWithDouble:p->longitude], KapsWeatherPlaceLongitude,
                                              nil]];
          }
          free(found);
          completion(list, nil);
        }];
}

- (void)changed {
  [[NSNotificationCenter defaultCenter] postNotificationName:KapsServiceDidChangeNotification object:self];
}

@end
