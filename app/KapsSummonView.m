#import "KapsSummonView.h"

#import "KapsSummonService.h"

#ifdef KAPS_DEV
#include <notify.h>
/* Developer builds: `kaps-notify dev.kaps.summon.look 1` shows the words for a
 * summon on its way without sending one (2 summoned, 3 failed, 0 the truth). */
static int dev_look = 0;
#endif

#define PAGE_CIRCLE 200
#define MEETING_CIRCLE 128
#define RING_WIDTH 6
#define RING_GAP 6
#define WORDS_OUT 28       /* from the picture's edge to the middle of the curved words */
#define REACH 35           /* how far past the picture a hold still counts: the ring and the words */
#define MAX_SWEEP 3.3f     /* the most of the circle the words may cover, in radians, before they shrink */
#define PLATE_PAD 16       /* the name plate, either side of the name */
#define MEETING_BOTTOM 97  /* the picture's centre above the bottom of the meeting screen */

static UIColor *amber(void) { return [UIColor colorWithRed:1 green:0.584f blue:0 alpha:1]; }
static UIColor *ink(void) { return [UIColor colorWithRed:0.255f green:0.141f blue:0.008f alpha:1]; }
static UIColor *pale(void) { return [UIColor colorWithRed:0.902f green:0.914f blue:0.937f alpha:1]; }

#pragma mark The curved words

/* Words drawn round the top of the picture, letter by letter, as the sun dial
 * draws its ring. Long words close up and then get smaller to fit. */
@interface KapsSummonWords : UIView {
  NSString *text;
  UIColor *colour;
  CGFloat radius; /* to the middle of the letters */
  CGFloat size;
  CGFloat gap; /* between letters */
}
- (id)initWithFrame:(CGRect)frame radius:(CGFloat)radius size:(CGFloat)size gap:(CGFloat)gap;
- (void)show:(NSString *)text colour:(UIColor *)colour;
@end

@implementation KapsSummonWords

- (id)initWithFrame:(CGRect)frame radius:(CGFloat)aRadius size:(CGFloat)aSize gap:(CGFloat)aGap {
  if ((self = [super initWithFrame:frame])) {
    radius = aRadius;
    size = aSize;
    gap = aGap;
    self.opaque = NO;
    self.backgroundColor = [UIColor clearColor];
    self.userInteractionEnabled = NO;
  }
  return self;
}

- (void)dealloc {
  [text release];
  [colour release];
  [super dealloc];
}

- (void)show:(NSString *)newText colour:(UIColor *)newColour {
  if ([newText isEqualToString:text] && [newColour isEqual:colour]) return;
  [text release];
  text = [newText copy];
  [colour release];
  colour = [newColour retain];
  [self setNeedsDisplay];
}

- (void)drawRect:(CGRect)rect {
  /* One entry a letter; a letter made of several parts stays whole. */
  NSMutableArray *letters = [NSMutableArray array];
  for (NSUInteger i = 0; i < [text length] && [letters count] < 64;) {
    NSRange whole = [text rangeOfComposedCharacterSequenceAtIndex:i];
    [letters addObject:[text substringWithRange:whole]];
    i = NSMaxRange(whole);
  }
  NSUInteger count = [letters count];
  if (count == 0) return;

  CGFloat widths[64], total = 0, fontSize = size, spacing = gap;
  UIFont *font = nil;
  for (;;) {
    font = [UIFont boldSystemFontOfSize:fontSize];
    total = 0;
    for (NSUInteger i = 0; i < count; i++) {
      widths[i] = [[letters objectAtIndex:i] sizeWithFont:font].width;
      total += widths[i] + (i ? spacing : 0);
    }
    if (total / radius <= MAX_SWEEP || fontSize <= 8) break;
    if (spacing > 1) spacing -= 0.4f;
    else fontSize -= 0.5f;
  }

  CGContextRef c = UIGraphicsGetCurrentContext();
  CGPoint centre = CGPointMake(self.bounds.size.width / 2, self.bounds.size.height / 2);
  [colour set];
  CGFloat height = font.lineHeight, along = -total / 2;
  for (NSUInteger i = 0; i < count; i++) {
    CGContextSaveGState(c);
    CGContextTranslateCTM(c, centre.x, centre.y);
    CGContextRotateCTM(c, (along + widths[i] / 2) / radius); /* from straight up */
    [[letters objectAtIndex:i] drawAtPoint:CGPointMake(-widths[i] / 2, -radius - height / 2) withFont:font];
    CGContextRestoreGState(c);
    along += widths[i] + spacing;
  }
}

