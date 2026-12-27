#import <UIKit/UIKit.h>

#import "KapsGlanceService.h"

@class CAGradientLayer;
@class KapsCityPicker;
@class KapsCoreServices;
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

  UIView *ownerTile;
  UIImageView *pictureView;
  UILabel *initialLabel;
  UILabel *nameLabel;
  UILabel *dateLabel;  /* today's date, or "at 2:00 PM" under the badge */
  UILabel *badgeLabel; /* "Next meeting in 2h 42m", on a pill */
  CAGradientLayer *ownerGradient;
  BOOL hasBadge;

  UIView *dialTile;
  KapsSolarDialView *dial;
  UILabel *dialMessage;

  UIControl *clockTiles[KAPS_GLANCE_CLOCKS];
  UILabel *cityLabels[KAPS_GLANCE_CLOCKS];
  UILabel *timeLabels[KAPS_GLANCE_CLOCKS];
  UILabel *suffixLabels[KAPS_GLANCE_CLOCKS]; /* "PM" */
  UILabel *detailLabels[KAPS_GLANCE_CLOCKS]; /* "Today, +10:30" */
  UILabel *emptyLabels[KAPS_GLANCE_CLOCKS];

  KapsCityPicker *picker;
  NSTimer *tickTimer;
}

- (id)initWithFrame:(CGRect)frame services:(KapsCoreServices *)services;

@end
