#include "openmeteo.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "json.h"
#include "url.h"

#define CURRENT_FIELDS                                                                                       \
  "temperature_2m,relative_humidity_2m,apparent_temperature,is_day,precipitation,weather_code,cloud_cover," \
  "wind_speed_10m,wind_direction_10m"
#define HOURLY_FIELDS "temperature_2m,weather_code,precipitation_probability,is_day"
#define DAILY_FIELDS                                                                                          \
  "weather_code,temperature_2m_max,temperature_2m_min,apparent_temperature_max,apparent_temperature_min,"     \
  "sunrise,sunset,daylight_duration,sunshine_duration,moonrise,moonset,moon_phase,uv_index_max,"              \
  "precipitation_sum,snowfall_sum,precipitation_probability_max,wind_speed_10m_max,wind_gusts_10m_max,"      \
  "wind_direction_10m_dominant"

double kaps_om_missing(void) { return NAN; }
int kaps_om_has(double value) { return !isnan(value); }

int kaps_om_geocode_url(kaps_buf *out, const char *name) {
  kaps_buf_puts(out, "https://geocoding-api.open-meteo.com/v1/search?name=");
  kaps_url_encode(out, name ? name : "");
  kaps_buf_puts(out, "&count=10&language=en&format=json");
  return out->failed ? -1 : 0;
}

int kaps_om_forecast_url(kaps_buf *out, double latitude, double longitude) {
  kaps_buf_printf(out,
                  "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
                  "&timezone=auto&timeformat=unixtime&forecast_days=%d&forecast_hours=%d"
                  "&current=" CURRENT_FIELDS "&hourly=" HOURLY_FIELDS "&daily=" DAILY_FIELDS,
                  latitude, longitude, KAPS_OM_DAYS, KAPS_OM_HOURS);
  return out->failed ? -1 : 0;
}

static void set_err(char *err, size_t size, const char *text) {
  if (size) snprintf(err, size, "%s", text);
}

/* Copies a JSON string, cutting at a whole UTF-8 character if it's too long. */
static void copy_text(char *dst, size_t size, const kaps_json *value) {
  const char *src = kaps_json_string(value);
  size_t len = src ? kaps_json_string_length(value) : 0;
  if (len >= size) {
    len = size - 1;
    while (len > 0 && ((unsigned char)src[len] & 0xC0) == 0x80) len--;
  }
  if (len) memcpy(dst, src, len);
  dst[len] = '\0';
}

static double number(const kaps_json *value) { return kaps_json_number(value, NAN); }

static int code(const kaps_json *value) {
  double n = number(value);
  return isnan(n) ? KAPS_OM_NO_CODE : (int)n;
}

static int flag(const kaps_json *value) {
  double n = number(value);
  return isnan(n) ? -1 : (int)n;
}

static long when(const kaps_json *value) {
  double n = number(value);
  return isnan(n) ? KAPS_OM_NO_TIME : (long)n;
}

/* The root object, or NULL with a reason: bad JSON, not an object, or an error reply. */
static kaps_json *open_reply(const char *json, size_t len, char *err, size_t err_size) {
  char why[64];
  kaps_json *root = kaps_json_parse(json, len, why, sizeof why);
  if (root == NULL) {
    if (err_size) snprintf(err, err_size, "bad reply: %s", why);
    return NULL;
  }
  if (kaps_json_type_of(root) != KAPS_JSON_OBJECT) {
    set_err(err, err_size, "bad reply: not an object");
  } else if (kaps_json_bool(kaps_json_get(root, "error"), 0)) {
    const char *reason = kaps_json_string(kaps_json_get(root, "reason"));
    set_err(err, err_size, reason ? reason : "Open-Meteo returned an error");
  } else {
    return root;
  }
  kaps_json_free(root);
  return NULL;
}

int kaps_om_parse_places(const char *json, size_t len, kaps_places *out, char *err, size_t err_size) {
  memset(out, 0, sizeof *out);
  kaps_json *root = open_reply(json, len, err, err_size);
  if (root == NULL) return -1;
  const kaps_json *results = kaps_json_get(root, "results");
  for (size_t i = 0; i < kaps_json_count(results) && out->count < KAPS_OM_MAX_PLACES; i++) {
    const kaps_json *r = kaps_json_at(results, i);
    double lat = number(kaps_json_get(r, "latitude"));
    double lon = number(kaps_json_get(r, "longitude"));
    if (isnan(lat) || isnan(lon) || kaps_json_string(kaps_json_get(r, "name")) == NULL) continue;
    kaps_place *p = &out->places[out->count++];
    copy_text(p->name, sizeof p->name, kaps_json_get(r, "name"));
    copy_text(p->admin1, sizeof p->admin1, kaps_json_get(r, "admin1"));
    copy_text(p->country, sizeof p->country, kaps_json_get(r, "country"));
    copy_text(p->country_code, sizeof p->country_code, kaps_json_get(r, "country_code"));
    copy_text(p->timezone, sizeof p->timezone, kaps_json_get(r, "timezone"));
    p->latitude = lat;
    p->longitude = lon;
  }
  kaps_json_free(root);
  return 0;
}

/* Field `key` of a column-per-field block ("hourly", "daily"), row `i`. */
static const kaps_json *cell(const kaps_json *block, const char *key, size_t i) {
  return kaps_json_at(kaps_json_get(block, key), i);
}