@end

#pragma mark The name plate

/* The owner's name on a rounded plate. It paints its own corners, as Glance's
 * tiles do: rounded by its layer, an edge can come out half see-through. */
@interface KapsSummonPlate : UIView {
  NSString *text;
  UIFont *font;
  UIColor *fill, *stroke, *textColour;
}
@property (nonatomic, readonly) UIFont *font;
- (id)initWithFont:(UIFont *)font fill:(UIColor *)fill stroke:(UIColor *)stroke text:(UIColor *)textColour;
- (void)show:(NSString *)text;
@end

@implementation KapsSummonPlate

@synthesize font;

- (id)initWithFont:(UIFont *)aFont fill:(UIColor *)aFill stroke:(UIColor *)aStroke text:(UIColor *)aTextColour {
  if ((self = [super initWithFrame:CGRectZero])) {
    font = [aFont retain];
    fill = [aFill retain];
    stroke = [aStroke retain];
    textColour = [aTextColour retain];
    self.opaque = NO;
    self.backgroundColor = [UIColor clearColor];
    self.contentMode = UIViewContentModeRedraw;
    self.userInteractionEnabled = NO;
  }
  return self;
}

- (void)dealloc {
  [text release];
  [font release];
  [fill release];
  [stroke release];
  [textColour release];
  [super dealloc];
}

- (void)show:(NSString *)newText {
  [text release];
  text = [newText copy];
  [self setNeedsDisplay];
}

- (void)drawRect:(CGRect)rect {
  CGRect plate = stroke ? CGRectInset(self.bounds, 0.5f, 0.5f) : self.bounds;
  UIBezierPath *path = [UIBezierPath bezierPathWithRoundedRect:plate cornerRadius:plate.size.height / 2];
  [fill setFill];
  [path fill];
  if (stroke) {
    [stroke setStroke];
    path.lineWidth = 1;
    [path stroke];
  }
  [textColour set];
  CGFloat height = font.lineHeight;
  [text drawInRect:CGRectMake(PLATE_PAD, roundf((self.bounds.size.height - height) / 2), self.bounds.size.width - 2 * PLATE_PAD, height)
          withFont:font
     lineBreakMode:UILineBreakModeTailTruncation
         alignment:UITextAlignmentCenter];
}

@end

#pragma mark The view

@interface KapsSummonView ()
- (void)refresh;
- (void)letGo;
@end

@implementation KapsSummonView

- (CAShapeLayer *)ringWithColour:(UIColor *)colour {
  CGFloat side = circle + 2 * RING_GAP + RING_WIDTH;
  CAShapeLayer *layer = [CAShapeLayer layer];
  layer.frame = CGRectMake(REACH + (circle - side) / 2, REACH + (circle - side) / 2, side, side);
  layer.path = [UIBezierPath bezierPathWithArcCenter:CGPointMake(side / 2, side / 2) radius:side / 2 startAngle:(CGFloat)-M_PI_2
                                            endAngle:(CGFloat)(1.5 * M_PI) clockwise:YES].CGPath;
  layer.fillColor = NULL;
  layer.strokeColor = colour.CGColor;
  layer.lineWidth = RING_WIDTH;
  [button.layer addSublayer:layer];
  return layer;
}

- (id)initWithFrame:(CGRect)frame service:(KapsSummonService *)aService {
  return [self initWithFrame:frame service:aService onMeetingScreen:NO];
}

