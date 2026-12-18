#import "KapsAppDelegate.h"

#include "version.h"

@implementation KapsAppDelegate

- (BOOL)application:(UIApplication *)application didFinishLaunchingWithOptions:(NSDictionary *)options {
  window = [[UIWindow alloc] initWithFrame:[[UIScreen mainScreen] bounds]];
  window.backgroundColor = [UIColor blackColor];

  UILabel *label = [[[UILabel alloc] initWithFrame:window.bounds] autorelease];
  label.text = @"Hello from Kaps";
  label.textAlignment = UITextAlignmentCenter;
  label.textColor = [UIColor whiteColor];
  label.backgroundColor = [UIColor clearColor];
  label.font = [UIFont boldSystemFontOfSize:24];
  label.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
  [window addSubview:label];

  NSLog(@"Kaps %s started", kaps_version_string());
  [window makeKeyAndVisible];
  return YES;
}

- (void)dealloc {
  [window release];
  [super dealloc];
}

@end
