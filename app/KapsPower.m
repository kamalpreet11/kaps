#import "KapsPower.h"

#import <UIKit/UIKit.h>
#include <dlfcn.h>
#include <time.h>

#import "KapsLightSensor.h"
#include "brightness.h"
#include "power.h"

NSString *const KapsPowerDidChangeNotification = @"KapsPowerDidChange";

static NSString *const StayAwakeKey = @"stayAwakeOnCharger";
static NSString *const DimKey = @"dimInDark";
static NSString *const MinimumKey = @"minimumBrightness";

#define SAMPLE_SECONDS 0.5
#define FRAME_SECONDS (1.0 / 30.0)

/* Night hours for the fallback when there is no light sensor. */
#define NIGHT_START (22 * 60)
#define NIGHT_END (7 * 60)

@interface UIApplication (KapsBacklight)
- (void)setBacklightLevel:(float)level;
@end

@interface KapsPower ()
- (void)update;
- (void)sampleLight;
- (void)fadeFrame;
- (void)stopFade;
@end

/* iOS's own brightness setting, from SpringBoard's preferences. */
static float system_brightness(void) {
  CFPropertyListRef value = CFPreferencesCopyAppValue(CFSTR("SBBacklightLevel2"), CFSTR("com.apple.springboard"));
  float level = 0.5f;
  if (value != NULL) {
    if (CFGetTypeID(value) == CFNumberGetTypeID()) CFNumberGetValue((CFNumberRef)value, kCFNumberFloatType, &level);
    CFRelease(value);
  }
  return level;
}

static void set_backlight(float level) {
  static void (*gs_set_level)(float);
  static BOOL looked_up;
  if (!looked_up) {
    gs_set_level = (void (*)(float))dlsym(RTLD_DEFAULT, "GSEventSetBacklightLevel");
    looked_up = YES;
  }
  if (gs_set_level != NULL) {
    gs_set_level(level);
  } else if ([[UIApplication sharedApplication] respondsToSelector:@selector(setBacklightLevel:)]) {
    [[UIApplication sharedApplication] setBacklightLevel:level];
  }
}

@implementation KapsPower

@synthesize locked;

- (id)init {
  if ((self = [super init])) {
    level = -1;
    target = -1;
    [[NSUserDefaults standardUserDefaults]
        registerDefaults:[NSDictionary dictionaryWithObjectsAndKeys:[NSNumber numberWithBool:YES], StayAwakeKey,
                                                                    [NSNumber numberWithBool:YES], DimKey,
                                                                    [NSNumber numberWithFloat:0.1f], MinimumKey, nil]];
    sensor = [[KapsLightSensor alloc] init];
    [sensor start];

    UIDevice *device = [UIDevice currentDevice];
    device.batteryMonitoringEnabled = YES;
    NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
    [center addObserver:self selector:@selector(update) name:UIDeviceBatteryStateDidChangeNotification object:device];
    [center addObserver:self selector:@selector(update) name:UIDeviceBatteryLevelDidChangeNotification object:device];
    locked = YES;
  }
  return self;
}

- (void)dealloc {
  [[NSNotificationCenter defaultCenter] removeObserver:self];
  [lightTimer invalidate];
  [fadeTimer invalidate];
  [sensor release];
  [super dealloc];
}

#pragma mark Settings

- (BOOL)stayAwakeOnCharger {
  return [[NSUserDefaults standardUserDefaults] boolForKey:StayAwakeKey];
}

- (void)setStayAwakeOnCharger:(BOOL)value {
  [[NSUserDefaults standardUserDefaults] setBool:value forKey:StayAwakeKey];
  [self update];
}

- (BOOL)dimInDark {
  return [[NSUserDefaults standardUserDefaults] boolForKey:DimKey];
}

- (void)setDimInDark:(BOOL)value {
  [[NSUserDefaults standardUserDefaults] setBool:value forKey:DimKey];
  if (!value) [self restoreSystemBrightness];
  [self update];
}

- (float)minimumBrightness {
  return [[NSUserDefaults standardUserDefaults] floatForKey:MinimumKey];
}

