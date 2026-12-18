/* Dimming in the dark. Levels run from 0 (off) to 1 (full). */
#ifndef KAPS_BRIGHTNESS_H
#define KAPS_BRIGHTNESS_H

/* The level a room with this much light (in lux) calls for, never below min_level. */
float kaps_brightness_target(float lux, float min_level);

/* The target to aim for after a new reading. A candidate close to the current
 * target is ignored, so sensor noise doesn't flicker the backlight. A
 * negative current target means none yet. */
float kaps_brightness_settle(float target, float candidate);

/* One animation frame, `seconds` long, of the fade from current toward target.
 * Fast at first, gentle at the end, capped per frame so it looks smooth. */
float kaps_brightness_fade(float current, float target, float seconds);

/* Whether minute_of_day (0-1439) falls in night hours [start, end).
 * The range may cross midnight. start == end means no night. */
int kaps_is_night(int minute_of_day, int start, int end);

#endif
