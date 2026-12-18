#import <UIKit/UIKit.h>

#include "nav.h"
#include "slots.h"

@class KapsHomeView, KapsPower, KapsSystemController;

/* The page shell: Home in the middle and one page on each swipe, following
 * the rules in lib/kaps/nav.c. */
@interface KapsShellController : UIViewController {
  KapsPower *power;
  KapsHomeView *home;
  KapsSystemController *system;
  NSMutableDictionary *pages; /* kaps_page -> UIView, built on first use */
  kaps_slots slots;
  kaps_page current;
  BOOL moving;
}

- (id)initWithPower:(KapsPower *)power;

/* Goes back to Home, as the Home button does. */
- (void)showHome;

- (void)setClockRunning:(BOOL)running;

@end