- (void)setMinimumBrightness:(float)value {
  [[NSUserDefaults standardUserDefaults] setFloat:value forKey:MinimumKey];
  [self update];
}

#pragma mark State

- (void)setLocked:(BOOL)value {
  locked = value;
  if (locked) [self restoreSystemBrightness];
  [self update];
}

- (BOOL)onCharger {
  UIDeviceBatteryState state = [UIDevice currentDevice].batteryState;
  return state == UIDeviceBatteryStateCharging || state == UIDeviceBatteryStateFull;
}

- (NSString *)batteryText {
  float battery = [UIDevice currentDevice].batteryLevel;
  if (battery < 0) return @"Unknown";
  return [NSString stringWithFormat:@"%d%%", (int)(battery * 100.0f + 0.5f)];
}

- (NSString *)chargingText {
  switch ([UIDevice currentDevice].batteryState) {
    case UIDeviceBatteryStateCharging: return @"Charging";
    case UIDeviceBatteryStateFull: return @"Full, on the charger";
    case UIDeviceBatteryStateUnplugged: return @"On battery";
    default: return @"Unknown";
  }
}

- (BOOL)sensorAvailable {
  return sensor.available;
}

- (NSString *)lightText {
  if (!sensor.available) return @"Not available";
  if (sensor.lux < 0) return @"Waiting";
  return [NSString stringWithFormat:@"%d", (int)sensor.lux];
}

/* Applies the rules in lib/kaps/power.c: the idle timer, and whether the light timer runs. */
- (void)update {
  kaps_power_input in = {self.onCharger, self.stayAwakeOnCharger, locked};
  kaps_power_decision decision = kaps_power_decide(in);
  [UIApplication sharedApplication].idleTimerDisabled = decision.keep_screen_on;

  BOOL wantTimer = decision.timers_running;
  if (wantTimer && lightTimer == nil) {
    lightTimer = [NSTimer scheduledTimerWithTimeInterval:SAMPLE_SECONDS
                                                  target:self
                                                selector:@selector(sampleLight)
                                                userInfo:nil
                                                 repeats:YES];
  } else if (!wantTimer && lightTimer != nil) {
    [lightTimer invalidate];
    lightTimer = nil;
    [self stopFade];
  }
  [[NSNotificationCenter defaultCenter] postNotificationName:KapsPowerDidChangeNotification object:self];
}

/* Twice a second while unlocked: pick the level the room calls for, and start
 * a fade if it changed enough to matter. */
- (void)sampleLight {
  if (self.dimInDark) {
    float wanted;
    if (sensor.available && sensor.lux >= 0) {
      wanted = kaps_brightness_target(sensor.lux, self.minimumBrightness);
    } else {
      time_t now = time(NULL);
      struct tm local;
      localtime_r(&now, &local);
      int minute = local.tm_hour * 60 + local.tm_min;
      wanted = kaps_is_night(minute, NIGHT_START, NIGHT_END) ? self.minimumBrightness : system_brightness();
    }
    target = kaps_brightness_settle(target, wanted);
    if (level < 0) level = system_brightness();
    if (target != level && fadeTimer == nil) {
      fadeTimer = [NSTimer scheduledTimerWithTimeInterval:FRAME_SECONDS
                                                   target:self
                                                 selector:@selector(fadeFrame)
                                                 userInfo:nil
                                                  repeats:YES];
    }
  }
  [[NSNotificationCenter defaultCenter] postNotificationName:KapsPowerDidChangeNotification object:self];
}

/* 30 times a second during a fade: move the backlight one small step. */
- (void)fadeFrame {
  level = kaps_brightness_fade(level, target, FRAME_SECONDS);
  set_backlight(level);
  if (level == target) [self stopFade];
}

- (void)stopFade {
  [fadeTimer invalidate];
  fadeTimer = nil;
}

- (void)restoreSystemBrightness {
  [self stopFade];
  if (level >= 0) set_backlight(system_brightness());
  level = -1;
  target = -1;
}

@end
