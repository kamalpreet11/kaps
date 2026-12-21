#import <Foundation/Foundation.h>

#import "KapsServices.h"

#include "openmeteo.h"
#include "weather.h"

/* Keys of a place dictionary, from a search or -place. */
extern NSString *const KapsWeatherPlaceName;      /* "Springfield" */
extern NSString *const KapsWeatherPlaceLabel;     /* "Springfield, Missouri, United States" */
extern NSString *const KapsWeatherPlaceLatitude;  /* NSNumber */
extern NSString *const KapsWeatherPlaceLongitude; /* NSNumber */

/* The weather core service. Keeps the chosen city's current conditions, next
 * 48 hours and 7 days from Open-Meteo up to date, in the city's own time.
 * Anything in Kaps reads it with [services serviceWithId:@"weather"] and
 * listens for KapsServiceDidChangeNotification; it knows nothing of its readers.
 * Its city, units and last good reply live in its state folder. */
@interface KapsWeatherService : NSObject <KapsService> {
  NSString *directory;
  NSDictionary *place;
  kaps_units units;
  kaps_forecast *forecast; /* NULL until the first good reply */
  long fetched;
  long lastAttempt;
  BOOL lastFailed;
  NSString *lastError;
  BOOL running;
  BOOL updating;
  NSUInteger generation; /* bumped when the city changes, so an old reply is dropped */
  NSTimer *timer;
}

@property (nonatomic, readonly) NSDictionary *place; /* nil when no city is set */
@property (nonatomic, readonly) NSString *city;      /* the place's name, or nil */
@property (nonatomic) kaps_units units;              /* converted on display; no new fetch */
/* The last good forecast (metric), or NULL. Valid until the next change notification. */
@property (nonatomic, readonly) const kaps_forecast *forecast;
@property (nonatomic, readonly) long fetched;        /* seconds since the epoch, 0 for none */
@property (nonatomic, readonly) NSString *lastError; /* plain words, nil when the last fetch worked */
@property (nonatomic, readonly) BOOL updating;
@property (nonatomic, readonly) BOOL stale;

/* Up to 10 matches for `text`, as place dictionaries; or an error in plain words. */
- (void)search:(NSString *)text completion:(void (^)(NSArray *places, NSString *error))completion;
/* Saves the city and fetches its forecast at once. */
- (void)choosePlace:(NSDictionary *)place;
/* Fetches now, unless a fetch is under way or no city is set. */
- (void)refreshNow;

@end
