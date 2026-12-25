#import <QuartzCore/QuartzCore.h>
#import <UIKit/UIKit.h>

@class KapsSummonService;

/* The Summon page: the owner's picture, held for a second to call them. */
@interface KapsSummonView : UIView {
  KapsSummonService *service;
  UIControl *button;
  UIImageView *pictureView;
  UILabel *initialLabel;
  CAShapeLayer *ring;
  UILabel *titleLabel;
  UILabel *detailLabel;
  NSTimer *holdTimer;
}

- (id)initWithFrame:(CGRect)frame service:(KapsSummonService *)service;

@end
