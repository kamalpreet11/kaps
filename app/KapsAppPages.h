#import <UIKit/UIKit.h>

@class KapsCoreServices;

/* Builds the page for an app in one of the slots beside Home. Apps are
 * registered by id in lib/kaps/slots.c; register the app's view here too. */
@interface KapsAppPages : NSObject

+ (UIView *)viewForAppId:(const char *)appId frame:(CGRect)frame services:(KapsCoreServices *)services;

@end
