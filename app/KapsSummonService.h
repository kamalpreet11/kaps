#import <UIKit/UIKit.h>

#import "KapsServices.h"

#include "summon.h"

@class KapsSummonLink;

/* Posted on the main thread for a broker message that isn't Summon's own, so
 * another service can take it. The object is the summon service. */
extern NSString *const KapsBrokerMessageNotification;
extern NSString *const KapsBrokerMessageTopic;   /* NSString */
extern NSString *const KapsBrokerMessagePayload; /* NSData */

/* The summon core service: keeps the connection to the broker while Kaps is in
 * front, and what the phone set: the owner's name and picture. The rule is in
 * lib/kaps/summon.c. Views read it and listen for KapsServiceDidChangeNotification. */
@interface KapsSummonService : NSObject <KapsService> {
  NSString *stateFile;
  NSString *pictureFile;
  kaps_summon summon;
  NSString *owner;
  UIImage *picture;
  KapsSummonLink *link; /* nil while stopped, or not set up */
  NSTimer *waitTimer;
}

@property (nonatomic, readonly) BOOL configured; /* kaps.conf has the broker's five lines */
@property (nonatomic, readonly) kaps_summon_state state;
@property (nonatomic, readonly) UIImage *picture; /* nil until the phone sends one */
@property (nonatomic, readonly) NSString *owner; /* the name the phone set, or a stand-in until it does */
@property (nonatomic, readonly) NSString *initial;
@property (nonatomic, readonly) NSString *title;
@property (nonatomic, readonly) NSString *detail;
@property (nonatomic, readonly) NSString *meetingLine; /* the one line under the picture on the meeting screen */

/* Calls the owner. Does nothing while a summon is active or on its way. */
- (void)summonOwner;
/* The page was left: a failure isn't shown again. */
- (void)forgetFailure;

@end
