#include "forecast_text.h"

#include <math.h>
#include <stdio.h>

#include "clock.h"
#include "weather_codes.h"

static const char *const day_names[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

/* A temperature rounded to a whole degree in `units`, or "--" if missing. */
static void put_degrees(kaps_buf *out, double celsius, kaps_units units) {
  if (!kaps_om_has(celsius)) {
    kaps_buf_puts(out, "--");
    return;
  }
  long value = lround(kaps_weather_temperature(celsius, units));
  kaps_buf_printf(out, "%ld", value == 0 ? 0L : value); /* never "-0" */
}

int kaps_forecast_text(const kaps_forecast_text_input *in, long now, kaps_buf *out) {
  if (in->city == NULL || in->city[0] == '\0') {
    kaps_buf_puts(out, "Set a city in System \xe2\x86\x92 Settings \xe2\x86\x92 Weather.");
    return out->failed ? -1 : 0;
  }
  const kaps_forecast *f = in->forecast;
  if (f == NULL) {
    kaps_buf_printf(out, "%s\nWaiting for the first forecast.", in->city);
    return out->failed ? -1 : 0;
  }

  struct tm local;
  char clock[32];
  kaps_weather_city_time(now, f->utc_offset, &local);
  kaps_clock_time_text(&local, in->use_24h, clock, sizeof clock);
  kaps_buf_printf(out, "%s \xc2\xb7 %s %s\n", in->city, clock, day_names[local.tm_wday % 7]);

  put_degrees(out, f->current.temperature, in->units);
  kaps_buf_printf(out, "%s %s", kaps_weather_temperature_unit(in->units),
                  kaps_weather_code_text(f->current.weather_code));

  for (size_t i = 0; i < f->day_count; i++) {
    const kaps_om_day *d = &f->days[i];
    struct tm day;
    kaps_weather_city_time(d->time, f->utc_offset, &day);
    kaps_buf_printf(out, "\n%s  %s  ", day_names[day.tm_wday % 7], kaps_weather_code_text(d->weather_code));
    put_degrees(out, d->temperature_max, in->units);
    kaps_buf_puts(out, "\xc2\xb0 / ");
    put_degrees(out, d->temperature_min, in->units);
    kaps_buf_puts(out, "\xc2\xb0");
  }

  if (kaps_weather_is_stale(in->fetched, now)) {
    char age[32];
    kaps_weather_age_text(in->fetched, now, age, sizeof age);
    kaps_buf_printf(out, "\nUpdated %s", age);
  }
  return out->failed ? -1 : 0;
}

#define DOT " \xc2\xb7 "
#define DEGREE "\xc2\xb0"

int kaps_conditions_text(const kaps_forecast *forecast, const kaps_om_day *today, kaps_units units, kaps_buf *out) {
  if (forecast == NULL) return out->failed ? -1 : 0;
  const kaps_om_current *now = &forecast->current;
  kaps_buf_puts(out, kaps_weather_code_text(now->weather_code));
  if (kaps_om_has(now->temperature)) {
    kaps_buf_puts(out, DOT);
    put_degrees(out, now->temperature, units);
    kaps_buf_puts(out, kaps_weather_temperature_unit(units));
  }
  if (kaps_om_has(now->apparent_temperature)) {
    kaps_buf_puts(out, DOT "Feels ");
    put_degrees(out, now->apparent_temperature, units);
    kaps_buf_puts(out, DEGREE);
  }
  if (kaps_om_has(now->wind_speed)) {
    kaps_buf_printf(out, DOT "Wind %ld %s", lround(kaps_weather_speed(now->wind_speed, units)), kaps_weather_speed_unit(units));
  }
  if (kaps_om_has(now->humidity)) kaps_buf_printf(out, DOT "Humidity %ld%%", lround(now->humidity));
  if (today != NULL) {
    if (kaps_om_has(today->temperature_max)) {
      kaps_buf_puts(out, DOT "High ");
      put_degrees(out, today->temperature_max, units);
      kaps_buf_puts(out, DEGREE);
    }
    if (kaps_om_has(today->temperature_min)) {
      kaps_buf_puts(out, DOT "Low ");
      put_degrees(out, today->temperature_min, units);
      kaps_buf_puts(out, DEGREE);
    }
    /* Worth saying only when it is a real chance. */
    if (kaps_om_has(today->precipitation_probability_max) && today->precipitation_probability_max >= 20) {
      kaps_buf_printf(out, DOT "Rain or snow %ld%%", lround(today->precipitation_probability_max));
    }
  }
  return out->failed ? -1 : 0;
}

static void day_degrees(double celsius, kaps_units units, char *buf, size_t size) {
  if (!kaps_om_has(celsius)) {
    snprintf(buf, size, "--");
    return;
  }
  long value = lround(kaps_weather_temperature(celsius, units));
  snprintf(buf, size, "%ld" DEGREE, value == 0 ? 0L : value); /* never "-0" */
}

void kaps_day_text_of(const kaps_om_day *day, long utc_offset, kaps_units units, kaps_day_text *out) {
  struct tm local;
  kaps_weather_city_time(day->time, utc_offset, &local);
  snprintf(out->name, sizeof out->name, "%s", day_names[local.tm_wday % 7]);
  day_degrees(day->temperature_max, units, out->high, sizeof out->high);
  day_degrees(day->temperature_min, units, out->low, sizeof out->low);
}