int kaps_om_parse_forecast(const char *json, size_t len, kaps_forecast *out, char *err, size_t err_size) {
  memset(out, 0, sizeof *out);
  kaps_json *root = open_reply(json, len, err, err_size);
  if (root == NULL) return -1;

  const kaps_json *current = kaps_json_get(root, "current");
  const kaps_json *offset = kaps_json_get(root, "utc_offset_seconds");
  if (kaps_json_type_of(current) != KAPS_JSON_OBJECT || isnan(number(kaps_json_get(current, "time")))) {
    set_err(err, err_size, "bad reply: no current conditions");
    kaps_json_free(root);
    return -1;
  }
  if (isnan(number(offset)) || kaps_json_string(kaps_json_get(root, "timezone")) == NULL) {
    set_err(err, err_size, "bad reply: no time zone");
    kaps_json_free(root);
    return -1;
  }

  out->latitude = number(kaps_json_get(root, "latitude"));
  out->longitude = number(kaps_json_get(root, "longitude"));
  out->elevation = number(kaps_json_get(root, "elevation"));
  out->utc_offset = (long)number(offset);
  copy_text(out->timezone, sizeof out->timezone, kaps_json_get(root, "timezone"));
  copy_text(out->timezone_abbreviation, sizeof out->timezone_abbreviation,
            kaps_json_get(root, "timezone_abbreviation"));

  kaps_om_current *c = &out->current;
  c->time = when(kaps_json_get(current, "time"));
  c->temperature = number(kaps_json_get(current, "temperature_2m"));
  c->apparent_temperature = number(kaps_json_get(current, "apparent_temperature"));
  c->humidity = number(kaps_json_get(current, "relative_humidity_2m"));
  c->is_day = flag(kaps_json_get(current, "is_day"));
  c->precipitation = number(kaps_json_get(current, "precipitation"));
  c->weather_code = code(kaps_json_get(current, "weather_code"));
  c->cloud_cover = number(kaps_json_get(current, "cloud_cover"));
  c->wind_speed = number(kaps_json_get(current, "wind_speed_10m"));
  c->wind_direction = number(kaps_json_get(current, "wind_direction_10m"));

  const kaps_json *hourly = kaps_json_get(root, "hourly");
  size_t hours = kaps_json_count(kaps_json_get(hourly, "time"));
  for (size_t i = 0; i < hours && out->hour_count < KAPS_OM_HOURS; i++) {
    kaps_om_hour *h = &out->hours[out->hour_count++];
    h->time = when(cell(hourly, "time", i));
    h->temperature = number(cell(hourly, "temperature_2m", i));
    h->weather_code = code(cell(hourly, "weather_code", i));
    h->precipitation_probability = number(cell(hourly, "precipitation_probability", i));
    h->is_day = flag(cell(hourly, "is_day", i));
  }

  const kaps_json *daily = kaps_json_get(root, "daily");
  size_t days = kaps_json_count(kaps_json_get(daily, "time"));
  for (size_t i = 0; i < days && out->day_count < KAPS_OM_DAYS; i++) {
    kaps_om_day *d = &out->days[out->day_count++];
    d->time = when(cell(daily, "time", i));
    d->weather_code = code(cell(daily, "weather_code", i));
    d->temperature_max = number(cell(daily, "temperature_2m_max", i));
    d->temperature_min = number(cell(daily, "temperature_2m_min", i));
    d->apparent_max = number(cell(daily, "apparent_temperature_max", i));
    d->apparent_min = number(cell(daily, "apparent_temperature_min", i));
    d->sunrise = when(cell(daily, "sunrise", i));
    d->sunset = when(cell(daily, "sunset", i));
    d->daylight_duration = number(cell(daily, "daylight_duration", i));
    d->sunshine_duration = number(cell(daily, "sunshine_duration", i));
    d->moonrise = when(cell(daily, "moonrise", i));
    d->moonset = when(cell(daily, "moonset", i));
    d->moon_phase = number(cell(daily, "moon_phase", i));
    d->uv_index_max = number(cell(daily, "uv_index_max", i));
    d->precipitation_sum = number(cell(daily, "precipitation_sum", i));
    d->snowfall_sum = number(cell(daily, "snowfall_sum", i));
    d->precipitation_probability_max = number(cell(daily, "precipitation_probability_max", i));
    d->wind_speed_max = number(cell(daily, "wind_speed_10m_max", i));
    d->wind_gusts_max = number(cell(daily, "wind_gusts_10m_max", i));
    d->wind_direction_dominant = number(cell(daily, "wind_direction_10m_dominant", i));
  }
  kaps_json_free(root);
  return 0;
}

size_t kaps_om_place_label(const kaps_place *p, char *buf, size_t size) {
  kaps_buf b;
  kaps_buf_init(&b);
  kaps_buf_puts(&b, p->name);
  if (p->admin1[0] && strcmp(p->admin1, p->name) != 0) kaps_buf_printf(&b, ", %s", p->admin1);
  if (p->country[0] && strcmp(p->country, p->name) != 0) kaps_buf_printf(&b, ", %s", p->country);
  int n = snprintf(buf, size, "%s", kaps_buf_cstr(&b));
  kaps_buf_free(&b);
  if (n < 0) return 0;
  return (size_t)n < size ? (size_t)n : (size ? size - 1 : 0);
}

int kaps_om_zone_url(kaps_buf *out, double latitude, double longitude) {
  kaps_buf_printf(out, "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f&timezone=auto&forecast_days=1",
                  latitude, longitude);
  return out->failed ? -1 : 0;
}

int kaps_om_parse_zone(const char *json, size_t len, long *utc_offset, char *err, size_t err_size) {
  kaps_json *root = open_reply(json, len, err, err_size);
  if (root == NULL) return -1;
  double offset = number(kaps_json_get(root, "utc_offset_seconds"));
  kaps_json_free(root);
  if (isnan(offset)) {
    set_err(err, err_size, "bad reply: no time zone");
    return -1;
  }
  *utc_offset = (long)offset;
  return 0;
}
