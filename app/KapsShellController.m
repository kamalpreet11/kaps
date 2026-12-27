#import "KapsShellController.h"

#import "KapsAppPages.h"
#import "KapsChatView.h"
#import "KapsGlanceService.h"
#import "KapsGlanceView.h"
#import "KapsHomeView.h"
#import "KapsMeetingView.h"
#import "KapsServices.h"
#import "KapsSummonService.h"
#import "KapsSystemController.h"

#include <time.h>
#ifdef KAPS_DEV
#include <notify.h>
#endif

#define SLIDE_SECONDS 0.3
#define BANNER_HEIGHT 32

static kaps_swipe swipe_for(UISwipeGestureRecognizerDirection direction) {
  switch (direction) {
    case UISwipeGestureRecognizerDirectionUp: return KAPS_SWIPE_UP;
    case UISwipeGestureRecognizerDirectionDown: return KAPS_SWIPE_DOWN;
    case UISwipeGestureRecognizerDirectionLeft: return KAPS_SWIPE_LEFT;
    default: return KAPS_SWIPE_RIGHT;
  }
}

/* Where a page sits when it is off screen, just past the edge it slides in from. */
static CGRect offscreen_frame(kaps_page page, CGRect frame, CGRect bounds) {
  switch (kaps_nav_edge(page)) {
    case KAPS_EDGE_TOP: frame.origin.y = -bounds.size.height; break;
    case KAPS_EDGE_BOTTOM: frame.origin.y = bounds.size.height; break;
    case KAPS_EDGE_LEFT: frame.origin.x = -bounds.size.width; break;
    case KAPS_EDGE_RIGHT: frame.origin.x = bounds.size.width; break;
    case KAPS_EDGE_NONE: break;
  }
  return frame;
}

@interface KapsShellController ()
- (void)moveTo:(kaps_page)next animated:(BOOL)animated;
- (void)refreshBanner;
- (void)refreshMeeting;
- (void)restartStay;
@end

@implementation KapsShellController

- (id)initWithPower:(KapsPower *)aPower services:(KapsCoreServices *)coreServices {
  if ((self = [super init])) {
    power = [aPower retain];
    services = [coreServices retain];
    pages = [[NSMutableDictionary alloc] init];
    slots = kaps_slots_default();
    current = KAPS_PAGE_HOME;
  }
  return self;
}

- (void)dealloc {
  [power release];
  [services release];
  [home release];
  [system release];
  [pages release];
  [[NSNotificationCenter defaultCenter] removeObserver:self];
  [banner release];
  [meetingTimer invalidate];
  [stayTimer invalidate];
  [meetingView release];
  [super dealloc];
}

- (void)loadView {
  CGRect bounds = [UIScreen mainScreen].bounds;
  UIView *view = [[[UIView alloc] initWithFrame:bounds] autorelease];
  view.backgroundColor = [UIColor blackColor];
  view.clipsToBounds = YES;

  home = [[KapsHomeView alloc] initWithFrame:view.bounds services:services];
  [view addSubview:home];

  UISwipeGestureRecognizerDirection directions[] = {
      UISwipeGestureRecognizerDirectionUp, UISwipeGestureRecognizerDirectionDown,
      UISwipeGestureRecognizerDirectionLeft, UISwipeGestureRecognizerDirectionRight};
  for (int i = 0; i < 4; i++) {
    UISwipeGestureRecognizer *swipe =
        [[[UISwipeGestureRecognizer alloc] initWithTarget:self action:@selector(swiped:)] autorelease];
    swipe.direction = directions[i];
    swipe.delegate = self;
    [view addGestureRecognizer:swipe];
  }

  banner = [[UILabel alloc] initWithFrame:CGRectMake(0, -BANNER_HEIGHT, bounds.size.width, BANNER_HEIGHT)];
  banner.backgroundColor = [UIColor colorWithRed:1 green:0.584f blue:0 alpha:1];
  banner.textColor = [UIColor colorWithRed:0.1f green:0.07f blue:0 alpha:1];
  banner.font = [UIFont boldSystemFontOfSize:16];
  banner.adjustsFontSizeToFitWidth = YES;
  banner.minimumFontSize = 10;
  banner.textAlignment = UITextAlignmentCenter;
  [view addSubview:banner];
  self.view = view;

  KapsSummonService *summon = [services serviceWithId:@"summon"];
  [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(refreshBanner) name:KapsServiceDidChangeNotification object:summon];
  [self refreshBanner];
  [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(refreshMeeting) name:KapsServiceDidChangeNotification object:[services serviceWithId:@"glance"]];
  [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(refreshMeeting) name:UIApplicationSignificantTimeChangeNotification object:nil];
  [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(keyboardCame) name:UIKeyboardDidShowNotification object:nil];
  [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(keyboardWent) name:UIKeyboardWillHideNotification object:nil];
#ifdef KAPS_DEV
  [self listenForDeveloper];
#endif
}

