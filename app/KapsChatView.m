#import "KapsChatView.h"

#import <QuartzCore/QuartzCore.h>

#import "KapsChatService.h"

#define TITLE_HEIGHT 44
#define BAR_PADDING 6
#define BOX_MIN 34
#define BOX_MAX 90
#define SEND_WIDTH 58
#define TEXT_WIDTH 226
#define PAD_X 11
#define PAD_Y 7
#define GAP 6
#define STATUS_HEIGHT 16

static UIFont *text_font(void) { return [UIFont systemFontOfSize:16]; }
static UIFont *small_font(void) { return [UIFont systemFontOfSize:12]; }

/* One row, drawn in a single pass so long chats scroll well on the iPod. */
@interface KapsChatRow : UIView {
  NSString *text;
  NSString *status;
  kaps_chat_from from;
  CGSize size;
}
- (void)setText:(NSString *)text from:(kaps_chat_from)from status:(NSString *)status size:(CGSize)size;
@end

@implementation KapsChatRow

- (void)dealloc {
  [text release];
  [status release];
  [super dealloc];
}

- (void)setText:(NSString *)newText from:(kaps_chat_from)newFrom status:(NSString *)newStatus size:(CGSize)newSize {
  [text autorelease];
  [status autorelease];
  text = [newText copy];
  status = [newStatus copy];
  from = newFrom;
  size = newSize;
  self.accessibilityLabel = status ? [NSString stringWithFormat:@"%@, %@", text, status] : text;
  [self setNeedsDisplay];
}

- (void)drawRect:(CGRect)rect {
  CGFloat width = self.bounds.size.width;
  if (from == KAPS_CHAT_NOTE) {
    [[UIColor colorWithWhite:0.6f alpha:1] set];
    [text drawInRect:CGRectMake(20, GAP, width - 40, size.height)
            withFont:small_font()
       lineBreakMode:UILineBreakModeWordWrap
           alignment:UITextAlignmentCenter];
    return;
  }
  BOOL mine = from == KAPS_CHAT_ME;
  CGFloat bubble = size.width + 2 * PAD_X;
  CGRect frame = CGRectMake(mine ? width - bubble - 8 : 8, GAP / 2, bubble, size.height + 2 * PAD_Y);
  [(mine ? [UIColor colorWithRed:0.13f green:0.42f blue:0.85f alpha:1] : [UIColor colorWithWhite:0.22f alpha:1]) set];
  [[UIBezierPath bezierPathWithRoundedRect:frame cornerRadius:14] fill];
  [[UIColor whiteColor] set];
  [text drawInRect:CGRectMake(frame.origin.x + PAD_X, frame.origin.y + PAD_Y, size.width, size.height)
          withFont:text_font()
     lineBreakMode:UILineBreakModeWordWrap
         alignment:UITextAlignmentLeft];
  if (status) {
    [[UIColor colorWithWhite:0.6f alpha:1] set];
    [status drawInRect:CGRectMake(8, CGRectGetMaxY(frame) + 1, width - 20, STATUS_HEIGHT)
              withFont:small_font()
         lineBreakMode:UILineBreakModeTailTruncation
             alignment:UITextAlignmentRight];
  }
}

@end

/* While editing, iOS 4 adds space under the text and scrolls the first line out
 * of sight. The box grows with its text, so it only scrolls once it is full. */
@interface KapsChatBox : UITextView
@end

@implementation KapsChatBox

- (void)setContentInset:(UIEdgeInsets)inset {
  [super setContentInset:UIEdgeInsetsZero];
}

- (void)setContentOffset:(CGPoint)offset {
  [super setContentOffset:self.contentSize.height <= BOX_MAX ? CGPointZero : offset];
}

@end

@interface KapsChatView ()
- (void)serviceChanged:(NSNotification *)note;
- (void)keyboardMoved:(NSNotification *)note;
- (void)arrange;
- (void)boxChanged;
- (void)scrollToEnd:(BOOL)animated;
- (NSString *)tail;
@end

@implementation KapsChatView

