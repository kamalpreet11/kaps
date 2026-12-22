/* The lines the Weather (text) wallpaper shows: the city and its local time,
 * the current temperature and condition, then one line per day. */
#ifndef KAPS_FORECAST_TEXT_H
#define KAPS_FORECAST_TEXT_H

#include "buf.h"
#include "openmeteo.h"
#include "weather.h"

typedef struct {
  const char *city;              /* NULL when no city is set */
  const kaps_forecast *forecast; /* NULL before the first fetch */
  long fetched;                  /* when the forecast was fetched */
  kaps_units units;
  int use_24h;
} kaps_forecast_text_input;

/* Appends the lines, separated by "\n". Returns 0, or -1 if memory ran out. */
int kaps_forecast_text(const kaps_forecast_text_input *in, long now, kaps_buf *out);

/* One line of what it is like out now, for the City wallpaper's ticker:
 * "Clear · 1°C · Feels -2° · Wind 3 km/h · Humidity 91% · High 10° · Low -1°".
 * `today` is today's forecast, or NULL to leave the day's high and low out. A
 * value the service did not send is left out, and before the first forecast
 * the line is empty. Returns 0, or -1 if memory ran out. */
int kaps_conditions_text(const kaps_forecast *forecast, const kaps_om_day *today, kaps_units units, kaps_buf *out);

/* What the City wallpaper's week says for one day: "Tue", "12°", "-1°". The
 * day is named in the city's own time; a temperature the service did not send
 * is "--". */
typedef struct {
  char name[4];
  char high[12];
  char low[12];
} kaps_day_text;
void kaps_day_text_of(const kaps_om_day *day, long utc_offset, kaps_units units, kaps_day_text *out);

#endif