#pragma mark Pages that change by themselves

#ifdef KAPS_DEV
static long dev_stay = 0; /* `kaps-notify dev.kaps.stay 5` makes every stay 5 seconds; 0 puts the real ones back */
#endif

- (int)glanceInRightSlot {
  return strcmp(kaps_slot_app(&slots, KAPS_SLOT_RIGHT)->id, "glance") == 0;
}

/* Starts the wait on the page showing. When it ends untouched, Kaps moves by
 * itself: between Home and Glance, and back to Home from a page someone
 * walked away from (lib/kaps/nav.c). Every touch and every move starts it again. */
- (void)restartStay {
  [stayTimer invalidate];
  stayTimer = nil;
  if (!running) return;
  long stay = kaps_nav_stay(current, [self glanceInRightSlot]);
#ifdef KAPS_DEV
  if (stay > 0 && dev_stay > 0) stay = dev_stay;
#endif
  if (stay <= 0) return;
  stayTimer = [NSTimer scheduledTimerWithTimeInterval:stay target:self selector:@selector(stayEnded) userInfo:nil repeats:NO];
}

- (void)stayEnded {
  stayTimer = nil;
  /* Not during a meeting, a slide, or while someone types or picks a city: wait again. */
  UIView *page = [self viewForPage:current];
  BOOL busy = [page respondsToSelector:@selector(busy)] && [(KapsGlanceView *)page busy];
  if (inMeeting || moving || keyboardUp || busy) {
    [self restartStay];
    return;
  }
  [self moveTo:kaps_nav_after_stay(current, [self glanceInRightSlot]) animated:YES];
}

- (void)keyboardCame {
  keyboardUp = YES;
}

- (void)keyboardWent {
  keyboardUp = NO;
  [self restartStay];
}

/* Shows the meeting screen while a meeting is on and takes it away when the
 * block ends (lib/kaps/meetings.c). It lies over every page, under the banner,
 * and nothing under it moves until it goes. */
- (void)refreshMeeting {
  [meetingTimer invalidate];
  meetingTimer = nil;
  if (!running) return;
  KapsGlanceService *glance = [services serviceWithId:@"glance"];
  long now = (long)time(NULL), end = 0;
  BOOL on = kaps_meetings_on(glance.meetings, now, &end) ? YES : NO;
  if (on) {
    if (meetingView == nil) meetingView = [[KapsMeetingView alloc] initWithFrame:self.view.bounds services:services];
    [meetingView showBlockEnd:end];
  }
  if (on != inMeeting) {
    inMeeting = on;
    if (on) {
      [self.view endEditing:YES]; /* a keyboard would sit over the screen */
      meetingView.alpha = 0;
      [self.view insertSubview:meetingView belowSubview:banner];
      [UIView animateWithDuration:SLIDE_SECONDS animations:^{ meetingView.alpha = 1; }];
    } else {
      UIView *leaving = meetingView;
      [UIView animateWithDuration:SLIDE_SECONDS
          animations:^{ leaving.alpha = 0; }
          completion:^(BOOL finished) {
            if (!inMeeting) [leaving removeFromSuperview];
          }];
      [self restartStay];
    }
  }
  long change = kaps_meetings_next_change(glance.meetings, now);
  if (change > now) {
    meetingTimer = [NSTimer scheduledTimerWithTimeInterval:change - now + 0.2 target:self selector:@selector(refreshMeeting) userInfo:nil repeats:NO];
  }
}

/* Where a page rests. The banner lies over Home and Summon, which have room at
 * the top; the others start below it, so their title bars stay in reach. */
- (CGRect)frameForPage:(kaps_page)page {
  CGRect frame = self.view.bounds;
  if (bannerShown && (page == KAPS_PAGE_INPUT || page == KAPS_PAGE_SYSTEM || page == KAPS_PAGE_SLOT_RIGHT)) {
    frame.origin.y += BANNER_HEIGHT;
    frame.size.height -= BANNER_HEIGHT;
  }
  return frame;
}

- (void)refreshBanner {
  KapsSummonService *summon = [services serviceWithId:@"summon"];
  BOOL show = summon.state == KAPS_SUMMON_ACTIVE;
  if (show) banner.text = summon.title;
  if (show == bannerShown) return;
  bannerShown = show;
  [UIView animateWithDuration:SLIDE_SECONDS animations:^{
    banner.frame = CGRectMake(0, show ? 0 : -BANNER_HEIGHT, self.view.bounds.size.width, BANNER_HEIGHT);
    /* A page on its way takes its place when it arrives. */
    if (!moving && current != KAPS_PAGE_HOME) [self viewForPage:current].frame = [self frameForPage:current];
  }];
}

