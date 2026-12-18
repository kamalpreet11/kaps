#include "brightness.h"

#include <math.h>

/* Below DARK_LUX the screen sits at the minimum; above BRIGHT_LUX it is full.
 * In between the level follows log(lux), which matches how eyes see light. */
#define DARK_LUX 5.0f
#define BRIGHT_LUX 300.0f
/* Target changes smaller than this are ignored, so sensor noise doesn't flicker the screen. */
#define DEAD_BAND 0.05f
/* The fade: a time constant, a speed limit in levels per second, and the gap
 * at which it lands on the target. */
#define FADE_SECONDS 0.25f
#define MAX_RATE 1.5f
#define SNAP 0.005f

float kaps_brightness_target(float lux, float min_level) {
  if (min_level < 0.0f) min_level = 0.0f;
  if (min_level > 1.0f) min_level = 1.0f;
  if (lux <= DARK_LUX) return min_level;
  if (lux >= BRIGHT_LUX) return 1.0f;
  float t = logf(lux / DARK_LUX) / logf(BRIGHT_LUX / DARK_LUX);
  return min_level + t * (1.0f - min_level);
}

float kaps_brightness_settle(float target, float candidate) {
  if (target < 0.0f || fabsf(candidate - target) >= DEAD_BAND) return candidate;
  return target;
}

float kaps_brightness_fade(float current, float target, float seconds) {
  float gap = target - current;
  if (fabsf(gap) <= SNAP) return target;
  /* Close the gap with time constant FADE_SECONDS, but never faster than MAX_RATE. */
  float step = gap * seconds / (FADE_SECONDS + seconds);
  float cap = MAX_RATE * seconds;
  if (step > cap) step = cap;
  if (step < -cap) step = -cap;
  return current + step;
}

int kaps_is_night(int minute_of_day, int start, int end) {
  if (start == end) return 0;
  if (start < end) return minute_of_day >= start && minute_of_day < end;
  return minute_of_day >= start || minute_of_day < end;
}
