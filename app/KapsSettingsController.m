#import "KapsSettingsController.h"

#include "redirect.h"
#include "version.h"

enum { SECTION_EXIT, SECTION_ABOUT, SECTION_COUNT };

@implementation KapsSettingsController

- (id)init {
  if ((self = [super initWithStyle:UITableViewStyleGrouped])) self.title = @"Settings";
  return self;
}

- (void)viewDidLoad {
  [super viewDidLoad];
  self.tableView.scrollEnabled = NO;
}

- (NSInteger)numberOfSectionsInTableView:(UITableView *)tableView {
  return SECTION_COUNT;
}

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
  return 1;
}

- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)indexPath {
  UITableViewCell *cell = [[[UITableViewCell alloc] initWithStyle:UITableViewCellStyleValue1
                                                  reuseIdentifier:nil] autorelease];
  if (indexPath.section == SECTION_EXIT) {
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
  return indexPath.section == SECTION_EXIT ? indexPath : nil;
}

- (void)tableView:(UITableView *)tableView didSelectRowAtIndexPath:(NSIndexPath *)indexPath {
  [tableView deselectRowAtIndexPath:indexPath animated:YES];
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
