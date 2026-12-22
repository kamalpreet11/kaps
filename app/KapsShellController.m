#import "KapsShellController.h"

#import "KapsAppPages.h"
#import "KapsChatView.h"
#import "KapsHomeView.h"
#import "KapsServices.h"
#import "KapsSystemController.h"

#define SLIDE_SECONDS 0.3

static kaps_swipe swipe_for(UISwipeGestureRecognizerDirection direction) {
  switch (direction) {
    case UISwipeGestureRecognizerDirectionUp: return KAPS_SWIPE_UP;
    case UISwipeGestureRecognizerDirectionDown: return KAPS_SWIPE_DOWN;
    case UISwipeGestureRecognizerDirectionLeft: return KAPS_SWIPE_LEFT;
    default: return KAPS_SWIPE_RIGHT;
  }
}

/* Where a page sits when it is off screen, just past the edge it slides in from. */
static CGRect offscreen_frame(kaps_page page, CGRect bounds) {
  CGRect frame = bounds;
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
  self.view = view;
}

- (UIView *)viewForPage:(kaps_page)page {
  NSNumber *key = [NSNumber numberWithInt:page];
  UIView *view = [pages objectForKey:key];
  if (view != nil) return view;

  CGRect frame = self.view.bounds;
  switch (page) {
    case KAPS_PAGE_INPUT:
      view = [[[KapsChatView alloc] initWithFrame:frame service:[services serviceWithId:@"chat"]] autorelease];
      break;
    case KAPS_PAGE_SLOT_LEFT: view = [KapsAppPages viewForAppId:slots.left frame:frame]; break;
    case KAPS_PAGE_SLOT_RIGHT: view = [KapsAppPages viewForAppId:slots.right frame:frame]; break;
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
        animations:^{ page.frame = offscreen_frame(leaving, bounds); }
        completion:^(BOOL finished) {
          [page removeFromSuperview];
          if (leaving == KAPS_PAGE_SYSTEM) [system showList];
          moving = NO;
        }];
  } else {
    /* Slide the new page in from its edge, over Home. */
    UIView *page = [self viewForPage:next];
    page.frame = offscreen_frame(next, bounds);
    if (next == KAPS_PAGE_SYSTEM) [system willAppear];
    [self.view addSubview:page];
    moving = YES;
    [UIView animateWithDuration:animated ? SLIDE_SECONDS : 0
        animations:^{ page.frame = bounds; }
        completion:^(BOOL finished) { moving = NO; }];
  }
}

- (void)setClockRunning:(BOOL)running {
  [self view];
  [home setClockRunning:running];
}

@end
