#import "KapsPlaceholderView.h"

@implementation KapsPlaceholderView

- (id)initWithFrame:(CGRect)frame title:(NSString *)title detail:(NSString *)detail {
  if ((self = [super initWithFrame:frame])) {
    self.backgroundColor = [UIColor colorWithWhite:0.08f alpha:1];
    CGFloat width = frame.size.width;

    UILabel *titleLabel = [[[UILabel alloc] initWithFrame:CGRectMake(20, 180, width - 40, 40)] autorelease];
    titleLabel.text = title;
    titleLabel.font = [UIFont boldSystemFontOfSize:26];
    titleLabel.textColor = [UIColor whiteColor];
    titleLabel.backgroundColor = [UIColor clearColor];
    titleLabel.textAlignment = UITextAlignmentCenter;
    [self addSubview:titleLabel];

    UILabel *detailLabel = [[[UILabel alloc] initWithFrame:CGRectMake(20, 225, width - 40, 60)] autorelease];
    detailLabel.text = detail;
    detailLabel.font = [UIFont systemFontOfSize:16];
    detailLabel.textColor = [UIColor colorWithWhite:0.7f alpha:1];
    detailLabel.backgroundColor = [UIColor clearColor];
    detailLabel.textAlignment = UITextAlignmentCenter;
    detailLabel.numberOfLines = 0;
    [self addSubview:detailLabel];
  }
  return self;
}

@end
