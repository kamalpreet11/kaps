#import <UIKit/UIKit.h>

@class KapsCoreServices;

/* Posted when the chosen wallpaper changes. */
extern NSString *const KapsWallpaperDidChangeNotification;

/* Posted when one of a wallpaper's own settings changes; the object is the wallpaper's id. */
extern NSString *const KapsWallpaperSettingsDidChangeNotification;

/* A wallpaper: a small app that fills Home behind the clock. It reads core
 * services and runs only while Home's clock does (Kaps in front, unlocked). */
@protocol KapsWallpaperView <NSObject>
- (void)setRunning:(BOOL)running;
@end

/* The gallery (lib/kaps/wallpapers.c) and the view class behind each id. */
@interface KapsWallpapers : NSObject
+ (NSString *)currentId; /* the saved choice, or the default for an unknown one */
+ (void)setCurrentId:(NSString *)wallpaperId;
/* Whether the current wallpaper shows the time itself, so Home hides its own clock. */
+ (BOOL)currentDrawsClock;
/* A wallpaper's own settings (lib/kaps/wallpapers.c): the saved choice's id, or the
 * setting's default for none or an unknown one; nil for a setting it doesn't have. */
+ (NSString *)choiceFor:(NSString *)key ofWallpaper:(NSString *)wallpaperId;
+ (void)setChoice:(NSString *)optionId for:(NSString *)key ofWallpaper:(NSString *)wallpaperId;
+ (UIView<KapsWallpaperView> *)viewForId:(NSString *)wallpaperId
                                   frame:(CGRect)frame
                                services:(KapsCoreServices *)services;
@end

/* System > Wallpapers: the gallery, with a check mark on the current one. A
 * wallpaper with settings of its own opens its page. */
@interface KapsWallpapersController : UITableViewController
@end

/* One wallpaper's own page: choose it, and change its settings. */
@interface KapsWallpaperPageController : UITableViewController {
  NSString *wallpaperId;
}
- (id)initWithWallpaperId:(NSString *)wallpaperId;
@end
