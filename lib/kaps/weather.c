#include "weather.h"

#include <stdio.h>
#include <string.h>

long kaps_weather_next_refresh(const kaps_weather_state *s, long now) {
  if (!s->has_place || !s->running) return -1;
  long due;
  if (s->last_failed) due = s->last_attempt + KAPS_WEATHER_RETRY_SECONDS;
  else if (s->last_success == 0) return 0;
  else due = s->last_success + KAPS_WEATHER_REFRESH_SECONDS;
  return due > now ? due - now : 0;
}

int kaps_weather_is_stale(long fetched, long now) {
  return fetched != 0 && now - fetched > KAPS_WEATHER_STALE_SECONDS;
}

static size_t written(int n, size_t size) {
  if (n < 0) return 0;
  return (size_t)n < size ? (size_t)n : (size ? size - 1 : 0);
}

size_t kaps_weather_age_text(long fetched, long now, char *buf, size_t size) {
  long age = now - fetched;
  if (age < 60) return written(snprintf(buf, size, "just now"), size);
  if (age < 3600) return written(snprintf(buf, size, "%ld min ago", age / 60), size);
  if (age < 86400) return written(snprintf(buf, size, "%ld h ago", age / 3600), size);
  long days = age / 86400;
  return written(snprintf(buf, size, "%ld day%s ago", days, days == 1 ? "" : "s"), size);
}

double kaps_weather_temperature(double c, kaps_units u) { return u == KAPS_UNITS_US ? c * 9.0 / 5.0 + 32.0 : c; }
double kaps_weather_speed(double kmh, kaps_units u) { return u == KAPS_UNITS_US ? kmh / 1.609344 : kmh; }
double kaps_weather_rain(double mm, kaps_units u) { return u == KAPS_UNITS_US ? mm / 25.4 : mm; }
double kaps_weather_snow(double cm, kaps_units u) { return u == KAPS_UNITS_US ? cm / 2.54 : cm; }

const char *kaps_weather_temperature_unit(kaps_units u) { return u == KAPS_UNITS_US ? "\xc2\xb0" "F" : "\xc2\xb0" "C"; }
const char *kaps_weather_speed_unit(kaps_units u) { return u == KAPS_UNITS_US ? "mph" : "km/h"; }
const char *kaps_weather_rain_unit(kaps_units u) { return u == KAPS_UNITS_US ? "in" : "mm"; }
const char *kaps_weather_snow_unit(kaps_units u) { return u == KAPS_UNITS_US ? "in" : "cm"; }
const char *kaps_units_id(kaps_units u) { return u == KAPS_UNITS_US ? "us" : "metric"; }

kaps_units kaps_units_from_id(const char *id) {
  return id != NULL && strcmp(id, "us") == 0 ? KAPS_UNITS_US : KAPS_UNITS_METRIC;
}

void kaps_weather_city_time(long utc, long utc_offset, struct tm *out) {
  time_t local = (time_t)(utc + utc_offset);
  gmtime_r(&local, out);
}
