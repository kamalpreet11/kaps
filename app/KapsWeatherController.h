#import <UIKit/UIKit.h>

@class KapsWeatherService;

/* System > Settings > Weather: find and choose the city, the units, the
 * current reading, when it was last updated (or why not), and Refresh now. */
@interface KapsWeatherController : UITableViewController <UISearchBarDelegate> {
  KapsWeatherService *service;
  UISearchBar *searchBar;
  NSArray *results;      /* place dictionaries from the last search */
  NSString *searchError; /* why the last search failed, or nil */
  BOOL searching;
}
- (id)initWithService:(KapsWeatherService *)service;
@end
