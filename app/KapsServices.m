#import "KapsServices.h"

#import "KapsChatService.h"
#import "KapsGlanceService.h"
#import "KapsNetworkService.h"
#import "KapsSummonService.h"
#import "KapsWeatherService.h"

#include "services.h"

NSString *const KapsServiceDidChangeNotification = @"KapsServiceDidChange";

/* The class behind each registered service id. */
static Class service_class(const char *service_id) {
  if (strcmp(service_id, "network") == 0) return [KapsNetworkService class];
  if (strcmp(service_id, "weather") == 0) return [KapsWeatherService class];
  if (strcmp(service_id, "chat") == 0) return [KapsChatService class];
  if (strcmp(service_id, "summon") == 0) return [KapsSummonService class];
  if (strcmp(service_id, "glance") == 0) return [KapsGlanceService class];
  return Nil;
}

@implementation KapsCoreServices

@synthesize running;

- (id)initWithRoot:(NSString *)root {
  if ((self = [super init])) {
    services = [[NSMutableDictionary alloc] init];
    NSMutableArray *ids = [NSMutableArray array];
    NSFileManager *files = [NSFileManager defaultManager];
    for (size_t i = 0; i < kaps_service_count(); i++) {
      const kaps_service_info *info = kaps_service_at(i);
      Class cls = service_class(info->id);
      char dir[1024];
      if (cls == Nil || kaps_service_state_dir([root fileSystemRepresentation], info->id, dir, sizeof dir) == 0) {
        NSLog(@"Kaps: no service for id %s", info->id);
        continue;
      }
      NSString *directory = [files stringWithFileSystemRepresentation:dir length:strlen(dir)];
      [files createDirectoryAtPath:directory withIntermediateDirectories:YES attributes:nil error:NULL];
      id<KapsService> service = [[[cls alloc] initWithServices:self stateDirectory:directory] autorelease];
      NSString *key = [NSString stringWithUTF8String:info->id];
      [services setObject:service forKey:key];
      [ids addObject:key];
    }
    order = [ids copy];
  }
  return self;
}

- (void)dealloc {
  [services release];
  [order release];
  [super dealloc];
}

- (id)serviceWithId:(NSString *)serviceId {
  return [services objectForKey:serviceId];
}

- (void)setInFront:(BOOL)inFront locked:(BOOL)locked {
  BOOL run = kaps_services_should_run(inFront, locked) ? YES : NO;
  if (run == running) return;
  running = run;
  for (NSString *key in order) {
    id<KapsService> service = [services objectForKey:key];
    if (run) [service start];
    else [service stop];
  }
}

@end
