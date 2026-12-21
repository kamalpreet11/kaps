#import "KapsSettingsController.h"

#import "KapsNetworkController.h"
#import "KapsNetworkService.h"
#import "KapsWeatherController.h"
#import "KapsWeatherService.h"

#include "redirect.h"
#include "version.h"

enum { SECTION_SERVICES, SECTION_EXIT, SECTION_ABOUT, SECTION_COUNT };
enum { ROW_NETWORK, ROW_WEATHER, SERVICE_ROWS };

@implementation KapsSettingsController

- (id)initWithServices:(KapsCoreServices *)coreServices {
  if ((self = [super initWithStyle:UITableViewStyleGrouped])) {
    services = [coreServices retain];
    self.title = @"Settings";
  }
  return self;
}

- (void)dealloc {
  [services release];
  [super dealloc];
}

- (void)viewDidLoad {
  [super viewDidLoad];
  self.tableView.scrollEnabled = NO;
}

/* The Weather row shows the chosen city. */
- (void)viewWillAppear:(BOOL)animated {
  [super viewWillAppear:animated];
  [self.tableView reloadData];
}

- (NSInteger)numberOfSectionsInTableView:(UITableView *)tableView {
  return SECTION_COUNT;
}

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
  return section == SECTION_SERVICES ? SERVICE_ROWS : 1;
}

- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)indexPath {
  UITableViewCell *cell = [[[UITableViewCell alloc] initWithStyle:UITableViewCellStyleValue1
                                                  reuseIdentifier:nil] autorelease];
  if (indexPath.section == SECTION_SERVICES && indexPath.row == ROW_NETWORK) {
    cell.textLabel.text = @"Network";
    cell.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
  } else if (indexPath.section == SECTION_SERVICES) {
    KapsWeatherService *weather = [services serviceWithId:@"weather"];
    cell.textLabel.text = @"Weather";
    cell.detailTextLabel.text = weather.city ? weather.city : @"Not set";
    cell.accessoryType = UITableViewCellAccessoryDisclosureIndicator;
  } else if (indexPath.section == SECTION_EXIT) {
    cell.textLabel.text = @"Exit to iOS";
    cell.textLabel.textAlignment = UITextAlignmentCenter;
    cell.textLabel.textColor = [UIColor colorWithRed:0.75f green:0.1f blue:0.1f alpha:1];
  } else {
    cell.textLabel.text = @"Version";
    cell.detailTextLabel.text = [NSString stringWithUTF8String:kaps_version_string()];
    cell.selectionStyle = UITableViewCellSelectionStyleNone;
  }
  return cell;
}

- (NSString *)tableView:(UITableView *)tableView titleForFooterInSection:(NSInteger)section {
  if (section == SECTION_EXIT) {
    return @"Shows the iOS home screen, and Home goes there too. Tap the Kaps icon to come back.";
  }
  return nil;
}

- (NSIndexPath *)tableView:(UITableView *)tableView willSelectRowAtIndexPath:(NSIndexPath *)indexPath {
  return indexPath.section == SECTION_ABOUT ? nil : indexPath;
}

- (void)tableView:(UITableView *)tableView didSelectRowAtIndexPath:(NSIndexPath *)indexPath {
  [tableView deselectRowAtIndexPath:indexPath animated:YES];
  if (indexPath.section == SECTION_SERVICES) {
    UIViewController *next;
    if (indexPath.row == ROW_NETWORK) {
      next = [[[KapsNetworkController alloc] initWithService:[services serviceWithId:@"network"]] autorelease];
    } else {
      next = [[[KapsWeatherController alloc] initWithService:[services serviceWithId:@"weather"]] autorelease];
    }
    [self.navigationController pushViewController:next animated:YES];
    return;
  }
  /* Tell the SpringBoard tweak to stop redirecting, then leave. With no
   * redirect, SpringBoard shows its own home screen. */
  CFNotificationCenterPostNotification(CFNotificationCenterGetDarwinNotifyCenter(), CFSTR(KAPS_NOTIFY_EXIT_TO_IOS),
                                       NULL, NULL, true);
  [self performSelector:@selector(leave) withObject:nil afterDelay:0.3];
}

- (void)leave {
  exit(0);
}

@end
