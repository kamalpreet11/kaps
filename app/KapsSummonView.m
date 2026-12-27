#import "KapsSummonView.h"

#import "KapsSummonService.h"

#define PAGE_CIRCLE 220
#define PAGE_TOP 76
#define MEETING_CIRCLE 116
#define MEETING_TOP 10
#define RING_WIDTH 6
#define RING_GAP 6

static UIColor *amber(void) { return [UIColor colorWithRed:1 green:0.584f blue:0 alpha:1]; }
static UIColor *ink(void) { return [UIColor colorWithRed:0.255f green:0.141f blue:0.008f alpha:1]; }

@interface KapsSummonView ()
- (void)refresh;
- (void)letGo;
@end

@implementation KapsSummonView

- (UILabel *)labelAt:(CGFloat)y height:(CGFloat)height font:(UIFont *)font {
  UILabel *label = [[[UILabel alloc] initWithFrame:CGRectMake(16, y, self.bounds.size.width - 32, height)] autorelease];
  label.font = font;
  label.textColor = [UIColor whiteColor];
  label.backgroundColor = [UIColor clearColor];
  label.textAlignment = UITextAlignmentCenter;
  label.adjustsFontSizeToFitWidth = YES;
  label.minimumFontSize = 12;
  [self addSubview:label];
  return label;
}

- (CAShapeLayer *)ringWithColour:(UIColor *)colour {
  CGFloat side = circle + 2 * RING_GAP + RING_WIDTH;
  CAShapeLayer *layer = [CAShapeLayer layer];
  layer.frame = CGRectMake((circle - side) / 2, (circle - side) / 2, side, side);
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
    CGFloat top = meeting ? MEETING_TOP : PAGE_TOP;
    self.backgroundColor = meeting ? [UIColor clearColor] : [UIColor colorWithWhite:0.08f alpha:1];

    button = [[UIControl alloc] initWithFrame:CGRectMake((frame.size.width - circle) / 2, top, circle, circle)];
    CGRect disc = CGRectMake(0, 0, circle, circle);
    initialLabel = [[UILabel alloc] initWithFrame:disc];
    initialLabel.font = [UIFont boldSystemFontOfSize:meeting ? 52 : 96];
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
    [self ringWithColour:meeting ? [ink() colorWithAlphaComponent:0.25f] : [UIColor colorWithWhite:0.25f alpha:1]];
    ring = [[self ringWithColour:meeting ? ink() : amber()] retain];
    [button addTarget:self action:@selector(pressed) forControlEvents:UIControlEventTouchDown];
    [button addTarget:self action:@selector(letGo)
        forControlEvents:UIControlEventTouchUpInside | UIControlEventTouchUpOutside | UIControlEventTouchCancel | UIControlEventTouchDragExit];
    button.isAccessibilityElement = YES;
    [self addSubview:button];

    titleLabel = [[self labelAt:top + circle + 36 height:30 font:[UIFont boldSystemFontOfSize:24]] retain];
    titleLabel.hidden = meeting;
    detailLabel = [[self labelAt:top + circle + (meeting ? 20 : 70) height:24 font:[UIFont systemFontOfSize:meeting ? 15 : 16]] retain];
    detailLabel.textColor = meeting ? ink() : [UIColor colorWithWhite:0.7f alpha:1];

    [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(refresh) name:KapsServiceDidChangeNotification object:service];
    [self refresh];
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
  [titleLabel release];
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
  if (service.configured || state == KAPS_SUMMON_ACTIVE) {
    titleLabel.text = service.title;
    detailLabel.text = onMeetingScreen ? service.meetingLine : service.detail;
  } else if (onMeetingScreen) {
    titleLabel.text = @"Summon isn't set up";
    detailLabel.text = titleLabel.text;
  } else {
    titleLabel.text = @"Summon isn't set up";
    detailLabel.text = @"Add the mqtt lines to kaps.conf.";
  }
  button.accessibilityLabel = titleLabel.text;
  if (holdTimer == nil) [self setRing:state == KAPS_SUMMON_SENDING || state == KAPS_SUMMON_ACTIVE ? 1 : 0];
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
