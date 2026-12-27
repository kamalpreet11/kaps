#import "KapsAppPages.h"

#import "KapsGlanceView.h"
#import "KapsPlaceholderView.h"
#import "KapsServices.h"
#import "KapsSummonView.h"
#include "slots.h"

@implementation KapsAppPages

+ (UIView *)viewForAppId:(const char *)appId frame:(CGRect)frame services:(KapsCoreServices *)services {
  const kaps_app_info *app = kaps_app_lookup(appId);
  /* Register new apps here, by app->id. */
  if (strcmp(app->id, "summon") == 0) {
    return [[[KapsSummonView alloc] initWithFrame:frame service:[services serviceWithId:@"summon"]] autorelease];
  }
  if (strcmp(app->id, "glance") == 0) {
    return [[[KapsGlanceView alloc] initWithFrame:frame services:services] autorelease];
  }
  return [[[KapsPlaceholderView alloc] initWithFrame:frame
                                               title:[NSString stringWithUTF8String:app->title]
                                              detail:@"Apps for this slot come later."] autorelease];
}

@end
