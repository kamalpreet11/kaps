#import <Foundation/Foundation.h>

#include "config.h"

/* Hears what the broker says, on the main thread. */
@protocol KapsSummonLinkOwner <NSObject>
- (void)linkHeard:(NSData *)payload on:(NSString *)topic;
- (void)linkConfirmed:(NSString *)summonId;
@end

/* One stay on the broker, on a thread of its own: connects, reconnects, sends a
 * summon until the broker confirms it, and says whether the iPod is online.
 * Use it from the main thread. */
@interface KapsSummonLink : NSObject {
  id<KapsSummonLinkOwner> owner; /* not retained; touched on the main thread only */
  kaps_broker *broker;
  int wake[2]; /* a byte in this pipe interrupts whatever the thread waits for */
  NSLock *lock;
  /* Behind the lock: */
  BOOL ended;
  NSString *outgoing; /* the summon to send, until it is confirmed or cancelled */
  /* The thread's own: */
  NSString *sent; /* the summon sent over this connection */
  BOOL sayOnline;
}

- (id)initWithBroker:(const kaps_broker *)settings owner:(id<KapsSummonLinkOwner>)anOwner;
- (void)send:(NSString *)summonId;
- (void)cancel;
/* Says goodbye and ends the thread. The owner hears nothing more. */
- (void)end;

@end
