/* Open-Meteo: the forecast and geocoding request URLs, and their replies read
 * into plain structs. Every request asks for metric data in the city's own
 * time zone (timezone=auto), with times as seconds since the epoch. */
#ifndef KAPS_OPENMETEO_H
#define KAPS_OPENMETEO_H

#include <stddef.h>

#include "buf.h"

#define KAPS_OM_MAX_PLACES 10
#define KAPS_OM_HOURS 48
#define KAPS_OM_DAYS 7
#define KAPS_OM_NO_CODE -1 /* a weather code the reply didn't have */
#define KAPS_OM_NO_TIME 0L /* a time the reply didn't have (no moonrise that day) */

/* A number the reply sent as null or left out is missing (NaN), never zero. */
double kaps_om_missing(void);
int kaps_om_has(double value);

typedef struct {
  char name[96];
  char admin1[96]; /* region or state; "" if none */
  char country[64];
  char country_code[4];
  char timezone[64];
  double latitude;
  double longitude;
} kaps_place;

typedef struct {
  size_t count;
  kaps_place places[KAPS_OM_MAX_PLACES];
} kaps_places;

typedef struct {
  long time; /* the 15-minute reading this is */
  double temperature;          /* °C */
  double apparent_temperature; /* °C, feels like */
  double humidity;             /* % */
  int is_day;                  /* 1, 0, or -1 if missing */
  double precipitation;        /* mm */
  int weather_code;
  double cloud_cover;    /* % */
  double wind_speed;     /* km/h */
  double wind_direction; /* degrees */
} kaps_om_current;

typedef struct {
  long time;
  double temperature;
  int weather_code;
  double precipitation_probability; /* % */
  int is_day;
} kaps_om_hour;

typedef struct {
  long time; /* the city's midnight that starts the day */
  int weather_code;
  double temperature_max, temperature_min;
  double apparent_max, apparent_min;
  long sunrise, sunset, moonrise, moonset;
  double daylight_duration, sunshine_duration; /* seconds */
  double moon_phase;                           /* 0 new, 0.5 full */
  double uv_index_max;
  double precipitation_sum;             /* mm */
  double snowfall_sum;                  /* cm */
  double precipitation_probability_max; /* % */
  double wind_speed_max, wind_gusts_max; /* km/h */
  double wind_direction_dominant;        /* degrees */
} kaps_om_day;

typedef struct {
  double latitude, longitude, elevation;
  char timezone[64]; /* "Asia/Tokyo" */
  char timezone_abbreviation[16];
  long utc_offset; /* seconds; the city's clock is UTC plus this */
  kaps_om_current current;
  size_t hour_count;
  kaps_om_hour hours[KAPS_OM_HOURS];
  size_t day_count;
  kaps_om_day days[KAPS_OM_DAYS];
} kaps_forecast;

/* Each returns 0, or -1 if memory ran out. */
int kaps_om_geocode_url(kaps_buf *out, const char *name);
int kaps_om_forecast_url(kaps_buf *out, double latitude, double longitude);
/* Asks only for a place's time zone, for a world clock. */
int kaps_om_zone_url(kaps_buf *out, double latitude, double longitude);

/* Each returns 0, or -1 with the reason in `err` (Open-Meteo's own reason for
 * an error reply). On -1, `out` may be partly written: parse into a scratch copy. */
int kaps_om_parse_places(const char *json, size_t len, kaps_places *out, char *err, size_t err_size);
int kaps_om_parse_forecast(const char *json, size_t len, kaps_forecast *out, char *err, size_t err_size);
/* The zone's UTC offset in seconds, from any forecast reply. */
int kaps_om_parse_zone(const char *json, size_t len, long *utc_offset, char *err, size_t err_size);

/* "Springfield, Missouri, United States", skipping empty or repeated parts. */
size_t kaps_om_place_label(const kaps_place *place, char *buf, size_t size);

#endif
