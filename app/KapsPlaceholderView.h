#import <UIKit/UIKit.h>

/* A full-screen page with a title and a line of explanation, for pages that
 * have no content yet. */
@interface KapsPlaceholderView : UIView

- (id)initWithFrame:(CGRect)frame title:(NSString *)title detail:(NSString *)detail;

@end
