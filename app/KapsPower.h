#import <Foundation/Foundation.h>

@class KapsLightSensor;

/* Posted when the battery, charging state, light reading or a Power setting changes. */
extern NSString *const KapsPowerDidChangeNotification;

/* Desk mode, phone behaviour and dimming in the dark. The rules live in
 * lib/kaps/power.c and lib/kaps/brightness.c; this class wires them to iOS. */
@interface KapsPower : NSObject {
  BOOL locked;
  NSTimer *lightTimer; /* reads the light twice a second while unlocked */
  NSTimer *fadeTimer;  /* runs only while the backlight is fading */
  float level;         /* the backlight level Kaps last set, or -1 */
  float target;        /* the level the fade is heading for, or -1 */
  KapsLightSensor *sensor;
}

/* YES while the screen is locked or Kaps isn't in front. Stops the timers. */
@property (nonatomic, assign) BOOL locked;

@property (nonatomic, assign) BOOL stayAwakeOnCharger;
@property (nonatomic, assign) BOOL dimInDark;
@property (nonatomic, assign) float minimumBrightness;

@property (nonatomic, readonly) BOOL onCharger;
@property (nonatomic, readonly) NSString *batteryText;
@property (nonatomic, readonly) NSString *chargingText;
/* The light reading as text, or why there is none. */
@property (nonatomic, readonly) NSString *lightText;
@property (nonatomic, readonly) BOOL sensorAvailable;

/* Gives the backlight back to iOS's own brightness setting. */
- (void)restoreSystemBrightness;

@end
