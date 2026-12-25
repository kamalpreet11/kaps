#import "KapsShellController.h"

#import "KapsAppPages.h"
#import "KapsChatView.h"
#import "KapsHomeView.h"
#import "KapsServices.h"
#import "KapsSummonService.h"
#import "KapsSystemController.h"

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
#ifdef KAPS_DEV
  [self listenForDeveloper];
#endif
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
  if (current != KAPS_PAGE_INPUT) return YES;
  KapsChatView *chat = (KapsChatView *)[self viewForPage:KAPS_PAGE_INPUT];
  return [chat swipeClosesFrom:[touch locationInView:chat]];
}

- (void)swiped:(UISwipeGestureRecognizer *)swipe {
  [self moveTo:kaps_nav_swipe(current, swipe_for(swipe.direction)) animated:YES];
}

- (void)showHome {
  [self moveTo:kaps_nav_home(current) animated:YES];
}

- (void)moveTo:(kaps_page)next animated:(BOOL)animated {
  if (next == current || moving) return;
  CGRect bounds = self.view.bounds;
  kaps_page leaving = current;
  current = next;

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

- (void)setClockRunning:(BOOL)running {
  [self view];
  [home setClockRunning:running];
}

@end
