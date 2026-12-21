#import "KapsWeatherController.h"

#import "KapsWeatherService.h"

#include <math.h>
#include <time.h>

#include "weather_codes.h"

enum { SECTION_RESULTS, SECTION_CITY, SECTION_STATUS, SECTION_COUNT };
enum { ROW_CITY, ROW_UNITS, ROW_NOW, ROW_FEELS, ROW_WIND, CITY_ROWS };
enum { ROW_UPDATED, ROW_REFRESH, STATUS_ROWS };

static NSString *utf8(const char *text) { return [NSString stringWithUTF8String:text]; }

/* "4°C", or "--" if missing, in the chosen units. */
static NSString *degrees(double celsius, kaps_units units) {
  if (!kaps_om_has(celsius)) return [@"--" stringByAppendingString:utf8(kaps_weather_temperature_unit(units))];
  return [NSString stringWithFormat:@"%ld%@", lround(kaps_weather_temperature(celsius, units)),
                                    utf8(kaps_weather_temperature_unit(units))];
}

/* The current reading's rows: "4°C Partly cloudy", "-2°C", "25 km/h". */
static NSString *current_text(const kaps_forecast *f, kaps_units units, NSInteger row) {
  if (f == NULL) return row == 0 ? @"No forecast yet" : @"--";
  const kaps_om_current *c = &f->current;
  if (row == 0) return [NSString stringWithFormat:@"%@ %@", degrees(c->temperature, units), utf8(kaps_weather_code_text(c->weather_code))];
  if (row == 1) return degrees(c->apparent_temperature, units);
  if (!kaps_om_has(c->wind_speed)) return @"--";
  return [NSString stringWithFormat:@"%ld %@", lround(kaps_weather_speed(c->wind_speed, units)), utf8(kaps_weather_speed_unit(units))];
}

@interface KapsWeatherController ()
- (void)serviceChanged:(NSNotification *)note;
- (void)unitsChanged:(UISegmentedControl *)control;
@end

@implementation KapsWeatherController

- (id)initWithService:(KapsWeatherService *)aService {
  if ((self = [super initWithStyle:UITableViewStyleGrouped])) {
    service = [aService retain];
    self.title = @"Weather";
    [[NSNotificationCenter defaultCenter] addObserver:self
                                             selector:@selector(serviceChanged:)
                                                 name:KapsServiceDidChangeNotification
                                               object:service];
  }
  return self;
}

- (void)dealloc {
  [[NSNotificationCenter defaultCenter] removeObserver:self];
  searchBar.delegate = nil;
  [searchBar release];
  [results release];
  [searchError release];
  [service release];
  [super dealloc];
}

- (void)viewDidLoad {
  [super viewDidLoad];
  searchBar = [[UISearchBar alloc] initWithFrame:CGRectMake(0, 0, self.view.bounds.size.width, 44)];
  searchBar.placeholder = @"Search for a city";
  searchBar.barStyle = UIBarStyleBlack;
  searchBar.autocorrectionType = UITextAutocorrectionTypeNo;
  searchBar.delegate = self;
  self.tableView.tableHeaderView = searchBar;
}

- (void)viewWillAppear:(BOOL)animated {
  [super viewWillAppear:animated];
  [self.tableView reloadData];
}

- (void)serviceChanged:(NSNotification *)note {
  [self.tableView reloadData];
}

#pragma mark Search

- (void)searchBarSearchButtonClicked:(UISearchBar *)bar {
  NSString *text = [bar.text stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
  if ([text length] == 0 || searching) return;
  [bar resignFirstResponder];
  searching = YES;
  [searchError release];
  searchError = nil;
  [self.tableView reloadData];
  [service search:text
       completion:^(NSArray *places, NSString *error) {
         searching = NO;
         [results release];
         results = [places retain];
         searchError = [error copy];
         [self.tableView reloadData];
       }];
}

- (void)searchBarCancelButtonClicked:(UISearchBar *)bar {
  [bar resignFirstResponder];
}

#pragma mark Table

- (NSInteger)numberOfSectionsInTableView:(UITableView *)tableView {
  return SECTION_COUNT;
}

/* The results section shows the matches, or one row saying what happened. */
- (BOOL)resultsHaveMessage {
  return searching || searchError != nil || (results != nil && [results count] == 0);
}

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
  if (section == SECTION_RESULTS) return [self resultsHaveMessage] ? 1 : [results count];
  if (section == SECTION_CITY) return CITY_ROWS;
  return STATUS_ROWS;
}

- (NSString *)tableView:(UITableView *)tableView titleForHeaderInSection:(NSInteger)section {
  if (section == SECTION_RESULTS && ([results count] > 0 || [self resultsHaveMessage])) return @"Tap a city to use it";
  return nil;
}

- (NSString *)tableView:(UITableView *)tableView titleForFooterInSection:(NSInteger)section {
  if (section == SECTION_STATUS) return @"Updates every 30 minutes while Kaps is open. Data from Open-Meteo.";
  return nil;
}

- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)indexPath {
  UITableViewCellStyle style = indexPath.section == SECTION_RESULTS ? UITableViewCellStyleSubtitle : UITableViewCellStyleValue1;
  UITableViewCell *cell = [[[UITableViewCell alloc] initWithStyle:style reuseIdentifier:nil] autorelease];
  cell.selectionStyle = UITableViewCellSelectionStyleNone;

  if (indexPath.section == SECTION_RESULTS) {
    if ([self resultsHaveMessage]) {
      cell.textLabel.text = searching ? @"Searching\u2026" : (searchError ? @"Search failed" : @"No matches");
      cell.detailTextLabel.text = searchError;
      cell.textLabel.textColor = [UIColor grayColor];
      return cell;
    }
    NSDictionary *p = [results objectAtIndex:indexPath.row];
    cell.textLabel.text = [p objectForKey:KapsWeatherPlaceName];
    cell.detailTextLabel.text = [p objectForKey:KapsWeatherPlaceLabel];
    cell.selectionStyle = UITableViewCellSelectionStyleBlue;
    return cell;
  }

  if (indexPath.section == SECTION_CITY) {
    if (indexPath.row == ROW_CITY) {
      cell.textLabel.text = @"City";
      NSString *label = [service.place objectForKey:KapsWeatherPlaceLabel];
      cell.detailTextLabel.text = label ? label : @"Not set";
      cell.detailTextLabel.adjustsFontSizeToFitWidth = YES;
    } else if (indexPath.row == ROW_UNITS) {
      cell.textLabel.text = @"Units";
      UISegmentedControl *control =
          [[[UISegmentedControl alloc] initWithItems:[NSArray arrayWithObjects:@"Metric", @"US", nil]] autorelease];
      control.segmentedControlStyle = UISegmentedControlStyleBar;
      control.selectedSegmentIndex = service.units == KAPS_UNITS_US ? 1 : 0;
      [control addTarget:self action:@selector(unitsChanged:) forControlEvents:UIControlEventValueChanged];
      cell.accessoryView = control;
    } else {
      NSInteger which = indexPath.row - ROW_NOW;
      cell.textLabel.text = which == 0 ? @"Now" : (which == 1 ? @"Feels like" : @"Wind");
      cell.detailTextLabel.text = current_text(service.forecast, service.units, which);
    }
    return cell;
  }

  if (indexPath.row == ROW_UPDATED) {
    if (service.lastError != nil) {
      cell = [[[UITableViewCell alloc] initWithStyle:UITableViewCellStyleSubtitle reuseIdentifier:nil] autorelease];
      cell.selectionStyle = UITableViewCellSelectionStyleNone;
      cell.textLabel.text = @"Last update failed";
      cell.detailTextLabel.text = service.lastError;
      cell.detailTextLabel.numberOfLines = 2;
      cell.detailTextLabel.textColor = [UIColor colorWithRed:0.75f green:0.1f blue:0.1f alpha:1];
    } else {
      cell.textLabel.text = @"Updated";
      if (service.place == nil) {
        cell.detailTextLabel.text = @"No city set";
      } else if (service.forecast == NULL) {
        cell.detailTextLabel.text = @"Not yet";
      } else {
        char age[32];
        kaps_weather_age_text(service.fetched, (long)time(NULL), age, sizeof age);
        cell.detailTextLabel.text = [NSString stringWithUTF8String:age];
      }
    }
  } else {
    BOOL can = service.place != nil && !service.updating;
    cell.textLabel.text = service.updating ? @"Updating\u2026" : @"Refresh now";
    cell.textLabel.textAlignment = UITextAlignmentCenter;
    cell.textLabel.textColor = can ? [UIColor colorWithRed:0.2f green:0.3f blue:0.5f alpha:1] : [UIColor grayColor];
    cell.selectionStyle = can ? UITableViewCellSelectionStyleBlue : UITableViewCellSelectionStyleNone;
  }
  return cell;
}

- (CGFloat)tableView:(UITableView *)tableView heightForRowAtIndexPath:(NSIndexPath *)indexPath {
  if (indexPath.section == SECTION_STATUS && indexPath.row == ROW_UPDATED && service.lastError != nil) return 64;
  return 44;
}

- (NSIndexPath *)tableView:(UITableView *)tableView willSelectRowAtIndexPath:(NSIndexPath *)indexPath {
  if (indexPath.section == SECTION_RESULTS && ![self resultsHaveMessage]) return indexPath;
  if (indexPath.section == SECTION_STATUS && indexPath.row == ROW_REFRESH && service.place != nil && !service.updating) {
    return indexPath;
  }
  return nil;
}

- (void)tableView:(UITableView *)tableView didSelectRowAtIndexPath:(NSIndexPath *)indexPath {
  [tableView deselectRowAtIndexPath:indexPath animated:YES];
  if (indexPath.section == SECTION_RESULTS) {
    NSDictionary *chosen = [[[results objectAtIndex:indexPath.row] retain] autorelease];
    [results release];
    results = nil;
    searchBar.text = nil;
    [service choosePlace:chosen];
  } else {
    [service refreshNow];
  }
  [tableView reloadData];
}

- (void)unitsChanged:(UISegmentedControl *)control {
  service.units = control.selectedSegmentIndex == 1 ? KAPS_UNITS_US : KAPS_UNITS_METRIC;
}

@end
