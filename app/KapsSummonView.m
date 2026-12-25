#import "KapsSummonView.h"

#import "KapsSummonService.h"

#define CIRCLE 220 /* the picture; the ring runs just outside it */
#define RING_WIDTH 6
#define RING_GAP 6
#define TOP 76

static UIColor *amber(void) { return [UIColor colorWithRed:1 green:0.584f blue:0 alpha:1]; }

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
  CGFloat side = CIRCLE + 2 * RING_GAP + RING_WIDTH;
  CAShapeLayer *layer = [CAShapeLayer layer];
  layer.frame = CGRectMake((CIRCLE - side) / 2, (CIRCLE - side) / 2, side, side);
  layer.path = [UIBezierPath bezierPathWithArcCenter:CGPointMake(side / 2, side / 2) radius:side / 2 startAngle:(CGFloat)-M_PI_2
                                            endAngle:(CGFloat)(1.5 * M_PI) clockwise:YES].CGPath;
  layer.fillColor = NULL;
  layer.strokeColor = colour.CGColor;
  layer.lineWidth = RING_WIDTH;
  [button.layer addSublayer:layer];
  return layer;
}

- (id)initWithFrame:(CGRect)frame service:(KapsSummonService *)aService {
  if ((self = [super initWithFrame:frame])) {
    service = [aService retain];
    self.backgroundColor = [UIColor colorWithWhite:0.08f alpha:1];

    button = [[UIControl alloc] initWithFrame:CGRectMake((frame.size.width - CIRCLE) / 2, TOP, CIRCLE, CIRCLE)];
    CGRect circle = CGRectMake(0, 0, CIRCLE, CIRCLE);
    initialLabel = [[UILabel alloc] initWithFrame:circle];
    initialLabel.font = [UIFont boldSystemFontOfSize:96];
    initialLabel.textAlignment = UITextAlignmentCenter;
    initialLabel.textColor = [UIColor colorWithRed:0.9f green:0.945f blue:0.984f alpha:1];
    initialLabel.backgroundColor = [UIColor colorWithRed:0.149f green:0.255f blue:0.373f alpha:1];
    pictureView = [[UIImageView alloc] initWithFrame:circle];
    pictureView.contentMode = UIViewContentModeScaleAspectFill;
    for (UIView *view in [NSArray arrayWithObjects:initialLabel, pictureView, nil]) {
      view.layer.cornerRadius = CIRCLE / 2;
      view.layer.masksToBounds = YES;
      view.userInteractionEnabled = NO;
      [button addSubview:view];
    }
    [self ringWithColour:[UIColor colorWithWhite:0.25f alpha:1]];
    ring = [[self ringWithColour:amber()] retain];
    [button addTarget:self action:@selector(pressed) forControlEvents:UIControlEventTouchDown];
    [button addTarget:self action:@selector(letGo)
        forControlEvents:UIControlEventTouchUpInside | UIControlEventTouchUpOutside | UIControlEventTouchCancel | UIControlEventTouchDragExit];
    button.isAccessibilityElement = YES;
    [self addSubview:button];

    titleLabel = [[self labelAt:TOP + CIRCLE + 36 height:30 font:[UIFont boldSystemFontOfSize:24]] retain];
    detailLabel = [[self labelAt:TOP + CIRCLE + 70 height:24 font:[UIFont systemFontOfSize:16]] retain];
    detailLabel.textColor = [UIColor colorWithWhite:0.7f alpha:1];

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
    detailLabel.text = service.detail;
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
