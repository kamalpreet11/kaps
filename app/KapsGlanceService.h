#import <Foundation/Foundation.h>

#import "KapsServices.h"

#define KAPS_GLANCE_CLOCKS 2

/* The glance core service: the Glance page's two world clock cities and each
 * city's UTC offset, asked of Open-Meteo so it is right whatever zone rules
 * the iPod carries. The rules are in lib/kaps/world_clock.c. The cities and
 * their last offsets live in its state folder, so the clocks work offline. */
@interface KapsGlanceService : NSObject <KapsService> {
  NSString *file;
  NSMutableArray *clocks; /* KAPS_GLANCE_CLOCKS dictionaries; an empty one is an unset clock */
  long attempted[KAPS_GLANCE_CLOCKS];
  NSUInteger generation[KAPS_GLANCE_CLOCKS]; /* bumped when a city changes, so an old reply is dropped */
  BOOL fetching[KAPS_GLANCE_CLOCKS];
  NSTimer *timer;
}

/* The city's name, or nil for a clock that isn't set. */
- (NSString *)cityAt:(NSUInteger)index;
/* Whether the city's offset is known yet, and the offset in seconds east of UTC. */
- (BOOL)hasOffsetAt:(NSUInteger)index;
- (long)offsetAt:(NSUInteger)index;
/* Sets a clock's city from a place dictionary (KapsWeatherService's search) and fetches its offset. */
- (void)choosePlace:(NSDictionary *)place forClockAt:(NSUInteger)index;

@end
