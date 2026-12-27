#import <UIKit/UIKit.h>

#import "KapsGlanceService.h"

@class KapsCityPicker;
@class KapsCoreServices;
@class KapsGlanceTile;
@class KapsSolarDialView;
@class KapsSummonService;
@class KapsWeatherService;

/* The Glance page, right of Home: the owner's picture and name, the sun and
 * moon dial for the weather city, and two world clocks. With a meeting ahead
 * the owner's tile counts down to it and warms from dark through amber to red
 * as it nears. Tapping a clock opens a city search. It reads the summon,
 * weather and glance services, and ticks on the minute while it is on screen. */
@interface KapsGlanceView : UIView {
  KapsSummonService *summon;
  KapsWeatherService *weather;
  KapsGlanceService *glance;

  UIView *content; /* every tile; turned when the iPod is on its side */
  int turn;        /* 0 upright, 1 with the Home button on the right, -1 on the left */

  KapsGlanceTile *ownerTile;
  UIImageView *pictureView;
  UIImage *smallPicture; /* the picture drawn at the circle's size */
  UIImage *smallSource;  /* the full picture it was drawn from */
  CGFloat smallSide;
  UILabel *initialLabel;
  UILabel *nameLabel;
  UILabel *dateLabel;  /* today's date, or "at 2:00 PM" under the badge */
  UILabel *badgeLabel; /* "Next meeting in 2h 42m", on a pill */
  BOOL hasBadge;

  KapsGlanceTile *dialTile;
  KapsSolarDialView *dial;
  UILabel *dialMessage;

  KapsGlanceTile *clockTiles[KAPS_GLANCE_CLOCKS];
  UILabel *cityLabels[KAPS_GLANCE_CLOCKS];
  UILabel *timeLabels[KAPS_GLANCE_CLOCKS];
  UILabel *suffixLabels[KAPS_GLANCE_CLOCKS]; /* "PM" */
  UILabel *detailLabels[KAPS_GLANCE_CLOCKS]; /* "Today, +10:30" */
  UILabel *emptyLabels[KAPS_GLANCE_CLOCKS];

  KapsCityPicker *picker;
  NSTimer *tickTimer;
}

- (id)initWithFrame:(CGRect)frame services:(KapsCoreServices *)services;

/* A city search is open: the shell leaves the page alone meanwhile. */
- (BOOL)busy;

@end
