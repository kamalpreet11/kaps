/* Open-Meteo: request URLs, and replies read into plain structs. */
#include <stdlib.h>

#include "check.h"
#include "fixture.h"
#include "openmeteo.h"

static int contains(const char *haystack, const char *needle) { return strstr(haystack, needle) != NULL; }

static void urls(void) {
  kaps_buf b;
  kaps_buf_init(&b);
  kaps_om_geocode_url(&b, "S\xc3\xa3o Paulo & co");
  expect_str("the geocoding URL encodes the city", kaps_buf_cstr(&b),
             "https://geocoding-api.open-meteo.com/v1/search?name=S%C3%A3o%20Paulo%20%26%20co&count=10&language=en&format=json");

  kaps_buf_reset(&b);
  kaps_om_forecast_url(&b, -33.8688, 151.2093);
  const char *u = kaps_buf_cstr(&b);
  expect_true("the forecast URL carries the coordinates",
              contains(u, "https://api.open-meteo.com/v1/forecast?latitude=-33.8688&longitude=151.2093&"));
  expect_true("it asks for the city's time zone", contains(u, "&timezone=auto"));
  expect_true("it asks for unix times", contains(u, "&timeformat=unixtime"));
  expect_true("it asks for 7 days", contains(u, "&forecast_days=7"));
  expect_true("it asks for 48 hours", contains(u, "&forecast_hours=48"));
  expect_true("it asks for every current field",
              contains(u, "&current=temperature_2m,relative_humidity_2m,apparent_temperature,is_day,precipitation,"
                          "weather_code,cloud_cover,wind_speed_10m,wind_direction_10m"));
  expect_true("it asks for every hourly field",
              contains(u, "&hourly=temperature_2m,weather_code,precipitation_probability,is_day"));
  expect_true("it asks for every daily field",
              contains(u, "&daily=weather_code,temperature_2m_max,temperature_2m_min,apparent_temperature_max,"
                          "apparent_temperature_min,sunrise,sunset,daylight_duration,sunshine_duration,moonrise,"
                          "moonset,moon_phase,uv_index_max,precipitation_sum,snowfall_sum,"
                          "precipitation_probability_max,wind_speed_10m_max,wind_gusts_10m_max,"
                          "wind_direction_10m_dominant"));
  expect_true("it never asks for other units", !contains(u, "fahrenheit") && !contains(u, "_unit="));
  kaps_buf_free(&b);
}

static void places(void) {
  size_t len;
  char *json = read_fixture("geocode-springfield.json", &len);
  kaps_places p;
  char err[128];
  expect_int("a geocoding reply parses", kaps_om_parse_places(json, len, &p, err, sizeof err), 0);
  expect_int("it lists every match", (long)p.count, 3);
  expect_str("name", p.places[0].name, "Springfield");
  expect_str("region", p.places[0].admin1, "Missouri");
  expect_str("country", p.places[0].country, "United States");
  expect_str("country code", p.places[0].country_code, "US");
  expect_near("latitude", p.places[0].latitude, 37.21533, 1e-6);
  expect_near("longitude", p.places[0].longitude, -93.29824, 1e-6);
  expect_str("time zone", p.places[0].timezone, "America/Chicago");
  expect_str("the second match's region", p.places[1].admin1, "Illinois");
  char label[256];
  kaps_om_place_label(&p.places[2], label, sizeof label);
  expect_str("a place's label", label, "Springfield, Massachusetts, United States");
  free(json);

  const char *none = "{\"generationtime_ms\":0.03}";
  expect_int("no results is not an error", kaps_om_parse_places(none, strlen(none), &p, err, sizeof err), 0);
  expect_int("no results is an empty list", (long)p.count, 0);

  const char *bare = "{\"results\":[{\"name\":\"Monaco\",\"latitude\":43.7,\"longitude\":7.4,\"country\":\"Monaco\"}]}";
  kaps_om_parse_places(bare, strlen(bare), &p, err, sizeof err);
  expect_str("a missing region is empty", p.places[0].admin1, "");
  kaps_om_place_label(&p.places[0], label, sizeof label);
  expect_str("a label skips an empty region and a repeated name", label, "Monaco");

  kaps_buf many;
  kaps_buf_init(&many);
  kaps_buf_puts(&many, "{\"results\":[");
  for (int i = 0; i < 12; i++) {
    kaps_buf_printf(&many, "%s{\"name\":\"Town %d\",\"latitude\":1,\"longitude\":2}", i ? "," : "", i);
  }
  kaps_buf_puts(&many, "]}");
  kaps_om_parse_places(kaps_buf_cstr(&many), many.len, &p, err, sizeof err);
  expect_int("at most 10 matches", (long)p.count, KAPS_OM_MAX_PLACES);
  kaps_buf_free(&many);

  const char *bad = "{\"results\":[{\"name\":\"X\",\"latitude\":1}]}";
  expect_int("a match without coordinates is skipped", kaps_om_parse_places(bad, strlen(bad), &p, err, sizeof err), 0);
  expect_int("so the list is empty", (long)p.count, 0);
  const char *error = "{\"reason\":\"Parameter count must be between 1 and 100.\",\"error\":true}";
  expect_int("an error reply is an error", kaps_om_parse_places(error, strlen(error), &p, err, sizeof err), -1);
  expect_str("with Open-Meteo's reason", err, "Parameter count must be between 1 and 100.");
}

