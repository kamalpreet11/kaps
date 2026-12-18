#import "KapsPowerController.h"

#import "KapsPower.h"

enum { SECTION_BATTERY, SECTION_SCREEN, SECTION_DIMMING, SECTION_COUNT };

static UITableViewCell *value_cell(NSString *title) {
  UITableViewCell *cell = [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleValue1 reuseIdentifier:nil];
  cell.textLabel.text = title;
  cell.selectionStyle = UITableViewCellSelectionStyleNone;
  return cell;
}

@interface KapsPowerController ()
- (void)refresh;
@end

@implementation KapsPowerController

- (id)initWithPower:(KapsPower *)aPower {
  if ((self = [super initWithStyle:UITableViewStyleGrouped])) {
    power = [aPower retain];
    self.title = @"Power";

    levelCell = value_cell(@"Battery");
    stateCell = value_cell(@"Power");

    awakeCell = value_cell(@"Stay awake on charger");
    UISwitch *awake = [[[UISwitch alloc] initWithFrame:CGRectZero] autorelease];
    awake.on = power.stayAwakeOnCharger;
    [awake addTarget:self action:@selector(awakeChanged:) forControlEvents:UIControlEventValueChanged];
    awakeCell.accessoryView = awake;

    dimCell = value_cell(@"Dim in the dark");
    UISwitch *dim = [[[UISwitch alloc] initWithFrame:CGRectZero] autorelease];
    dim.on = power.dimInDark;
    [dim addTarget:self action:@selector(dimChanged:) forControlEvents:UIControlEventValueChanged];
    dimCell.accessoryView = dim;

    minimumCell = value_cell(@"Lowest");
    UISlider *minimum = [[[UISlider alloc] initWithFrame:CGRectMake(0, 0, 180, 23)] autorelease];
    minimum.minimumValue = 0.02f;
    minimum.maximumValue = 0.6f;
    minimum.value = power.minimumBrightness;
    [minimum addTarget:self action:@selector(minimumChanged:) forControlEvents:UIControlEventValueChanged];
    minimumCell.accessoryView = minimum;

    lightCell = value_cell(@"Light sensor");

    [[NSNotificationCenter defaultCenter] addObserver:self
                                             selector:@selector(refresh)
                                                 name:KapsPowerDidChangeNotification
                                               object:power];
    [self refresh];
  }
  return self;
}

- (void)dealloc {
  [[NSNotificationCenter defaultCenter] removeObserver:self];
  [power release];
  [levelCell release];
  [stateCell release];
  [awakeCell release];
  [dimCell release];
  [minimumCell release];
  [lightCell release];
  [super dealloc];
}

- (void)viewDidLoad {
  [super viewDidLoad];
  self.tableView.scrollEnabled = NO;
}

- (void)refresh {
  levelCell.detailTextLabel.text = power.batteryText;
  stateCell.detailTextLabel.text = power.chargingText;
  lightCell.detailTextLabel.text = power.lightText;
  [levelCell setNeedsLayout];
  [stateCell setNeedsLayout];
  [lightCell setNeedsLayout];
}

- (void)awakeChanged:(UISwitch *)sender {
  power.stayAwakeOnCharger = sender.on;
}

- (void)dimChanged:(UISwitch *)sender {
  power.dimInDark = sender.on;
}

- (void)minimumChanged:(UISlider *)sender {
  power.minimumBrightness = sender.value;
}

- (NSInteger)numberOfSectionsInTableView:(UITableView *)tableView {
  return SECTION_COUNT;
}

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
  switch (section) {
    case SECTION_BATTERY: return 2;
    case SECTION_SCREEN: return 1;
    case SECTION_DIMMING: return 3;
  }
  return 0;
}

- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)indexPath {
  switch (indexPath.section) {
    case SECTION_BATTERY: return indexPath.row == 0 ? levelCell : stateCell;
    case SECTION_SCREEN: return awakeCell;
    default: return indexPath.row == 0 ? dimCell : indexPath.row == 1 ? minimumCell : lightCell;
  }
}

- (NSString *)tableView:(UITableView *)tableView titleForFooterInSection:(NSInteger)section {
  if (section == SECTION_SCREEN) return @"On battery, iOS Auto-Lock applies.";
  return nil;
}

@end