- (id)initWithFrame:(CGRect)frame service:(KapsSummonService *)aService onMeetingScreen:(BOOL)meeting {
  if ((self = [super initWithFrame:frame])) {
    service = [aService retain];
    onMeetingScreen = meeting;
    circle = meeting ? MEETING_CIRCLE : PAGE_CIRCLE;
    self.backgroundColor = meeting ? [UIColor clearColor] : [UIColor colorWithRed:0.043f green:0.051f blue:0.071f alpha:1];

    /* The button is the picture and REACH points round it, so a hold on the
     * ring, the curved words or the name counts as one on the picture. */
    CGFloat side = circle + 2 * REACH;
    CGFloat centre = meeting ? frame.size.height - MEETING_BOTTOM : roundf(frame.size.height / 2) + 5;
    button = [[UIControl alloc] initWithFrame:CGRectMake(roundf((frame.size.width - side) / 2), centre - side / 2, side, side)];
    CGRect disc = CGRectMake(REACH, REACH, circle, circle);
    initialLabel = [[UILabel alloc] initWithFrame:disc];
    initialLabel.font = [UIFont boldSystemFontOfSize:meeting ? 56 : 88];
    initialLabel.textAlignment = UITextAlignmentCenter;
    initialLabel.textColor = [UIColor colorWithRed:0.9f green:0.945f blue:0.984f alpha:1];
    initialLabel.backgroundColor = [UIColor colorWithRed:0.149f green:0.255f blue:0.373f alpha:1];
    pictureView = [[UIImageView alloc] initWithFrame:disc];
    pictureView.contentMode = UIViewContentModeScaleAspectFill;
    for (UIView *view in [NSArray arrayWithObjects:initialLabel, pictureView, nil]) {
      view.layer.cornerRadius = circle / 2;
      view.layer.masksToBounds = YES;
      view.userInteractionEnabled = NO;
      [button addSubview:view];
    }
    [self ringWithColour:meeting ? [ink() colorWithAlphaComponent:0.25f] : [UIColor colorWithRed:0.173f green:0.192f blue:0.239f alpha:1]];
    ring = [[self ringWithColour:meeting ? ink() : amber()] retain];

    words = [[KapsSummonWords alloc] initWithFrame:button.bounds radius:circle / 2 + WORDS_OUT size:meeting ? 11 : 13 gap:meeting ? 1.8f : 2.6f];
    [button addSubview:words];
    if (meeting) {
      plate = [[KapsSummonPlate alloc] initWithFont:[UIFont boldSystemFontOfSize:15]
                                               fill:ink()
                                             stroke:nil
                                               text:[UIColor colorWithRed:1 green:0.953f blue:0.863f alpha:1]];
    } else {
      plate = [[KapsSummonPlate alloc] initWithFont:[UIFont boldSystemFontOfSize:17]
                                               fill:[UIColor colorWithRed:0.071f green:0.082f blue:0.11f alpha:1]
                                             stroke:[UIColor colorWithRed:0.227f green:0.251f blue:0.314f alpha:1]
                                               text:[UIColor whiteColor]];
    }
    [button addSubview:plate];

    [button addTarget:self action:@selector(pressed) forControlEvents:UIControlEventTouchDown];
    [button addTarget:self action:@selector(letGo)
        forControlEvents:UIControlEventTouchUpInside | UIControlEventTouchUpOutside | UIControlEventTouchCancel | UIControlEventTouchDragExit];
    button.isAccessibilityElement = YES;
    [self addSubview:button];

    if (!meeting) { /* the quiet line at the bottom of the page; the meeting screen has no room for one */
      detailLabel = [[UILabel alloc] initWithFrame:CGRectMake(16, frame.size.height - 56, frame.size.width - 32, 20)];
      detailLabel.font = [UIFont systemFontOfSize:15];
      detailLabel.textColor = [UIColor colorWithRed:0.604f green:0.627f blue:0.678f alpha:1];
      detailLabel.backgroundColor = [UIColor clearColor];
      detailLabel.textAlignment = UITextAlignmentCenter;
      detailLabel.adjustsFontSizeToFitWidth = YES;
      detailLabel.minimumFontSize = 12;
      [self addSubview:detailLabel];
    }

    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(refresh) name:KapsServiceDidChangeNotification object:service];
    [self refresh];
#ifdef KAPS_DEV
    int token;
    notify_register_dispatch("dev.kaps.summon.look", &token, dispatch_get_main_queue(), ^(int t) {
      uint64_t look = 0;
      notify_get_state(t, &look);
      dev_look = (int)look;
      [self refresh];
    });
#endif
  }
  return self;
}