static void tokyo(void) {
  size_t len;
  char *json = read_fixture("forecast-tokyo.json", &len);
  kaps_forecast *f = calloc(1, sizeof *f);
  char err[128];
  expect_int("the Tokyo reply parses", kaps_om_parse_forecast(json, len, f, err, sizeof err), 0);
  expect_str("time zone", f->timezone, "Asia/Tokyo");
  expect_str("time zone abbreviation", f->timezone_abbreviation, "GMT+9");
  expect_int("UTC offset", f->utc_offset, 32400);
  expect_near("latitude", f->latitude, 35.7, 1e-9);
  expect_near("elevation", f->elevation, 40, 1e-9);

  const kaps_om_current *c = &f->current;
  expect_int("current time", c->time, 1797870600);
  expect_near("current temperature", c->temperature, 1.0, 1e-9);
  expect_near("feels like", c->apparent_temperature, -1.6, 1e-9);
  expect_near("humidity", c->humidity, 91, 1e-9);
  expect_int("night", c->is_day, 0);
  expect_near("precipitation", c->precipitation, 0, 1e-9);
  expect_int("weather code", c->weather_code, 0);
  expect_near("cloud cover", c->cloud_cover, 0, 1e-9);
  expect_near("wind speed", c->wind_speed, 3.0, 1e-9);
  expect_near("wind direction", c->wind_direction, 346, 1e-9);

  expect_int("48 hours", (long)f->hour_count, 48);
  expect_int("the first hour", f->hours[0].time, 1797868800);
  expect_near("its temperature", f->hours[0].temperature, 1.1, 1e-9);
  expect_int("its code", f->hours[0].weather_code, 0);
  expect_near("its rain chance", f->hours[0].precipitation_probability, 1, 1e-9);
  expect_int("its day or night", f->hours[0].is_day, 0);

  expect_int("7 days", (long)f->day_count, 7);
  const kaps_om_day *d = &f->days[0];
  expect_int("today starts at Tokyo's midnight", d->time + f->utc_offset, 1797897600);
  expect_int("day code", d->weather_code, 0);
  expect_near("high", d->temperature_max, 10.2, 1e-9);
  expect_near("low", d->temperature_min, -0.6, 1e-9);
  expect_near("feels-like high", d->apparent_max, 7.5, 1e-9);
  expect_near("feels-like low", d->apparent_min, -3.3, 1e-9);
  expect_int("sunrise", d->sunrise, 1797889647);
  expect_int("sunset", d->sunset, 1797924714);
  expect_near("daylight", d->daylight_duration, 35055.11, 1e-6);
  expect_near("sunshine", d->sunshine_duration, 31980.66, 1e-6);
  expect_int("moonrise", d->moonrise, 1797916924);
  expect_int("moonset", d->moonset, 1797881698);
  expect_near("moon phase", d->moon_phase, 0.424, 1e-9);
  expect_near("UV", d->uv_index_max, 2.15, 1e-9);
  expect_near("rain sum", d->precipitation_sum, 0, 1e-9);
  expect_near("snow sum", d->snowfall_sum, 0, 1e-9);
  expect_near("rain chance", d->precipitation_probability_max, 2, 1e-9);
  expect_near("max wind", d->wind_speed_max, 4.9, 1e-9);
  expect_near("max gusts", d->wind_gusts_max, 19.1, 1e-9);
  expect_near("wind direction", d->wind_direction_dominant, 5, 1e-9);
  expect_near("the last day's high", f->days[6].temperature_max, 8.2, 1e-9);

  /* A failed parse leaves nothing half-written for the caller to show. */
  kaps_forecast *g = calloc(1, sizeof *g);
  expect_int("a truncated reply is an error", kaps_om_parse_forecast(json, len / 2, g, err, sizeof err), -1);
  expect_true("it says why", err[0] != '\0');
  free(g);
  free(f);
  free(json);
}

