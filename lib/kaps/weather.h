/* The weather service's rules: when to refresh, when data is stale, units,
 * and the chosen city's own clock. Times are seconds since the epoch. */
#ifndef KAPS_WEATHER_H
#define KAPS_WEATHER_H

#include <stddef.h>
#include <time.h>

#define KAPS_WEATHER_REFRESH_SECONDS (30 * 60)
#define KAPS_WEATHER_RETRY_SECONDS (5 * 60)
#define KAPS_WEATHER_STALE_SECONDS (3 * 60 * 60)

typedef struct {
  int has_place;     /* a city is chosen */
  int running;       /* Kaps in front and unlocked */
  long last_success; /* when the data for this city was fetched; 0 for none */
  long last_attempt; /* when the last request finished */
  int last_failed;   /* the last request failed */
} kaps_weather_state;

/* Seconds until the next fetch: 0 for now, -1 for not until something changes
 * (locked, or no city). A new city has no data yet, so it fetches at once. */
long kaps_weather_next_refresh(const kaps_weather_state *state, long now);

/* Data more than 3 hours old is stale; no data (0) is not stale, just missing. */
int kaps_weather_is_stale(long fetched, long now);

/* "just now", "5 min ago", "4 h ago", "1 day ago", "3 days ago". */
size_t kaps_weather_age_text(long fetched, long now, char *buf, size_t size);

/* Data is stored metric and converted for display. */
typedef enum { KAPS_UNITS_METRIC, KAPS_UNITS_US } kaps_units;

double kaps_weather_temperature(double celsius, kaps_units units);
double kaps_weather_speed(double kmh, kaps_units units);
double kaps_weather_rain(double mm, kaps_units units);
double kaps_weather_snow(double cm, kaps_units units);
const char *kaps_weather_temperature_unit(kaps_units units); /* "°C" or "°F" */
const char *kaps_weather_speed_unit(kaps_units units);       /* "km/h" or "mph" */
const char *kaps_weather_rain_unit(kaps_units units);        /* "mm" or "in" */
const char *kaps_weather_snow_unit(kaps_units units);        /* "cm" or "in" */
const char *kaps_units_id(kaps_units units);                 /* "metric" or "us", for saving */
kaps_units kaps_units_from_id(const char *id);               /* metric for anything else */

/* The wall-clock time in the city at `utc`, from the UTC offset in its forecast. */
void kaps_weather_city_time(long utc, long utc_offset, struct tm *out);

#endif