#ifdef KAPS_DEV
/* Developer builds: `kaps-notify dev.kaps.page <kaps_page>` opens a page and
 * `kaps-notify dev.kaps.summon` stands in for the hold. */
- (void)listenForDeveloper {
  int token;
  notify_register_dispatch("dev.kaps.page", &token, dispatch_get_main_queue(), ^(int t) {
    uint64_t page = 0;
    notify_get_state(t, &page);
    if (current != KAPS_PAGE_HOME) [self moveTo:KAPS_PAGE_HOME animated:NO];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC / 5), dispatch_get_main_queue(), ^{
      if (page <= KAPS_PAGE_SLOT_RIGHT) [self moveTo:(kaps_page)page animated:YES];
    });
  });
  notify_register_dispatch("dev.kaps.stay", &token, dispatch_get_main_queue(), ^(int t) {
    uint64_t seconds = 0;
    notify_get_state(t, &seconds);
    dev_stay = (long)seconds;
    [self restartStay];
  });
  notify_register_dispatch("dev.kaps.summon", &token, dispatch_get_main_queue(), ^(int t) {
    [(KapsSummonService *)[services serviceWithId:@"summon"] summonOwner];
  });
}
#endif

- (UIView *)viewForPage:(kaps_page)page {
  NSNumber *key = [NSNumber numberWithInt:page];
  UIView *view = [pages objectForKey:key];
  if (view != nil) return view;

  CGRect frame = self.view.bounds;
  switch (page) {
    case KAPS_PAGE_INPUT:
      view = [[[KapsChatView alloc] initWithFrame:frame service:[services serviceWithId:@"chat"]] autorelease];
      break;
    case KAPS_PAGE_SLOT_LEFT: view = [KapsAppPages viewForAppId:slots.left frame:frame services:services]; break;
    case KAPS_PAGE_SLOT_RIGHT: view = [KapsAppPages viewForAppId:slots.right frame:frame services:services]; break;
    case KAPS_PAGE_SYSTEM:
      system = [[KapsSystemController alloc] initWithPower:power services:services];
      view = [system view];
      view.frame = frame;
      break;
    case KAPS_PAGE_HOME: return home;
  }
  [pages setObject:view forKey:key];
  return view;
}

/* The chat scrolls, so a swipe there counts only on its title bar. */
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)recognizer shouldReceiveTouch:(UITouch *)touch {
  [self restartStay]; /* every touch on any page comes past here */
  if (inMeeting) return NO; /* the meeting screen holds the pages still */
  if (current != KAPS_PAGE_INPUT) return YES;
  KapsChatView *chat = (KapsChatView *)[self viewForPage:KAPS_PAGE_INPUT];
  return [chat swipeClosesFrom:[touch locationInView:chat]];
}

- (void)swiped:(UISwipeGestureRecognizer *)swipe {
  [self moveTo:kaps_nav_swipe(current, swipe_for(swipe.direction)) animated:YES];
}

- (void)showHome {
  if (inMeeting) return;
  [self moveTo:kaps_nav_home(current) animated:YES];
}

- (void)moveTo:(kaps_page)next animated:(BOOL)animated {
  if (next == current || moving) return;
  CGRect bounds = self.view.bounds;
  kaps_page leaving = current;
  current = next;
  [self restartStay];

  if (next == KAPS_PAGE_HOME) {
    /* Slide the side page back out past its edge. */
    UIView *page = [self viewForPage:leaving];
    [page endEditing:YES]; /* the keyboard leaves with the page */
    moving = YES;
    [UIView animateWithDuration:animated ? SLIDE_SECONDS : 0
        animations:^{ page.frame = offscreen_frame(leaving, page.frame, bounds); }
        completion:^(BOOL finished) {
          [page removeFromSuperview];
          if (leaving == KAPS_PAGE_SYSTEM) [system showList];
          moving = NO;
        }];
  } else {
    /* Slide the new page in from its edge, over Home. */
    UIView *page = [self viewForPage:next];
    page.frame = offscreen_frame(next, [self frameForPage:next], bounds);
    if (next == KAPS_PAGE_SYSTEM) [system willAppear];
    [self.view insertSubview:page belowSubview:banner];
    moving = YES;
    [UIView animateWithDuration:animated ? SLIDE_SECONDS : 0
        animations:^{ page.frame = [self frameForPage:next]; }
        completion:^(BOOL finished) {
          moving = NO;
          page.frame = [self frameForPage:next]; /* the banner may have come or gone meanwhile */
        }];
  }
}

- (void)setClockRunning:(BOOL)nowRunning {
  [self view];
  [home setClockRunning:nowRunning];
  running = nowRunning;
  [self restartStay];
  [self refreshMeeting]; /* a meeting may have started or ended while the iPod slept */
}

@end
