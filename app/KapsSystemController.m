#import "KapsSystemController.h"

#import "KapsPowerController.h"
#import "KapsSettingsController.h"
#import "KapsWallpapers.h"

enum { ROW_WALLPAPERS, ROW_SETTINGS, ROW_POWER, ROW_COUNT };

static NSString *row_title(NSInteger row) {
  switch (row) {
    case ROW_WALLPAPERS: return @"Wallpapers";
    case ROW_SETTINGS: return @"Settings";
    case ROW_POWER: return @"Power";
  }
  return nil;
}

/* The list of sections. */
@interface KapsSystemListController : UITableViewController {
  KapsPower *power;
  KapsCoreServices *services;
}
- (id)initWithPower:(KapsPower *)power services:(KapsCoreServices *)services;
@end

@implementation KapsSystemListController

- (id)initWithPower:(KapsPower *)aPower services:(KapsCoreServices *)coreServices {
  if ((self = [super initWithStyle:UITableViewStyleGrouped])) {
    power = [aPower retain];
    services = [coreServices retain];
    self.title = @"System";
  }
  return self;
}

- (void)dealloc {
  [power release];
  [services release];
  [super dealloc];
}

- (void)viewDidLoad {
  [super viewDidLoad];
  /* The list fits on screen; without scrolling, a swipe up returns to Home. */
  self.tableView.scrollEnabled = NO;
}

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
  return ROW_COUNT;
}

- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)indexPath {
  UITableViewCell *cell = [tableView dequeueReusableCellWithIdentifier:@"row"];
  if (cell == nil) {
    cell = [[[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:@"row"] autorelease];
  }
  cell.textLabel.text = row_title(indexPath.row);
  cell.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
  return cell;
}

- (NSString *)tableView:(UITableView *)tableView titleForFooterInSection:(NSInteger)section {
  return @"Swipe up to go back to Home.";
}

- (void)tableView:(UITableView *)tableView didSelectRowAtIndexPath:(NSIndexPath *)indexPath {
  UIViewController *next = nil;
  if (indexPath.row == ROW_SETTINGS) next = [[[KapsSettingsController alloc] initWithServices:services] autorelease];
  if (indexPath.row == ROW_WALLPAPERS) next = [[[KapsWallpapersController alloc] init] autorelease];
  if (indexPath.row == ROW_POWER) next = [[[KapsPowerController alloc] initWithPower:power] autorelease];
  if (next != nil) [self.navigationController pushViewController:next animated:YES];
}

@end

@implementation KapsSystemController

- (id)initWithPower:(KapsPower *)power services:(KapsCoreServices *)services {
  if ((self = [super init])) {
    KapsSystemListController *list =
        [[[KapsSystemListController alloc] initWithPower:power services:services] autorelease];
    navigation = [[UINavigationController alloc] initWithRootViewController:list];
    navigation.navigationBar.barStyle = UIBarStyleBlack;
  }
  return self;
}

- (void)dealloc {
  [navigation release];
  [super dealloc];
}

- (UIView *)view {
  return navigation.view;
}

- (void)showList {
  [navigation popToRootViewControllerAnimated:NO];
}

/* iOS 4 doesn't pass appearance calls to a navigation controller added by hand. */
- (void)willAppear {
  [navigation viewWillAppear:NO];
}

@end
