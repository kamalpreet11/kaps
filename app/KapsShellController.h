#import <UIKit/UIKit.h>

#include "nav.h"
#include "slots.h"

@class KapsCoreServices, KapsHomeView, KapsMeetingView, KapsPower, KapsSystemController;

/* The page shell: Home in the middle and one page on each swipe, following
 * the rules in lib/kaps/nav.c. */
@interface KapsShellController : UIViewController <UIGestureRecognizerDelegate> {
  KapsPower *power;
  KapsCoreServices *services;
  KapsHomeView *home;
  KapsSystemController *system;
  NSMutableDictionary *pages; /* kaps_page -> UIView, built on first use */
  kaps_slots slots;
  kaps_page current;
  BOOL moving;
  UILabel *banner; /* over every page while the owner is summoned */
  BOOL bannerShown;
  KapsMeetingView *meetingView; /* over every page while a meeting is on */
  BOOL inMeeting;
  BOOL running;
  NSTimer *meetingTimer; /* fires when the next meeting starts or the block ends */
  NSTimer *stayTimer;    /* fires when the page showing has stayed long enough untouched */
  BOOL keyboardUp;
}

- (id)initWithPower:(KapsPower *)power services:(KapsCoreServices *)services;

/* Goes back to Home, as the Home button does. */
- (void)showHome;

- (void)setClockRunning:(BOOL)running;

@end
