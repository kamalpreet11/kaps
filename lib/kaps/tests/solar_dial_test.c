/* The sun and moon dial: angles, the sky's colours, the moon, and the ring's words. */
#include <math.h>
#include <stdlib.h>

#include "check.h"
#include "solar_dial.h"

#define SUNRISE 117.5  /* 07:50 */
#define SUNSET 252.25  /* 16:49 */

static void expect_colour(const char *name, kaps_rgb got, int r, int g, int b) {
  int ok = abs(got.r - r) <= 1 && abs(got.g - g) <= 1 && abs(got.b - b) <= 1;
  if (ok) {
    printf("ok   %s\n", name);
  } else {
    printf("FAIL %s: got %d,%d,%d, want %d,%d,%d\n", name, got.r, got.g, got.b, r, g, b);
    check_failures++;
  }
}

static void angles(void) {
  expect_near("midnight is at the top", kaps_dial_angle(0, 0), 0, 0.001);
  expect_near("noon is at the bottom", kaps_dial_angle(43200, 0), 180, 0.001);
  expect_near("22:52 is just before the top", kaps_dial_angle(82320, 0), 343, 0.001);
  expect_near("the angle follows the city's clock, east of UTC", kaps_dial_angle(0, 32400), 135, 0.001);
  expect_near("and west of UTC", kaps_dial_angle(0, -18000), 285, 0.001);
  expect_near("a later day lands on the same ring", kaps_dial_angle(86400L * 20000 + 21600, 0), 90, 0.001);
}

static void sky(void) {
  expect_colour("midnight is night", kaps_dial_sky(0, SUNRISE, SUNSET, 1), 14, 18, 32);
  expect_colour("an hour before sunrise is still night", kaps_dial_sky(SUNRISE - 15, SUNRISE, SUNSET, 1), 14, 18, 32);
  expect_colour("half an hour before sunrise is blue hour", kaps_dial_sky(SUNRISE - 7.5, SUNRISE, SUNSET, 1), 30, 47, 110);
  expect_colour("between night and blue hour the two blend", kaps_dial_sky(SUNRISE - 11.25, SUNRISE, SUNSET, 1), 22, 32, 71);
  expect_colour("sunrise is golden", kaps_dial_sky(SUNRISE, SUNRISE, SUNSET, 1), 244, 162, 74);
  expect_colour("ten minutes after sunrise is still golden", kaps_dial_sky(SUNRISE + 2.5, SUNRISE, SUNSET, 1), 244, 162, 74);
  expect_colour("an hour after sunrise is daylight", kaps_dial_sky(SUNRISE + 15, SUNRISE, SUNSET, 1), 88, 174, 255);
  expect_colour("noon is daylight", kaps_dial_sky(180, SUNRISE, SUNSET, 1), 88, 174, 255);
  expect_colour("an hour before sunset is daylight", kaps_dial_sky(SUNSET - 15, SUNRISE, SUNSET, 1), 88, 174, 255);
  expect_colour("sunset is golden", kaps_dial_sky(SUNSET, SUNRISE, SUNSET, 1), 244, 162, 74);
  expect_colour("half an hour after sunset is blue hour", kaps_dial_sky(SUNSET + 7.5, SUNRISE, SUNSET, 1), 30, 47, 110);
  expect_colour("an hour after sunset is night", kaps_dial_sky(SUNSET + 15, SUNRISE, SUNSET, 1), 14, 18, 32);
  expect_colour("just before midnight is night", kaps_dial_sky(359.9, SUNRISE, SUNSET, 1), 14, 18, 32);
  expect_colour("a day without a sunrise draws as night", kaps_dial_sky(180, 0, 0, 0), 14, 18, 32);
}

