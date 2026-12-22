#import <UIKit/UIKit.h>

@class KapsChatService;

/* The chat with the agent: a title bar, the messages, and a text box that
 * rises with the keyboard. Shows what KapsChatService holds. */
@interface KapsChatView : UIView <UITableViewDataSource, UITableViewDelegate, UITextViewDelegate, UIAlertViewDelegate> {
  KapsChatService *service;
  UITableView *list;
  UIView *bar;
  UITextView *box;
  UILabel *hint;
  UIButton *send;
  CGFloat keyboard;
  NSMutableDictionary *sizes; /* text -> its size in a bubble */
}

- (id)initWithFrame:(CGRect)frame service:(KapsChatService *)service;

/* Only the title bar closes the page; elsewhere a drag scrolls the messages. */
- (BOOL)swipeClosesFrom:(CGPoint)point;

@end
