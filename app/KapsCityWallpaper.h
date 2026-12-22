#import <UIKit/UIKit.h>

#import "KapsWallpapers.h"

#include "city_scene.h"

@class EAGLContext;
@class CADisplayLink;
@class KapsWeatherService;

/* City: a city seen from a balcony, lit for the weather city's time of day and
 * weather. The layers come from the owner's pictures (tools/wallpaper/city);
 * OpenGL ES 1.1 mixes them with the rules in lib/kaps/city_scene.c. Its settings
 * (the pet, the billboards) are declared in lib/kaps/wallpapers.c. */
@interface KapsCityWallpaperView : UIView <KapsWallpaperView> {
  KapsWeatherService *weather;
  EAGLContext *context;
  CADisplayLink *link;
  unsigned int framebuffer, colorbuffer;
  int backingWidth, backingHeight;
  BOOL running;
  int turn;              /* 0 upright, 1 landscape with Home on the right, -1 with Home on the left */
  BOOL billboards;       /* the wallpaper's own setting */
  double wetness;        /* how far the rain picture has come in, 0 to 1 */
  double whiteness;      /* the same for snow */
  CFAbsoluteTime lastFrame;
  int shownMinute;
  int tappedDay;            /* the forecast day tapped on the card's week, -1 for none */
  CFAbsoluteTime tappedAt;
  BOOL drawerOpening;       /* the card's week is open, or on its way there */
  double drawerFrom;        /* how far open the week was when it last set off */
  CFAbsoluteTime drawerAt;  /* when it set off */
  CFAbsoluteTime cardTouchedAt; /* the last touch on the card: an open week shuts 30 seconds later */
  unsigned int stripState;  /* what the strip's picture was last drawn for */
  unsigned int tickerState; /* what the conditions line was last drawn for */
  int devTap;               /* developer builds: the last stand-in tap seen */
  BOOL measured;
  CFAbsoluteTime measureStart;
  int frames;
}

/* nil when OpenGL ES or the wallpaper's pictures can't be had. */
- (id)initWithFrame:(CGRect)frame weather:(KapsWeatherService *)weather;

@end
