#import <UIKit/UIKit.h>

@class KapsWeatherService;

/* A city search that covers a page: a title bar with Cancel, a search bar and
 * the matches. It searches through the weather service's city search. The
 * block gets the chosen place dictionary, or nil for Cancel; the owner then
 * removes the picker. */
@interface KapsCityPicker : UIView <UISearchBarDelegate, UITableViewDataSource, UITableViewDelegate> {
  KapsWeatherService *weather;
  void (^completion)(NSDictionary *place);
  UISearchBar *searchBar;
  UITableView *table;
  NSArray *results;
  NSString *message; /* what the one message row says, or nil */
  NSUInteger asked;  /* counts searches, so a late answer to an old one is dropped */
#ifdef KAPS_DEV
  BOOL takeFirst;
#endif
}

- (id)initWithFrame:(CGRect)frame
              title:(NSString *)title
            weather:(KapsWeatherService *)weather
         completion:(void (^)(NSDictionary *place))completion;

#ifdef KAPS_DEV
/* Developer builds: searches for `text` and, a few seconds after the matches
 * show, takes the first, standing in for the typing and the tap. */
- (void)developerSearch:(NSString *)text;
#endif

@end
