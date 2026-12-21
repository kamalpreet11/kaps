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

#endif
