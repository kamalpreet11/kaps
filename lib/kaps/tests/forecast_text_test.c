/* The lines the Weather (text) wallpaper shows. */
#include <stdlib.h>

#include "check.h"
#include "fixture.h"
#include "forecast_text.h"
#include "openmeteo.h"

#define NOW 1797870600L /* 2026-12-21 16:30 UTC: 01:30 Tuesday in Tokyo */

/* Line `n` (from 0) of `text`, or "" past the end. */
static const char *line(const char *text, int n, char *buf, size_t size) {
  const char *start = text;
  for (int i = 0; i < n && start; i++) {
    start = strchr(start, '\n');
    if (start) start++;
  }
  if (start == NULL) return "";
  size_t len = strcspn(start, "\n");
  if (len >= size) len = size - 1;
  memcpy(buf, start, len);
  buf[len] = '\0';
  return buf;
}

static int count_lines(const char *text) {
  int n = text[0] ? 1 : 0;
  for (const char *p = text; *p; p++) n += *p == '\n';
  return n;
}

int main(void) {
  size_t len;
  char *json = read_fixture("forecast-tokyo.json", &len);
  kaps_forecast *f = calloc(1, sizeof *f);
  char err[128], l[128];
  kaps_om_parse_forecast(json, len, f, err, sizeof err);

  kaps_buf out;
  kaps_buf_init(&out);
  kaps_forecast_text_input in = {"Tokyo", f, NOW - 10 * 60, KAPS_UNITS_METRIC, 0};
  kaps_forecast_text(&in, NOW, &out);
  const char *t = kaps_buf_cstr(&out);
  expect_str("the city with its own local time", line(t, 0, l, sizeof l), "Tokyo \xc2\xb7 1:30 AM Tue");
  expect_str("current temperature and condition", line(t, 1, l, sizeof l), "1\xc2\xb0" "C Clear");
  expect_str("today, in Tokyo", line(t, 2, l, sizeof l), "Tue  Clear  10\xc2\xb0 / -1\xc2\xb0");
  expect_str("tomorrow", line(t, 3, l, sizeof l), "Wed  Overcast  12\xc2\xb0 / 1\xc2\xb0");
  expect_int("a header, current, and 7 days; fresh data has no age line", count_lines(t), 9);

  kaps_buf_reset(&out);
  in.use_24h = 1;
  kaps_forecast_text(&in, NOW, &out);
  expect_str("a 24-hour clock", line(kaps_buf_cstr(&out), 0, l, sizeof l), "Tokyo \xc2\xb7 1:30 Tue");

  kaps_buf_reset(&out);
  in.use_24h = 0;
  in.units = KAPS_UNITS_US;
  kaps_forecast_text(&in, NOW, &out);
  t = kaps_buf_cstr(&out);
  expect_str("US current", line(t, 1, l, sizeof l), "34\xc2\xb0" "F Clear");
  expect_str("US day", line(t, 2, l, sizeof l), "Tue  Clear  50\xc2\xb0 / 31\xc2\xb0");

  kaps_buf_reset(&out);
  in.units = KAPS_UNITS_METRIC;
  in.fetched = NOW - (4 * 3600 + 600);
  kaps_forecast_text(&in, NOW, &out);
  t = kaps_buf_cstr(&out);
  expect_int("stale data adds a line", count_lines(t), 10);
  expect_str("saying when it was updated", line(t, 9, l, sizeof l), "Updated 4 h ago");

  kaps_buf_reset(&out);
  kaps_forecast_text_input none = {NULL, NULL, 0, KAPS_UNITS_METRIC, 0};
  kaps_forecast_text(&none, NOW, &out);
  expect_str("no city says where to set one", kaps_buf_cstr(&out),
             "Set a city in System \xe2\x86\x92 Settings \xe2\x86\x92 Weather.");

  kaps_buf_reset(&out);
  kaps_forecast_text_input waiting = {"Tokyo", NULL, 0, KAPS_UNITS_METRIC, 0};
  kaps_forecast_text(&waiting, NOW, &out);
  expect_str("a city with no forecast yet", kaps_buf_cstr(&out), "Tokyo\nWaiting for the first forecast.");

  kaps_buf_reset(&out);
  f->current.temperature = kaps_om_missing();
  in.fetched = NOW;
  kaps_forecast_text(&in, NOW, &out);
  expect_str("a missing temperature shows as --", line(kaps_buf_cstr(&out), 1, l, sizeof l), "--\xc2\xb0" "C Clear");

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