- (id)initWithFrame:(CGRect)frame service:(KapsChatService *)aService {
  if ((self = [super initWithFrame:frame])) {
    service = [aService retain];
    sizes = [[NSMutableDictionary alloc] init];
    UIColor *background = [UIColor colorWithWhite:0.08f alpha:1];
    self.backgroundColor = background;
    self.clipsToBounds = YES;
    CGFloat width = frame.size.width;

    list = [[UITableView alloc] initWithFrame:CGRectZero style:UITableViewStylePlain];
    list.backgroundColor = background;
    list.separatorStyle = UITableViewCellSeparatorStyleNone;
    list.indicatorStyle = UIScrollViewIndicatorStyleWhite;
    list.dataSource = self;
    list.delegate = self;
    [self addSubview:list];

    UIView *title = [[[UIView alloc] initWithFrame:CGRectMake(0, 0, width, TITLE_HEIGHT)] autorelease];
    title.backgroundColor = [UIColor colorWithWhite:0.14f alpha:1];
    UILabel *name = [[[UILabel alloc] initWithFrame:CGRectMake(80, 0, width - 160, TITLE_HEIGHT)] autorelease];
    name.text = @"Kaps";
    name.font = [UIFont boldSystemFontOfSize:18];
    name.textColor = [UIColor whiteColor];
    name.textAlignment = UITextAlignmentCenter;
    name.backgroundColor = title.backgroundColor;
    [title addSubview:name];
    UIButton *fresh = [UIButton buttonWithType:UIButtonTypeCustom];
    fresh.frame = CGRectMake(width - 88, 0, 80, TITLE_HEIGHT);
    fresh.titleLabel.font = [UIFont systemFontOfSize:15];
    fresh.contentHorizontalAlignment = UIControlContentHorizontalAlignmentRight;
    [fresh setTitle:@"New chat" forState:UIControlStateNormal];
    [fresh setTitleColor:[UIColor colorWithRed:0.45f green:0.7f blue:1 alpha:1] forState:UIControlStateNormal];
    [fresh addTarget:self action:@selector(askNewChat) forControlEvents:UIControlEventTouchUpInside];
    [title addSubview:fresh];
    [self addSubview:title];

    bar = [[UIView alloc] initWithFrame:CGRectZero];
    bar.backgroundColor = title.backgroundColor;
    box = [[KapsChatBox alloc] initWithFrame:CGRectMake(8, BAR_PADDING, width - 24 - SEND_WIDTH, BOX_MIN)];
    box.font = text_font();
    box.backgroundColor = [UIColor whiteColor];
    box.layer.cornerRadius = 14;
    box.delegate = self;
    box.scrollsToTop = NO;
    if (service.chat->draft) box.text = [NSString stringWithUTF8String:service.chat->draft];
    [bar addSubview:box];
    hint = [[UILabel alloc] initWithFrame:CGRectMake(17, BAR_PADDING, 150, BOX_MIN)];
    hint.text = @"Message";
    hint.font = text_font();
    hint.textColor = [UIColor grayColor];
    hint.backgroundColor = [UIColor clearColor];
    [bar addSubview:hint];
    send = [[UIButton buttonWithType:UIButtonTypeCustom] retain];
    send.titleLabel.font = [UIFont boldSystemFontOfSize:16];
    [send setTitle:@"Send" forState:UIControlStateNormal];
    [send setTitleColor:[UIColor colorWithRed:0.45f green:0.7f blue:1 alpha:1] forState:UIControlStateNormal];
    [send setTitleColor:[UIColor colorWithWhite:0.4f alpha:1] forState:UIControlStateDisabled];
    [send addTarget:self action:@selector(sendTapped) forControlEvents:UIControlEventTouchUpInside];
    [bar addSubview:send];
    [self addSubview:bar];

    NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
    [center addObserver:self selector:@selector(serviceChanged:) name:KapsServiceDidChangeNotification object:service];
    [center addObserver:self selector:@selector(keyboardMoved:) name:UIKeyboardWillShowNotification object:nil];
    [center addObserver:self selector:@selector(keyboardMoved:) name:UIKeyboardWillHideNotification object:nil];
    [center addObserver:self selector:@selector(saveDraft) name:UIApplicationWillResignActiveNotification object:nil];
    [self boxChanged];
    [list reloadData];
    [self scrollToEnd:NO];
  }
  return self;
}

