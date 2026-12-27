#import <UIKit/UIKit.h>

/* The sun and moon dial, after the knob's: a 24 hour ring coloured like the
 * sky, the moon's phase in the middle, a hand at the current time, and the
 * sunrise, sunset and phase written along the ring. The rules are in
 * lib/kaps/solar_dial.c; this view only draws. It is square. */
@interface KapsSolarDialView : UIView {
  UIImage *moon;
  UIImage *band; /* the ring, kept until sunrise or sunset moves */
  double bandSunrise, bandSunset;
  BOOL bandHasSun;
  long sunrise, sunset, utcOffset, now;
  double phase;
  NSString *city;
}

/* Times are seconds since the epoch, 0 for a missing one; `phase` is 0 new, 0.5 full, NaN for unknown. */
- (void)showSunrise:(long)sunrise
             sunset:(long)sunset
              phase:(double)phase
          utcOffset:(long)utcOffset
               city:(NSString *)city
                now:(long)now;

@end
