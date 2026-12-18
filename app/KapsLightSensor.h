#import <Foundation/Foundation.h>

/* Reads the ambient light sensor through IOKit's private HID event system, the
 * way SpringBoard does on iOS 4. The IOKit calls are looked up at runtime, so a
 * missing call leaves the sensor unavailable instead of stopping Kaps from launching. */
@interface KapsLightSensor : NSObject {
  void *system;
  float lux;
  BOOL available;
}

/* Opens the sensor. Returns NO if this iPod's iOS doesn't offer it. */
- (BOOL)start;

/* The latest reading, or -1 before the first one arrives. */
@property (nonatomic, readonly) float lux;
@property (nonatomic, readonly) BOOL available;

@end
