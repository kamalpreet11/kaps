#import <UIKit/UIKit.h>

@class KapsCoreServices;

/* System > Settings: the core services (Network, Weather), Exit to iOS, and the Kaps version. */
@interface KapsSettingsController : UITableViewController {
  KapsCoreServices *services;
}
- (id)initWithServices:(KapsCoreServices *)services;
@end
