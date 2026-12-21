#import "KapsNetworkController.h"

#import "KapsNetworkService.h"

enum { SECTION_ENDPOINTS, SECTION_CHECK, SECTION_COUNT };

/* "TLSv1.3 · 1.5 s", "Checking…", or the error's short code. */
static NSString *summary(KapsNetworkCheck *check) {
  if (check.checking) return @"Checking…";
  if (check.errorCode == nil) return @"Not checked";
  if ([check.errorCode isEqualToString:@"ok"]) {
    return [NSString stringWithFormat:@"%@ · %.1f s", check.tlsVersion, check.elapsedMs / 1000.0];
  }
  return @"Failed";
}

@implementation KapsNetworkController

- (id)initWithService:(KapsNetworkService *)aService {
  if ((self = [super initWithStyle:UITableViewStyleGrouped])) {
    service = [aService retain];
    self.title = @"Network";
    [[NSNotificationCenter defaultCenter] addObserver:self
                                             selector:@selector(serviceChanged:)
                                                 name:KapsServiceDidChangeNotification
                                               object:service];
  }
  return self;
}

- (void)dealloc {
  [[NSNotificationCenter defaultCenter] removeObserver:self];
  [service release];
  [super dealloc];
}

- (void)viewDidLoad {
  [super viewDidLoad];
  self.tableView.scrollEnabled = NO;
}

- (void)viewDidAppear:(BOOL)animated {
  [super viewDidAppear:animated];
  [service checkAll];
}

- (void)serviceChanged:(NSNotification *)note {
  [self.tableView reloadData];
}

- (NSInteger)numberOfSectionsInTableView:(UITableView *)tableView {
  return SECTION_COUNT;
}

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
  return section == SECTION_ENDPOINTS ? (NSInteger)[service.checks count] : 1;
}

- (CGFloat)tableView:(UITableView *)tableView heightForRowAtIndexPath:(NSIndexPath *)indexPath {
  return indexPath.section == SECTION_ENDPOINTS ? 58 : 44;
}

- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)indexPath {
  if (indexPath.section == SECTION_CHECK) {
    UITableViewCell *cell = [[[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil] autorelease];
    cell.textLabel.text = service.checking ? @"Checking…" : @"Check now";
    cell.textLabel.textAlignment = UITextAlignmentCenter;
    cell.textLabel.textColor = service.checking ? [UIColor grayColor] : [UIColor colorWithRed:0.2f green:0.3f blue:0.5f alpha:1];
    cell.selectionStyle = service.checking ? UITableViewCellSelectionStyleNone : UITableViewCellSelectionStyleBlue;
    return cell;
  }
  KapsNetworkCheck *check = [service.checks objectAtIndex:indexPath.row];
  UITableViewCell *cell = [[[UITableViewCell alloc] initWithStyle:UITableViewCellStyleSubtitle reuseIdentifier:nil] autorelease];
  cell.selectionStyle = UITableViewCellSelectionStyleNone;
  cell.textLabel.text = check.usesClientCert ? [check.name stringByAppendingString:@" (certificate)"] : check.name;
  BOOL ok = [check.errorCode isEqualToString:@"ok"];
  cell.detailTextLabel.text = ok || check.errorCode == nil || check.checking ? check.url : check.message;
  cell.detailTextLabel.numberOfLines = 2;
  cell.detailTextLabel.font = [UIFont systemFontOfSize:12];
  cell.detailTextLabel.textColor = ok || check.errorCode == nil ? [UIColor grayColor] : [UIColor colorWithRed:0.75f green:0.1f blue:0.1f alpha:1];
  UILabel *state = [[[UILabel alloc] initWithFrame:CGRectMake(0, 0, 110, 20)] autorelease];
  state.text = summary(check);
  state.textAlignment = UITextAlignmentRight;
  state.font = [UIFont boldSystemFontOfSize:13];
  state.backgroundColor = [UIColor clearColor];
  state.textColor = ok ? [UIColor colorWithRed:0.1f green:0.5f blue:0.2f alpha:1] : [UIColor darkGrayColor];
  cell.accessoryView = state;
  return cell;
}

- (NSString *)tableView:(UITableView *)tableView titleForFooterInSection:(NSInteger)section {
  if (section != SECTION_ENDPOINTS || service.lastChecked == nil) return nil;
  NSDateFormatter *format = [[[NSDateFormatter alloc] init] autorelease];
  format.dateStyle = NSDateFormatterShortStyle;
  format.timeStyle = NSDateFormatterShortStyle;
  return [NSString stringWithFormat:@"Last checked %@", [format stringFromDate:service.lastChecked]];
}

- (NSIndexPath *)tableView:(UITableView *)tableView willSelectRowAtIndexPath:(NSIndexPath *)indexPath {
  return indexPath.section == SECTION_CHECK && !service.checking ? indexPath : nil;
}

- (void)tableView:(UITableView *)tableView didSelectRowAtIndexPath:(NSIndexPath *)indexPath {
  [tableView deselectRowAtIndexPath:indexPath animated:YES];
  [service checkAll];
}

@end
