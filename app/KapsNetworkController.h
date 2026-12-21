#import <UIKit/UIKit.h>

@class KapsNetworkService;

/* System > Settings > Network: each endpoint's latest TLS check, and Check now. */
@interface KapsNetworkController : UITableViewController {
  KapsNetworkService *service;
}
- (id)initWithService:(KapsNetworkService *)service;
@end
