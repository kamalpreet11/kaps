#import <Foundation/Foundation.h>

#import "KapsServices.h"

#include "meetings.h"

#define KAPS_GLANCE_CLOCKS 2

/* The glance core service: the Glance page's two world clock cities and each
 * city's UTC offset, asked of Open-Meteo so it is right whatever zone rules
 * the iPod carries. The rules are in lib/kaps/world_clock.c. It also keeps the
 * meeting list the phone publishes (lib/kaps/meetings.c), which arrives over
 * the summon service's broker connection. The cities, their last offsets and
 * the last list live in its state folder, so all of it works offline. */
@interface KapsGlanceService : NSObject <KapsService> {
  NSString *file;
  NSString *meetingsFile;
  kaps_meetings meetings;
  NSMutableArray *clocks; /* KAPS_GLANCE_CLOCKS dictionaries; an empty one is an unset clock */
  long attempted[KAPS_GLANCE_CLOCKS];
  NSUInteger generation[KAPS_GLANCE_CLOCKS]; /* bumped when a city changes, so an old reply is dropped */
  BOOL fetching[KAPS_GLANCE_CLOCKS];
  NSTimer *timer;
}

/* The phone's meeting list: empty until one arrives. Valid until the next change notification. */
@property (nonatomic, readonly) const kaps_meetings *meetings;

/* The city's name, or nil for a clock that isn't set. */
- (NSString *)cityAt:(NSUInteger)index;
/* Whether the city's offset is known yet, and the offset in seconds east of UTC. */
- (BOOL)hasOffsetAt:(NSUInteger)index;
- (long)offsetAt:(NSUInteger)index;
/* Sets a clock's city from a place dictionary (KapsWeatherService's search) and fetches its offset. */
- (void)choosePlace:(NSDictionary *)place forClockAt:(NSUInteger)index;

@end
