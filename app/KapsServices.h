#import <Foundation/Foundation.h>

/* Posted on the main thread when a service's data changes; the object is the service. */
extern NSString *const KapsServiceDidChangeNotification;

@class KapsCoreServices;

/* A core service: a system-level provider that wallpapers and apps read from.
 * The registry is lib/kaps/services.c; each id's class is chosen in KapsServices.m. */
@protocol KapsService <NSObject>
- (id)initWithServices:(KapsCoreServices *)services stateDirectory:(NSString *)directory;
/* Called when Kaps comes to the front unlocked, and when it locks or leaves. */
- (void)start;
- (void)stop;
@end

/* Owns one instance of every registered service and starts and stops them
 * with the app (lib/kaps/services.c: nothing runs while the iPod is locked). */
@interface KapsCoreServices : NSObject {
  NSMutableDictionary *services; /* id -> service */
  NSArray *order;
  BOOL running;
}

/* `root` holds each service's state folder, root/services/<id>. */
- (id)initWithRoot:(NSString *)root;
- (id)serviceWithId:(NSString *)serviceId;
- (void)setInFront:(BOOL)inFront locked:(BOOL)locked;
@property (nonatomic, readonly) BOOL running;

@end
