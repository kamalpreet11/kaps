/* The City wallpaper's words: the conditions line and a day of its week. */
#include <stdlib.h>

#include "check.h"
#include "fixture.h"
#include "forecast_text.h"
#include "openmeteo.h"

int main(void) {
  size_t len;
  char *json = read_fixture("forecast-tokyo.json", &len);
  kaps_forecast *f = calloc(1, sizeof *f);
  char err[128];
  kaps_buf out;
  kaps_buf_init(&out);

  /* The line of what it is like out now, which the City wallpaper scrolls under the city's name. */
  kaps_om_parse_forecast(json, len, f, err, sizeof err);
  kaps_buf_reset(&out);
  kaps_conditions_text(f, &f->days[0], KAPS_UNITS_METRIC, &out);
  expect_str("what it is like out now, in one line", kaps_buf_cstr(&out),
             "Clear \xc2\xb7 1\xc2\xb0" "C \xc2\xb7 Feels -2\xc2\xb0 \xc2\xb7 Wind 3 km/h \xc2\xb7 Humidity 91% \xc2\xb7 High 10\xc2\xb0 \xc2\xb7 Low -1\xc2\xb0");
  kaps_buf_reset(&out);
  kaps_conditions_text(f, &f->days[0], KAPS_UNITS_US, &out);
  expect_str("the same in US units", kaps_buf_cstr(&out),
             "Clear \xc2\xb7 34\xc2\xb0" "F \xc2\xb7 Feels 29\xc2\xb0 \xc2\xb7 Wind 2 mph \xc2\xb7 Humidity 91% \xc2\xb7 High 50\xc2\xb0 \xc2\xb7 Low 31\xc2\xb0");
  f->days[0].precipitation_probability_max = 70;
  kaps_buf_reset(&out);
  kaps_conditions_text(f, &f->days[0], KAPS_UNITS_METRIC, &out);
  expect_true("a real chance of rain or snow is said", strstr(kaps_buf_cstr(&out), "\xc2\xb7 Rain or snow 70%") != NULL);
  kaps_buf_reset(&out);
  kaps_conditions_text(f, NULL, KAPS_UNITS_METRIC, &out);
  expect_str("without today's forecast it says only what it is like now", kaps_buf_cstr(&out),
             "Clear \xc2\xb7 1\xc2\xb0" "C \xc2\xb7 Feels -2\xc2\xb0 \xc2\xb7 Wind 3 km/h \xc2\xb7 Humidity 91%");
  f->current.apparent_temperature = kaps_om_missing();
  f->current.wind_speed = kaps_om_missing();
  f->current.humidity = kaps_om_missing();
  kaps_buf_reset(&out);
  kaps_conditions_text(f, NULL, KAPS_UNITS_METRIC, &out);
  expect_str("values the service did not send are left out", kaps_buf_cstr(&out), "Clear \xc2\xb7 1\xc2\xb0" "C");
  f->current.temperature = kaps_om_missing();
  kaps_buf_reset(&out);
  kaps_conditions_text(f, NULL, KAPS_UNITS_METRIC, &out);
  expect_str("down to the sky alone", kaps_buf_cstr(&out), "Clear");
  kaps_buf_reset(&out);
  kaps_conditions_text(NULL, NULL, KAPS_UNITS_METRIC, &out);
  expect_str("and nothing before the first forecast", kaps_buf_cstr(&out), "");

  /* A day of the City wallpaper's week. */
  const long tokyo = 9 * 3600;
  kaps_om_day day = {.time = 1797865200L /* Tokyo's midnight starting Tuesday 2026-12-22 */, .temperature_max = 10.4, .temperature_min = -0.6};
  kaps_day_text said;
  kaps_day_text_of(&day, tokyo, KAPS_UNITS_METRIC, &said);
  expect_str("a day is named in the city's own time", said.name, "Tue");
  expect_str("with its high", said.high, "10\xc2\xb0");
  expect_str("and its low", said.low, "-1\xc2\xb0");
  kaps_day_text_of(&day, 0, KAPS_UNITS_US, &said);
  expect_str("a city on UTC is still in Monday at that moment", said.name, "Mon");
  expect_str("US units give Fahrenheit", said.high, "51\xc2\xb0");
  expect_str("for the low too", said.low, "31\xc2\xb0");
  day.temperature_max = kaps_om_missing();
  day.temperature_min = -0.2;
  kaps_day_text_of(&day, tokyo, KAPS_UNITS_METRIC, &said);
  expect_str("a missing temperature shows dashes", said.high, "--");
  expect_str("and nothing is ever minus nought", said.low, "0\xc2\xb0");

  kaps_buf_free(&out);
  free(f);
  free(json);
  return check_done();
}