static void moon(void) {
  char buf[40];
  expect_int("a new moon is picture 0", kaps_dial_phase_index(0), 0);
  expect_int("first quarter is 2", kaps_dial_phase_index(0.25), 2);
  expect_int("full is 4", kaps_dial_phase_index(0.5), 4);
  expect_int("just past full rounds to waning gibbous", kaps_dial_phase_index(0.634), 5);
  expect_int("the end of the month rounds back to new", kaps_dial_phase_index(0.97), 0);
  expect_str("new", kaps_dial_phase_name(0), "NEW MOON");
  expect_str("waxing crescent", kaps_dial_phase_name(0.125), "WAXING CRESCENT");
  expect_str("first quarter", kaps_dial_phase_name(0.25), "FIRST QUARTER");
  expect_str("waxing gibbous", kaps_dial_phase_name(0.375), "WAXING GIBBOUS");
  expect_str("full", kaps_dial_phase_name(0.5), "FULL MOON");
  expect_str("waning gibbous", kaps_dial_phase_name(0.634), "WANING GIBBOUS");
  expect_str("third quarter", kaps_dial_phase_name(0.75), "THIRD QUARTER");
  expect_str("waning crescent", kaps_dial_phase_name(0.875), "WANING CRESCENT");

  expect_int("a new moon is unlit", kaps_dial_lit_percent(0), 0);
  expect_int("a quarter is half lit", kaps_dial_lit_percent(0.25), 50);
  expect_int("a full moon is all lit", kaps_dial_lit_percent(0.5), 100);
  expect_int("past full it wanes", kaps_dial_lit_percent(0.634), 83);
  expect_int("the third quarter is half lit", kaps_dial_lit_percent(0.75), 50);

  expect_int("the dark side is on the left while it waxes", kaps_dial_waxing(0.25), 1);
  expect_int("and on the right while it wanes", kaps_dial_waxing(0.634), 0);

  kaps_dial_phase_label(0.634, buf, sizeof buf);
  expect_str("the phase label has the name and the lit share", buf, "WANING GIBBOUS 83%");
  kaps_dial_phase_label(NAN, buf, sizeof buf);
  expect_str("a missing phase has no label", buf, "");
}

static void words(void) {
  char buf[40];
  kaps_dial_event_label("SUNRISE", 46200, -18000, buf, sizeof buf);
  expect_str("an event label has the city's time, 24 hour, padded", buf, "SUNRISE 07:50");
  kaps_dial_event_label("SUNSET", 60540 + 18000, -18000, buf, sizeof buf);
  expect_str("sunset", buf, "SUNSET 16:49");
  kaps_dial_event_label("SUNRISE", 0, -18000, buf, sizeof buf);
  expect_str("a missing time has no label", buf, "");
  kaps_dial_time_label(82320, 0, buf, sizeof buf);
  expect_str("the pill has the city's time", buf, "22:52");
  kaps_dial_time_label(300, 0, buf, sizeof buf);
  expect_str("padded after midnight", buf, "00:05");

  expect_int("the hour by the hand hides", kaps_dial_hour_shows(0, 343), 0);
  expect_int("the others show", kaps_dial_hour_shows(6, 343) + kaps_dial_hour_shows(12, 343) + kaps_dial_hour_shows(18, 343), 3);
  expect_int("it hides across the top", kaps_dial_hour_shows(0, 5), 0);
  expect_int("12 hides at 13:20", kaps_dial_hour_shows(12, 200), 0);
  expect_int("12 shows again 35 degrees on", kaps_dial_hour_shows(12, 215), 1);
}

static void spans(void) {
  kaps_dial_span s = kaps_dial_span_after(SUNRISE, 40);
  expect_near("the sunrise label begins 6 degrees after sunrise", s.from, 123.5, 0.001);
  expect_near("and runs its width", s.to, 163.5, 0.001);
  expect_int("on the lower half it reads left to right", s.flipped, 1);
  s = kaps_dial_span_before(SUNSET, 40);
  expect_near("the sunset label ends 6 degrees before sunset", s.to, 246.25, 0.001);
  expect_near("and begins its width earlier", s.from, 206.25, 0.001);
  expect_int("flipped as well", s.flipped, 1);
  s = kaps_dial_span_centred(0, 80);
  expect_near("the phase label is centred on midnight", s.from, -40, 0.001);
  expect_near("half to each side", s.to, 40, 0.001);
  expect_int("on the upper half it runs clockwise", s.flipped, 0);
  s = kaps_dial_span_after(60, 20);
  expect_int("an early sunrise's label on the upper half isn't flipped", s.flipped, 0);
}

int main(void) {
  angles();
  sky();
  moon();
  words();
  spans();
  return check_done();
}
