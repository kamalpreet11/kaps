#import <UIKit/UIKit.h>

#include "nav.h"
#include "slots.h"

@class KapsCoreServices, KapsHomeView, KapsPower, KapsSystemController;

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
}

- (id)initWithPower:(KapsPower *)power services:(KapsCoreServices *)services;

/* Goes back to Home, as the Home button does. */
- (void)showHome;

- (void)setClockRunning:(BOOL)running;

@end
