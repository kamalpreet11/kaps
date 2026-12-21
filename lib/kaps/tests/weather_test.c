/* The weather service's rules: when to refresh, when data is stale, units and city time. */
#include "check.h"
#include "weather.h"

#define MIN 60L
#define NOW 1797870600L /* 2026-12-21 16:30 UTC */

static long next(int has_place, int running, long last_success, long last_attempt, int last_failed) {
  kaps_weather_state s = {has_place, running, last_success, last_attempt, last_failed};
  return kaps_weather_next_refresh(&s, NOW);
}

int main(void) {
  /* Refresh rules. */
  expect_int("never fetched: refresh at once", next(1, 1, 0, 0, 0), 0);
  expect_int("10 minutes after a success: wait 20 more", next(1, 1, NOW - 10 * MIN, NOW - 10 * MIN, 0), 20 * MIN);
  expect_int("30 minutes after a success: refresh now", next(1, 1, NOW - 30 * MIN, NOW - 30 * MIN, 0), 0);
  expect_int("on unlock with 2-hour-old data: refresh now", next(1, 1, NOW - 120 * MIN, NOW - 120 * MIN, 0), 0);
  expect_int("a minute after a failure: retry in 4", next(1, 1, NOW - 60 * MIN, NOW - 1 * MIN, 1), 4 * MIN);
  expect_int("5 minutes after a failure: retry now", next(1, 1, NOW - 60 * MIN, NOW - 5 * MIN, 1), 0);
  expect_int("a failure with no data yet still waits 5 minutes", next(1, 1, 0, NOW - 2 * MIN, 1), 3 * MIN);
  expect_int("never while locked", next(1, 0, NOW - 120 * MIN, NOW - 120 * MIN, 0), -1);
  expect_int("nothing without a city", next(0, 1, 0, 0, 0), -1);
  expect_int("a new city (no data for it): at once", next(1, 1, 0, NOW - 1 * MIN, 0), 0);

  /* Stale. */
  expect_int("2 hours old is fresh", kaps_weather_is_stale(NOW - 120 * MIN, NOW), 0);
  expect_int("3 hours old is fresh", kaps_weather_is_stale(NOW - 180 * MIN, NOW), 0);
  expect_int("just over 3 hours old is stale", kaps_weather_is_stale(NOW - 181 * MIN, NOW), 1);
  expect_int("no data is not stale", kaps_weather_is_stale(0, NOW), 0);

  /* Age text. */
  char text[64];
  kaps_weather_age_text(NOW - 20, NOW, text, sizeof text);
  expect_str("under a minute is just now", text, "just now");
  kaps_weather_age_text(NOW - 5 * MIN, NOW, text, sizeof text);
  expect_str("minutes", text, "5 min ago");
  kaps_weather_age_text(NOW - 4 * 60 * MIN - 10 * MIN, NOW, text, sizeof text);
  expect_str("hours", text, "4 h ago");
  kaps_weather_age_text(NOW - 3 * 24 * 60 * MIN, NOW, text, sizeof text);
  expect_str("days", text, "3 days ago");
  kaps_weather_age_text(NOW - 24 * 60 * MIN, NOW, text, sizeof text);
  expect_str("one day", text, "1 day ago");
  kaps_weather_age_text(NOW + 60, NOW, text, sizeof text);
  expect_str("a time in the future is just now", text, "just now");

  /* Units. */
  expect_near("Metric keeps Celsius", kaps_weather_temperature(21.5, KAPS_UNITS_METRIC), 21.5, 1e-9);
  expect_near("0 C is 32 F", kaps_weather_temperature(0, KAPS_UNITS_US), 32, 1e-9);
  expect_near("-40 C is -40 F", kaps_weather_temperature(-40, KAPS_UNITS_US), -40, 1e-9);
  expect_near("100 km/h in mph", kaps_weather_speed(100, KAPS_UNITS_US), 62.137, 0.001);
  expect_near("Metric keeps km/h", kaps_weather_speed(12, KAPS_UNITS_METRIC), 12, 1e-9);
  expect_near("25.4 mm is 1 in", kaps_weather_rain(25.4, KAPS_UNITS_US), 1, 1e-9);
  expect_near("2.54 cm of snow is 1 in", kaps_weather_snow(2.54, KAPS_UNITS_US), 1, 1e-9);
  expect_near("Metric keeps snow in cm", kaps_weather_snow(3, KAPS_UNITS_METRIC), 3, 1e-9);
  expect_str("Metric temperature unit", kaps_weather_temperature_unit(KAPS_UNITS_METRIC), "°C");
  expect_str("US temperature unit", kaps_weather_temperature_unit(KAPS_UNITS_US), "°F");
  expect_str("US speed unit", kaps_weather_speed_unit(KAPS_UNITS_US), "mph");
  expect_str("Metric speed unit", kaps_weather_speed_unit(KAPS_UNITS_METRIC), "km/h");
  expect_str("US rain unit", kaps_weather_rain_unit(KAPS_UNITS_US), "in");
  expect_str("Metric snow unit", kaps_weather_snow_unit(KAPS_UNITS_METRIC), "cm");
  expect_str("units id", kaps_units_id(KAPS_UNITS_US), "us");
  expect_int("units from id", kaps_units_from_id("us"), KAPS_UNITS_US);
  expect_int("unknown units are metric", kaps_units_from_id("imperial-ish"), KAPS_UNITS_METRIC);
  expect_int("missing units are metric", kaps_units_from_id(NULL), KAPS_UNITS_METRIC);

  /* City time: 16:30 UTC is 01:30 Tuesday in Tokyo (UTC+9), 11:30 Monday in New York (UTC-5). */
  struct tm t;
  kaps_weather_city_time(NOW, 32400, &t);
  expect_int("Tokyo hour", t.tm_hour, 1);
  expect_int("Tokyo minute", t.tm_min, 30);
  expect_int("Tokyo day of month", t.tm_mday, 22);
  expect_int("Tokyo weekday is Tuesday", t.tm_wday, 2);
  kaps_weather_city_time(NOW, -18000, &t);
  expect_int("New York hour", t.tm_hour, 11);
  expect_int("New York weekday is Monday", t.tm_wday, 1);
  return check_done();
}
