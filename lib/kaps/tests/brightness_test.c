/* Dimming in the dark: the curve from lux to brightness, smoothing, and the night-hours fallback. */
#include "check.h"
#include "brightness.h"

#define MIN_LEVEL 0.1f

int main(void) {
  expect_near("a dark room gives the minimum level", kaps_brightness_target(0.0f, MIN_LEVEL), MIN_LEVEL, 0.001);
  expect_near("a bright room gives full brightness", kaps_brightness_target(1000.0f, MIN_LEVEL), 1.0, 0.001);
  float dim = kaps_brightness_target(20.0f, MIN_LEVEL);
  float lit = kaps_brightness_target(150.0f, MIN_LEVEL);
  expect_true("more light gives a brighter screen", dim < lit);
  expect_true("a dim room sits between the minimum and full", dim > MIN_LEVEL && dim < 1.0f);
  expect_near("a higher minimum is respected", kaps_brightness_target(0.0f, 0.4f), 0.4, 0.001);

  expect_near("a small change in light keeps the current target",
              kaps_brightness_settle(0.50f, 0.52f), 0.50, 0.0001);
  expect_near("a real change in light picks the new target", kaps_brightness_settle(0.90f, 0.20f), 0.20, 0.0001);
  expect_near("with no target yet, the first one is taken", kaps_brightness_settle(-1.0f, 0.52f), 0.52, 0.0001);

  /* The fade runs at 30 frames a second. */
  const float frame = 1.0f / 30.0f;
  float level = 1.0f, largest = 0.0f;
  int frames = 0, overshot = 0;
  while (level - 0.1f > 0.001f && frames < 300) {
    float next = kaps_brightness_fade(level, 0.1f, frame);
    if (level - next > largest) largest = level - next;
    if (next < 0.1f - 0.0001f) overshot = 1;
    level = next;
    frames++;
  }
  expect_true("a fade never overshoots its target", !overshot);
  expect_true("a full fade from bright to dark finishes within 2 seconds", frames <= 60);
  expect_true("no fade frame jumps by more than 6 percent", largest <= 0.06f);
  expect_near("a fade ends exactly on the target", level, 0.1, 0.0001);
  expect_true("a fade upward moves up", kaps_brightness_fade(0.2f, 0.8f, frame) > 0.2f);
  expect_near("at the target, a fade stays put", kaps_brightness_fade(0.4f, 0.4f, frame), 0.4, 0.0001);

  int start = 22 * 60, end = 7 * 60; /* night hours 22:00 to 07:00 */
  expect_true("23:30 is inside night hours that cross midnight", kaps_is_night(23 * 60 + 30, start, end));
  expect_true("03:00 is inside night hours that cross midnight", kaps_is_night(3 * 60, start, end));
  expect_true("12:00 is outside night hours", !kaps_is_night(12 * 60, start, end));
  expect_true("night starts at its start minute", kaps_is_night(start, start, end));
  expect_true("night ends at its end minute", !kaps_is_night(end, start, end));
  expect_true("night hours that don't cross midnight work too", kaps_is_night(14 * 60, 13 * 60, 15 * 60));
  expect_true("equal start and end means no night", !kaps_is_night(start, start, start));
  return check_done();
}
