#import <QuartzCore/QuartzCore.h>
#import <UIKit/UIKit.h>

@class KapsSummonService;

/* The owner's picture, held for a second to call them. It is the whole Summon
 * page, and in a smaller form the lower part of the meeting screen. */
@interface KapsSummonView : UIView {
  KapsSummonService *service;
  UIControl *button;
  UIImageView *pictureView;
  UILabel *initialLabel;
  CAShapeLayer *ring;
  UILabel *titleLabel;
  UILabel *detailLabel;
  NSTimer *holdTimer;
  BOOL onMeetingScreen;
  CGFloat circle; /* the picture's size; the ring runs just outside it */
}

- (id)initWithFrame:(CGRect)frame service:(KapsSummonService *)service;
/* The small form: a clear background, dark ink for the amber screen, and one line under the picture. */
- (id)initWithFrame:(CGRect)frame service:(KapsSummonService *)service onMeetingScreen:(BOOL)onMeetingScreen;

@end
