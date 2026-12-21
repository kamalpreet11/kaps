#include "forecast_text.h"

#include <math.h>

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