static void nulls_and_errors(void) {
  const char *json =
      "{\"latitude\":1,\"longitude\":2,\"elevation\":3,\"utc_offset_seconds\":0,\"timezone\":\"GMT\","
      "\"timezone_abbreviation\":\"GMT\",\"current\":{\"time\":100,\"temperature_2m\":5,\"weather_code\":null,"
      "\"is_day\":null,\"cloud_cover\":null},\"hourly\":{\"time\":[100,200],\"temperature_2m\":[1,null]},"
      "\"daily\":{\"time\":[0],\"weather_code\":[3],\"moonrise\":[null],\"temperature_2m_max\":[null]}}";
  kaps_forecast *f = calloc(1, sizeof *f);
  char err[128];
  expect_int("a reply with nulls parses", kaps_om_parse_forecast(json, strlen(json), f, err, sizeof err), 0);
  expect_int("a null code is missing", f->current.weather_code, KAPS_OM_NO_CODE);
  expect_int("a null day flag is missing", f->current.is_day, -1);
  expect_true("a null number is missing, not zero", !kaps_om_has(f->current.cloud_cover));
  expect_true("an absent number is missing", !kaps_om_has(f->current.humidity));
  expect_true("a real number is there", kaps_om_has(f->current.temperature));
  expect_int("hours follow the time list", (long)f->hour_count, 2);
  expect_true("a null hourly value is missing", !kaps_om_has(f->hours[1].temperature));
  expect_int("an absent hourly code is missing", f->hours[0].weather_code, KAPS_OM_NO_CODE);
  expect_int("a null moonrise is no time", f->days[0].moonrise, KAPS_OM_NO_TIME);
  expect_true("a null high is missing", !kaps_om_has(f->days[0].temperature_max));
  expect_int("the day code is read", f->days[0].weather_code, 3);

  const char *error = "{\"reason\":\"Latitude must be in range of -90 to 90\xc2\xb0. Given: 999.0.\",\"error\":true}";
  expect_int("an error reply is an error", kaps_om_parse_forecast(error, strlen(error), f, err, sizeof err), -1);
  expect_str("with Open-Meteo's reason", err, "Latitude must be in range of -90 to 90\xc2\xb0. Given: 999.0.");
  const char *no_current = "{\"utc_offset_seconds\":0,\"timezone\":\"GMT\",\"daily\":{\"time\":[]}}";
  expect_int("a reply without current is an error", kaps_om_parse_forecast(no_current, strlen(no_current), f, err, sizeof err), -1);
  const char *no_zone = "{\"current\":{\"time\":1,\"temperature_2m\":1},\"daily\":{\"time\":[]}}";
  expect_int("a reply without a time zone is an error", kaps_om_parse_forecast(no_zone, strlen(no_zone), f, err, sizeof err), -1);
  expect_int("an array is an error", kaps_om_parse_forecast("[]", 2, f, err, sizeof err), -1);
  free(f);
}

/* The request a world clock makes: only the place's zone. */
static void zone(void) {
  kaps_buf b;
  kaps_buf_init(&b);
  kaps_om_zone_url(&b, 35.6895, 139.6917);
  expect_str("the zone URL asks for the place's zone and nothing else", kaps_buf_cstr(&b),
             "https://api.open-meteo.com/v1/forecast?latitude=35.6895&longitude=139.6917&timezone=auto&forecast_days=1");
  kaps_buf_free(&b);

  size_t len;
  char *json = read_fixture("zone-tokyo.json", &len);
  char err[128];
  long offset = -1;
  expect_int("a zone reply parses", kaps_om_parse_zone(json, len, &offset, err, sizeof err), 0);
  expect_int("with the zone's offset in seconds", offset, 32400);
  free(json);

  const char *error = "{\"reason\":\"Latitude must be in range of -90 to 90\xc2\xb0. Given: 999.0.\",\"error\":true}";
  expect_int("an error reply is an error", kaps_om_parse_zone(error, strlen(error), &offset, err, sizeof err), -1);
  expect_str("with Open-Meteo's reason", err, "Latitude must be in range of -90 to 90\xc2\xb0. Given: 999.0.");
  const char *bare = "{\"latitude\":1,\"longitude\":2}";
  expect_int("a reply without an offset is an error", kaps_om_parse_zone(bare, strlen(bare), &offset, err, sizeof err), -1);
}

int main(void) {
  urls();
  places();
  tokyo();
  nulls_and_errors();
  zone();
  return check_done();
}