- (void)dealloc {
  [[NSNotificationCenter defaultCenter] removeObserver:self];
  [holdTimer invalidate];
  [service release];
  [button release];
  [pictureView release];
  [initialLabel release];
  [ring release];
  [words release];
  [plate release];
  [detailLabel release];
  [super dealloc];
}

- (void)setRing:(CGFloat)end {
  [CATransaction begin];
  [CATransaction setDisableActions:YES];
  ring.strokeEnd = end;
  [CATransaction commit];
}

- (void)refresh {
  kaps_summon_state state = service.state;
  pictureView.image = service.picture;
  initialLabel.text = service.initial;

  /* The name sits on the ring's lower edge and never changes with the state. */
  NSString *name = service.owner;
  CGFloat plateHeight = onMeetingScreen ? 26 : 30;
  CGFloat plateWidth = MIN(ceilf([name sizeWithFont:plate.font].width) + 2 * PLATE_PAD, button.bounds.size.width);
  plate.frame = CGRectMake(roundf((button.bounds.size.width - plateWidth) / 2), REACH + circle + RING_GAP - plateHeight / 2, plateWidth, plateHeight);
  [plate show:name];

  NSString *title, *detail;
  if (service.configured || state == KAPS_SUMMON_ACTIVE) {
    title = service.title;
    detail = service.detail;
  } else {
    title = @"Summon isn't set up";
    detail = @"Add the mqtt lines to kaps.conf.";
  }
#ifdef KAPS_DEV
  if (dev_look >= 1 && dev_look <= 3) {
    kaps_summon stand;
    char text[256];
    kaps_summon_init(&stand);
    kaps_summon_begin(&stand, "00000000000000000000000000000000");
    if (dev_look == 2) kaps_summon_confirmed(&stand, "00000000000000000000000000000000");
    if (dev_look == 3) kaps_summon_give_up(&stand);
    state = kaps_summon_state_of(&stand);
    kaps_summon_title(&stand, [name UTF8String], text, sizeof text);
    title = [NSString stringWithUTF8String:text];
    kaps_summon_detail(&stand, text, sizeof text);
    detail = [NSString stringWithUTF8String:text];
  }
#endif
  BOOL called = state == KAPS_SUMMON_SENDING || state == KAPS_SUMMON_ACTIVE;
  [words show:[title uppercaseString] colour:onMeetingScreen ? ink() : (called ? amber() : pale())];
  detailLabel.text = detail;
  button.accessibilityLabel = title;
  if (holdTimer == nil) [self setRing:called ? 1 : 0];
}

#pragma mark The hold

- (void)pressed {
  if (holdTimer != nil || !service.configured || service.state == KAPS_SUMMON_SENDING || service.state == KAPS_SUMMON_ACTIVE) return;
  holdTimer = [NSTimer scheduledTimerWithTimeInterval:KAPS_SUMMON_HOLD_SECONDS target:self selector:@selector(held) userInfo:nil repeats:NO];
  [self setRing:1];
  CABasicAnimation *fill = [CABasicAnimation animationWithKeyPath:@"strokeEnd"];
  fill.fromValue = [NSNumber numberWithFloat:0];
  fill.toValue = [NSNumber numberWithFloat:1];
  fill.duration = KAPS_SUMMON_HOLD_SECONDS;
  [ring addAnimation:fill forKey:@"fill"];
}

- (void)letGo {
  if (holdTimer == nil) return;
  [holdTimer invalidate];
  holdTimer = nil;
  [ring removeAnimationForKey:@"fill"];
  [self refresh];
}

- (void)held {
  holdTimer = nil;
  [service summonOwner];
  [self refresh];
}

- (void)willMoveToSuperview:(UIView *)next {
  [super willMoveToSuperview:next];
  if (next != nil) return;
  [self letGo];
  [service forgetFailure];
}

@end