- (void)dealloc {
  [[NSNotificationCenter defaultCenter] removeObserver:self];
  list.dataSource = nil;
  list.delegate = nil;
  box.delegate = nil;
  [list release];
  [bar release];
  [box release];
  [hint release];
  [send release];
  [sizes release];
  [service release];
  [super dealloc];
}

- (BOOL)swipeClosesFrom:(CGPoint)point {
  return point.y < TITLE_HEIGHT;
}

#pragma mark Layout

/* The text box sits on the keyboard, or on the bottom edge; the messages fill the rest. */
- (void)arrange {
  CGFloat width = self.bounds.size.width, bottom = self.bounds.size.height - keyboard;
  CGFloat height = MIN(MAX(box.contentSize.height, BOX_MIN), BOX_MAX);
  if ([box.text length] == 0) height = BOX_MIN;
  CGFloat barHeight = height + 2 * BAR_PADDING;
  bar.frame = CGRectMake(0, bottom - barHeight, width, barHeight);
  box.frame = CGRectMake(8, BAR_PADDING, width - 24 - SEND_WIDTH, height);
  send.frame = CGRectMake(width - SEND_WIDTH - 8, barHeight - BOX_MIN - BAR_PADDING, SEND_WIDTH, BOX_MIN);
  list.frame = CGRectMake(0, TITLE_HEIGHT, width, bottom - barHeight - TITLE_HEIGHT);
}

/* The summon banner takes the top of the screen from the page, and gives it back. */
- (void)layoutSubviews {
  [super layoutSubviews];
  [self arrange];
}

- (void)keyboardMoved:(NSNotification *)note {
  if (self.superview == nil && keyboard == 0) return;
  NSDictionary *info = [note userInfo];
  CGRect end = [[info objectForKey:UIKeyboardFrameEndUserInfoKey] CGRectValue];
  keyboard = [[note name] isEqualToString:UIKeyboardWillShowNotification] ? end.size.height : 0;
  [UIView beginAnimations:nil context:NULL];
  [UIView setAnimationDuration:[[info objectForKey:UIKeyboardAnimationDurationUserInfoKey] doubleValue]];
  [UIView setAnimationCurve:[[info objectForKey:UIKeyboardAnimationCurveUserInfoKey] intValue]];
  [self arrange];
  [UIView commitAnimations];
  if (keyboard > 0) [self scrollToEnd:YES];
}

- (void)scrollToEnd:(BOOL)animated {
  NSInteger rows = [list numberOfRowsInSection:0];
  if (rows == 0) return;
  [list scrollToRowAtIndexPath:[NSIndexPath indexPathForRow:rows - 1 inSection:0]
              atScrollPosition:UITableViewScrollPositionBottom
                      animated:animated];
}

#pragma mark The text box

- (void)boxChanged {
  NSString *typed = [box.text stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]];
  hint.hidden = [box.text length] > 0;
  send.enabled = [typed length] > 0;
  [self arrange];
}

- (void)textViewDidChange:(UITextView *)textView {
  [self boxChanged];
}

- (BOOL)textView:(UITextView *)textView shouldChangeTextInRange:(NSRange)range replacementText:(NSString *)text {
  return [textView.text length] - range.length + [text length] <= KAPS_CHAT_TEXT_MAX;
}

- (void)textViewDidEndEditing:(UITextView *)textView {
  [self saveDraft];
}

- (void)saveDraft {
  [service saveDraft:box.text];
}

- (void)sendTapped {
  if (![service send:box.text]) return;
  box.text = @"";
  [self boxChanged];
}

- (void)askNewChat {
  if (service.chat->count == 0) return;
  UIAlertView *alert = [[[UIAlertView alloc] initWithTitle:@"Start a new chat?"
                                                   message:@"This one is cleared. What Kaps remembers about you stays."
                                                  delegate:self
                                         cancelButtonTitle:@"Cancel"
                                         otherButtonTitles:@"New chat", nil] autorelease];
  [alert show];
}

- (void)alertView:(UIAlertView *)alert clickedButtonAtIndex:(NSInteger)index {
  if (index == [alert cancelButtonIndex]) return;
  [sizes removeAllObjects];
  [service newChat];
  box.text = @"";
  [self boxChanged];
}

#pragma mark The messages

