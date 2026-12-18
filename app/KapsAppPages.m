#import "KapsAppPages.h"

#import "KapsPlaceholderView.h"
#include "slots.h"

@implementation KapsAppPages

+ (UIView *)viewForAppId:(const char *)appId frame:(CGRect)frame {
  const kaps_app_info *app = kaps_app_lookup(appId);
  /* Register new apps here, by app->id. */
  return [[[KapsPlaceholderView alloc] initWithFrame:frame
                                               title:[NSString stringWithUTF8String:app->title]
                                              detail:@"Apps for this slot come later."] autorelease];
}

@end
