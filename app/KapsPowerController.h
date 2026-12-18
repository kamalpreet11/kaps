#import <UIKit/UIKit.h>

@class KapsPower;

/* System > Power: the battery, the stay-awake switch and the dimming controls. */
@interface KapsPowerController : UITableViewController {
  KapsPower *power;
  UITableViewCell *levelCell, *stateCell, *awakeCell, *dimCell, *minimumCell, *lightCell;
}

- (id)initWithPower:(KapsPower *)power;

@end