- (void)serviceChanged:(NSNotification *)note {
  [list reloadData];
  [self scrollToEnd:self.superview != nil];
}

/* The last row: what is going on, or what went wrong. */
- (NSString *)tail {
  if (service.thinking) return @"Thinking\u2026";
  if (kaps_chat_has_failed(service.chat)) {
    return [NSString stringWithFormat:@"%@ Tap to retry.", service.problem ? service.problem : @"Not sent."];
  }
  if (service.chat->count > 0) return nil;
  return service.configured ? @"Ask me anything." : @"The agent isn't set up yet. Add the agent lines to kaps.conf on the iPod.";
}

- (NSInteger)tableView:(UITableView *)tableView numberOfRowsInSection:(NSInteger)section {
  return service.chat->count + ([self tail] ? 1 : 0);
}

/* The row's text, sender and status. */
- (NSString *)textForRow:(NSInteger)row from:(kaps_chat_from *)from status:(NSString **)status {
  *status = nil;
  if ((size_t)row >= service.chat->count) {
    *from = KAPS_CHAT_NOTE;
    return [self tail];
  }
  const kaps_chat_message *m = &service.chat->messages[row];
  *from = m->from;
  if (m->state == KAPS_CHAT_WAITING) *status = @"Waiting";
  if (m->state == KAPS_CHAT_FAILED) *status = @"Not sent";
  NSString *text = [NSString stringWithUTF8String:m->text];
  if (text == nil) text = @"";
  return m->from == KAPS_CHAT_NOTE ? [@"Remembered: " stringByAppendingString:text] : text;
}

- (CGSize)sizeOf:(NSString *)text from:(kaps_chat_from)from {
  BOOL note = from == KAPS_CHAT_NOTE;
  NSString *key = note ? [@"note " stringByAppendingString:text] : text;
  NSValue *known = [sizes objectForKey:key];
  if (known) return [known CGSizeValue];
  CGFloat width = note ? self.bounds.size.width - 40 : TEXT_WIDTH;
  CGSize size = [text sizeWithFont:note ? small_font() : text_font()
                 constrainedToSize:CGSizeMake(width, 100000)
                     lineBreakMode:UILineBreakModeWordWrap];
  [sizes setObject:[NSValue valueWithCGSize:size] forKey:key];
  return size;
}

- (CGFloat)tableView:(UITableView *)tableView heightForRowAtIndexPath:(NSIndexPath *)indexPath {
  kaps_chat_from from;
  NSString *status;
  NSString *text = [self textForRow:indexPath.row from:&from status:&status];
  CGFloat height = [self sizeOf:text from:from].height;
  if (from == KAPS_CHAT_NOTE) return height + 2 * GAP;
  return height + 2 * PAD_Y + GAP + (status ? STATUS_HEIGHT : 0);
}

- (UITableViewCell *)tableView:(UITableView *)tableView cellForRowAtIndexPath:(NSIndexPath *)indexPath {
  UITableViewCell *cell = [tableView dequeueReusableCellWithIdentifier:@"row"];
  if (cell == nil) {
    cell = [[[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:@"row"] autorelease];
    cell.selectionStyle = UITableViewCellSelectionStyleNone;
    KapsChatRow *row = [[[KapsChatRow alloc] initWithFrame:cell.contentView.bounds] autorelease];
    row.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    row.contentMode = UIViewContentModeRedraw;
    row.backgroundColor = self.backgroundColor;
    row.isAccessibilityElement = YES;
    row.tag = 1;
    [cell.contentView addSubview:row];
  }
  kaps_chat_from from;
  NSString *status;
  NSString *text = [self textForRow:indexPath.row from:&from status:&status];
  [(KapsChatRow *)[cell.contentView viewWithTag:1] setText:text from:from status:status size:[self sizeOf:text from:from]];
  return cell;
}

- (void)tableView:(UITableView *)tableView didSelectRowAtIndexPath:(NSIndexPath *)indexPath {
  size_t row = (size_t)indexPath.row;
  if (row >= service.chat->count || service.chat->messages[row].state == KAPS_CHAT_FAILED) [service retry];
}

- (void)scrollViewWillBeginDragging:(UIScrollView *)scrollView {
  if (scrollView == list) [box resignFirstResponder];
}

@end
