#import <QuartzCore/QuartzCore.h>
#import <UIKit/UIKit.h>

@class KapsSummonPlate;
@class KapsSummonService;
@class KapsSummonWords;

/* The owner's picture, held for a second to call them, with what to do curved
 * round its top and the owner's name on a plate at its lower edge. A hold on
 * the ring, the words or the name counts too. It is the whole Summon page,
 * and in a smaller form the lower part of the meeting screen. */
@interface KapsSummonView : UIView {
  KapsSummonService *service;
  UIControl *button;
  UIImageView *pictureView;
  UILabel *initialLabel;
  CAShapeLayer *ring;
  KapsSummonWords *words; /* "PRESS AND HOLD TO SUMMON", then what happened */
  KapsSummonPlate *plate; /* the owner's name */
  UILabel *detailLabel;   /* the quiet line at the bottom of the page; nil on the meeting screen */
  NSTimer *holdTimer;
  BOOL onMeetingScreen;
  CGFloat circle; /* the picture's size; the ring runs just outside it */
}

- (id)initWithFrame:(CGRect)frame service:(KapsSummonService *)service;
/* The small form: a clear background, dark ink for the amber screen, and no line at the bottom. */
- (id)initWithFrame:(CGRect)frame service:(KapsSummonService *)service onMeetingScreen:(BOOL)onMeetingScreen;

@end
