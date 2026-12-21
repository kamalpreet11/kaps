#import <UIKit/UIKit.h>

@class KapsCoreServices;

/* Posted when the chosen wallpaper changes. */
extern NSString *const KapsWallpaperDidChangeNotification;

/* A wallpaper: a small app that fills Home behind the clock. It reads core
 * services and runs only while Home's clock does (Kaps in front, unlocked). */
@protocol KapsWallpaperView <NSObject>
- (void)setRunning:(BOOL)running;
@end

/* The gallery (lib/kaps/wallpapers.c) and the view class behind each id. */
@interface KapsWallpapers : NSObject
+ (NSString *)currentId; /* the saved choice, or the default for an unknown one */
+ (void)setCurrentId:(NSString *)wallpaperId;
+ (UIView<KapsWallpaperView> *)viewForId:(NSString *)wallpaperId
                                   frame:(CGRect)frame
                                services:(KapsCoreServices *)services;
@end

/* System > Wallpapers: the gallery, with a check mark on the current one. */
@interface KapsWallpapersController : UITableViewController
@end
