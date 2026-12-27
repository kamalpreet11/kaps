#import "KapsCityPicker.h"

#import "KapsWeatherService.h"

#define BAR_HEIGHT 44

@implementation KapsCityPicker

- (id)initWithFrame:(CGRect)frame
              title:(NSString *)title
            weather:(KapsWeatherService *)aWeather
         completion:(void (^)(NSDictionary *place))aCompletion {
  if ((self = [super initWithFrame:frame])) {
    weather = [aWeather retain];
    completion = [aCompletion copy];
    self.backgroundColor = [UIColor colorWithRed:0.043f green:0.051f blue:0.071f alpha:1];
    CGFloat width = frame.size.width;

    UIView *bar = [[[UIView alloc] initWithFrame:CGRectMake(0, 0, width, BAR_HEIGHT)] autorelease];
    bar.backgroundColor = [UIColor colorWithRed:0.09f green:0.102f blue:0.133f alpha:1];
    bar.autoresizingMask = UIViewAutoresizingFlexibleWidth;
    UILabel *label = [[[UILabel alloc] initWithFrame:CGRectMake(12, 0, width - 100, BAR_HEIGHT)] autorelease];
    label.text = title;
    label.font = [UIFont boldSystemFontOfSize:17];
    label.textColor = [UIColor whiteColor];
    label.backgroundColor = [UIColor clearColor];
    [bar addSubview:label];
    UIButton *cancel = [UIButton buttonWithType:UIButtonTypeCustom];
    cancel.frame = CGRectMake(width - 84, 0, 84, BAR_HEIGHT);
    cancel.titleLabel.font = [UIFont systemFontOfSize:16];
    [cancel setTitle:@"Cancel" forState:UIControlStateNormal];
    [cancel setTitleColor:[UIColor colorWithRed:0.345f green:0.682f blue:1 alpha:1] forState:UIControlStateNormal];
    [cancel addTarget:self action:@selector(cancelled) forControlEvents:UIControlEventTouchUpInside];
    [bar addSubview:cancel];
    [self addSubview:bar];

    searchBar = [[UISearchBar alloc] initWithFrame:CGRectMake(0, BAR_HEIGHT, width, 44)];
    searchBar.placeholder = @"Search for a city";
    searchBar.barStyle = UIBarStyleBlack;
    searchBar.autocorrectionType = UITextAutocorrectionTypeNo;
    searchBar.delegate = self;
    [self addSubview:searchBar];

    table = [[UITableView alloc] initWithFrame:CGRectMake(0, BAR_HEIGHT + 44, width, frame.size.height - BAR_HEIGHT - 44)
                                         style:UITableViewStylePlain];
    table.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    table.backgroundColor = self.backgroundColor;
    table.separatorColor = [UIColor colorWithWhite:0.2f alpha:1];
    table.dataSource = self;
    table.delegate = self;
    [self addSubview:table];
  }
  return self;
}

- (void)dealloc {
  searchBar.delegate = nil;
  table.dataSource = nil;
  table.delegate = nil;
  [weather release];
  [completion release];
  [searchBar release];
  [table release];
  [results release];
  [message release];
  [super dealloc];
}

/* The keyboard comes up as the picker appears. */
- (void)didMoveToWindow {
  [super didMoveToWindow];
  if (self.window != nil) [searchBar becomeFirstResponder];
}

- (void)setMessage:(NSString *)text {
  [message autorelease];
  message = [text copy];
}

- (void)finish:(NSDictionary *)place {
  [searchBar resignFirstResponder];
  asked++;
  void (^done)(NSDictionary *) = [[completion retain] autorelease];
  [[self retain] autorelease]; /* the owner removes the picker inside the block */
  done(place);
}

- (void)cancelled {
  [self finish:nil];
}

- (void)searchBarSearchButtonClicked:(UISearchBar *)bar {
  NSString *text = [bar.text stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
  if ([text length] == 0) return;
  [bar resignFirstResponder];
  [results release];
  results = nil;
  [self setMessage:@"Searching…"];
  [table reloadData];
  NSUInteger search = ++asked;
  [weather search:text
       completion:^(NSArray *places, NSString *error) {
         if (search != asked) return;
         [results release];
         results = [places retain];
         [self setMessage:error ? error : [places count] == 0 ? @"No city by that name." : nil];
         [table reloadData];
#ifdef KAPS_DEV
         if (takeFirst && [results count]) [self performSelector:@selector(developerChoose) withObject:nil afterDelay:6];
#endif
       }];
}

#ifdef KAPS_DEV
- (void)developerSearch:(NSString *)text {
  takeFirst = YES;
  searchBar.text = text;
  [self searchBarSearchButtonClicked:searchBar];
}

- (void)developerChoose {
  if (self.superview != nil && [results count]) [self finish:[results objectAtIndex:0]];
}
#endif

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
  return message ? 1 : [results count];
}

- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)indexPath {
  UITableViewCell *cell = [tableView dequeueReusableCellWithIdentifier:@"city"];
  if (cell == nil) {
    cell = [[[UITableViewCell alloc] initWithStyle:UITableViewCellStyleSubtitle reuseIdentifier:@"city"] autorelease];
    cell.textLabel.textColor = [UIColor whiteColor];
    cell.detailTextLabel.textColor = [UIColor colorWithWhite:0.62f alpha:1];
    cell.selectionStyle = UITableViewCellSelectionStyleGray;
  }
  if (message) {
    cell.textLabel.text = message;
    cell.textLabel.font = [UIFont systemFontOfSize:15];
    cell.detailTextLabel.text = nil;
  } else {
    NSDictionary *place = [results objectAtIndex:indexPath.row];
    cell.textLabel.text = [place objectForKey:KapsWeatherPlaceName];
    cell.textLabel.font = [UIFont boldSystemFontOfSize:17];
    cell.detailTextLabel.text = [place objectForKey:KapsWeatherPlaceLabel];
  }
  return cell;
}

- (void)tableView:(UITableView *)tableView willDisplayCell:(UITableViewCell *)cell forRowAtIndexPath:(NSIndexPath *)indexPath {
  cell.backgroundColor = self.backgroundColor;
}

- (void)tableView:(UITableView *)tableView didSelectRowAtIndexPath:(NSIndexPath *)indexPath {
  if (message || (NSUInteger)indexPath.row >= [results count]) return;
  [self finish:[results objectAtIndex:indexPath.row]];
}

@end
