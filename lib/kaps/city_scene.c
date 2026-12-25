#include "city_scene.h"

#include <math.h>
#include <stdio.h>

static double clamp01(double x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
static double smooth(double t) { return t * t * (3 - 2 * t); }
static double wrap(double x, double span) { return fmod(fmod(x, span) + span, span); }
static void blend3(const double a[3], const double b[3], double t, double out[3]) {
  for (int i = 0; i < 3; i++) out[i] = a[i] + (b[i] - a[i]) * t;
}
/* A repeatable scatter: the same cloud or car gets the same number every time. */
static double noise(int i, int n) {
  double x = sin(i * 127.1 + n * 311.7) * 43758.5453;
  return x - floor(x);
}

/* --- the sun and the moon --- */

static double up_span(double rise, double set) {
  double up = wrap(set - rise, 1440);
  return up == 0 ? 1440 : up;
}

double kaps_city_height(double minutes, double rise, double set) {
  double up = up_span(rise, set);
  double since = wrap(minutes - rise, 1440);
  if (since <= up) return KAPS_CITY_SUN_PEAK * sin(M_PI * since / up);
  return -KAPS_CITY_NIGHT_DEPTH * sin(M_PI * (since - up) / (1440 - up));
}

kaps_city_place kaps_city_place_of(double minutes, double rise, double set, const kaps_city_frame *frame, double from, double to) {
  double up = up_span(rise, set);
  double since = wrap(minutes - rise, 1440);
  double middle = (from + to) / 2, reach = (to - from) / 2;
  double tall = frame->skyline - frame->top;
  int is_up = since <= up;
  double turn = is_up ? M_PI * since / up : M_PI + M_PI * (since - up) / (1440 - up);
  kaps_city_place place;
  place.height = kaps_city_height(minutes, rise, set);
  place.x = frame->width * (middle - reach * cos(turn));
  place.y = frame->skyline - tall * sin(turn) * (is_up ? 1 : 0.6);
  return place;
}

kaps_city_place kaps_city_sun_place(double minutes, double sunrise, double sunset, const kaps_city_frame *frame) {
  return kaps_city_place_of(minutes, sunrise, sunset, frame, 0.42, 0.9);
}

kaps_city_place kaps_city_moon_place(double minutes, double moonrise, double moonset, const kaps_city_frame *frame) {
  return kaps_city_place_of(minutes, moonrise, moonset, frame, 0.88, 0.45);
}

int kaps_city_moon_picture(double phase, int count) {
  if (count <= 0) return -1;
  if (!isfinite(phase)) phase = 0.62;
  phase -= floor(phase); /* now 0 up to 1 */
  int which = (int)floor(phase * count + 0.5) % count;
  return which < 0 || which >= count ? 0 : which;
}

/* --- light --- */

void kaps_city_light_at(double sun, const kaps_city_times *times, kaps_city_light *out) {
  const double at[4] = {16, 4, -5, -12};
  const kaps_city_moment *moments[4] = {&times->day, &times->golden, &times->blue, &times->night};
  const kaps_city_moment *a = moments[0], *b = moments[0];
  double share = 0;
  if (sun <= at[3]) {
    a = b = moments[3];
  } else if (sun < at[0]) {
    int i = 1;
    while (sun < at[i]) i++;
    a = moments[i - 1];
    b = moments[i];
    share = smooth((at[i - 1] - sun) / (at[i - 1] - at[i]));
  }
  blend3(a->ambient, b->ambient, share, out->ambient);
  blend3(a->sky_top, b->sky_top, share, out->sky_top);
  blend3(a->sky_horizon, b->sky_horizon, share, out->sky_horizon);
  out->lights = a->lights + (b->lights - a->lights) * share;
  out->strings = clamp01((2 - sun) / 2);
  out->stars = clamp01((-6 - sun) / 6);
}

/* --- the train --- */

size_t kaps_city_trains(double second, double along[2]) {
  if (second >= KAPS_CITY_TRAIN_ARRIVED) {
    along[0] = 0;
    return 1;
  }
  double left = KAPS_CITY_TRAIN_ARRIVED - second;
  double next = second < KAPS_CITY_TRAIN_BRAKES ? KAPS_CITY_TRAIN_FAR - KAPS_CITY_TRAIN_SPEED * second
                                                : KAPS_CITY_TRAIN_SPEED * left * left / (2 * (KAPS_CITY_TRAIN_ARRIVED - KAPS_CITY_TRAIN_BRAKES));
  if (second >= KAPS_CITY_TRAIN_LEAVE) {
    along[0] = next;
    return 1;
  }
  double gone = second / KAPS_CITY_TRAIN_LEAVE;
  along[0] = gone == 0 ? 0 : KAPS_CITY_TRAIN_GONE * gone * gone;
  along[1] = next;
  return 2;
}

kaps_city_solid_point kaps_city_solid(double front_x, double front_y, double zeta, double along, double vanish_x, double vanish_y) {
  kaps_city_solid_point point;
  point.w = zeta + along;
  point.x = vanish_x * point.w + (front_x - vanish_x);
  point.y = vanish_y * point.w + (front_y - vanish_y);
  return point;
}

/* --- traffic --- */

kaps_city_point kaps_city_car_place(double seconds, double x, double rest_y, int direction, double head, double vanish_x, double vanish_y, double bottom) {
  double rest = bottom / (rest_y - vanish_y);
  double near = bottom / (bottom * 1.17 - vanish_y);
  double far = 1 / 0.065; /* the far end of the avenue: bottom / (bottom * 0.065) */
  double span = far - near;
  double at = near + wrap(rest - near + direction * KAPS_CITY_CAR_SPEED * (seconds + head), span);
  kaps_city_point point;
  point.scale = rest / at;
  point.x = vanish_x + (x - vanish_x) * point.scale;
  point.y = vanish_y + (rest_y - vanish_y) * point.scale;
  return point;
}

double kaps_city_traffic(double lights) { return 1 - 0.65 * lights; }

/* --- snow at night --- */

kaps_city_night kaps_city_night_pictures(double lights, double white) {
  const kaps_city_night night = {lights * (1 - white), lights * white};
  return night;
}

/* --- weather --- */

static const kaps_city_weather weathers[KAPS_CITY_WEATHER_KINDS] = {
    [KAPS_CITY_CLEAR] = {0.0, 0.0, 0, 0, 0, 0},     [KAPS_CITY_PARTLY] = {0.4, 0.0, 0, 0, 0, 0},
    [KAPS_CITY_CLOUDY] = {1.0, 0.14, 0, 0, 0.06, 0}, [KAPS_CITY_FOG] = {0.8, 0.1, 0, 0, 1, 0},
    [KAPS_CITY_RAIN] = {1.0, 0.06, 1, 0, 0.08, 0},   [KAPS_CITY_STORM] = {1.0, 0.2, 1.6, 0, 0.1, 1},
    [KAPS_CITY_SNOW] = {1.0, 0.0, 0, 1, 0.16, 0},
};

kaps_city_weather_kind kaps_city_weather_kind_of(int code) {
  if (code == 0 || code == 1) return KAPS_CITY_CLEAR;
  if (code == 2) return KAPS_CITY_PARTLY;
  if (code == 3) return KAPS_CITY_CLOUDY;
  if (code == 45 || code == 48) return KAPS_CITY_FOG;
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return KAPS_CITY_SNOW;
  if (code >= 95 && code <= 99) return KAPS_CITY_STORM;
  if (code >= 51 && code <= 82) return KAPS_CITY_RAIN;
  return KAPS_CITY_CLOUDY;
}

const kaps_city_weather *kaps_city_weather_of(kaps_city_weather_kind kind) {
  return &weathers[kind < KAPS_CITY_WEATHER_KINDS ? kind : KAPS_CITY_CLOUDY];
}

double kaps_city_approach(double value, double target, double seconds, double rate) {
  double step = rate * seconds;
  if (fabs(target - value) <= step) return target;
  return value + (target > value ? step : -step);
}

int kaps_city_shown_day(int tapped, double since_tap) {
  return tapped >= 0 && since_tap < KAPS_CITY_FORECAST_HOLD ? tapped : 0;
}

/* --- clouds --- */

size_t kaps_city_cloud_field(double seconds, double cover, const kaps_city_frame *frame, int shapes, kaps_city_cloud *out, size_t max) {
  /* Far clouds are small, slow and low by the skyline; near ones big, fast and high. */
  static const struct {
    double speed, scale, from, to;
  } depths[3] = {{0.5, 0.34, 0.62, 0.92}, {1.2, 0.55, 0.28, 0.66}, {2.6, 0.85, -0.04, 0.34}};
  int count = cover <= 0.02 ? 0 : (int)floor(5 + cover * 22 + 0.5);
  double unit = frame->width / 320;
  size_t written = 0;
  /* Far ones first, so near clouds are drawn over them. */
  for (int depth = 0; depth < 3; depth++) {
    for (int i = depth; i < count && written < max; i += 3) {
      kaps_city_cloud *cloud = &out[written++];
      double loop = frame->width * (1.15 + 0.6 * noise(i, 2)) + 170 * unit;
      cloud->shape = shapes > 0 ? (i * 7 + depth) % shapes : 0;
      cloud->depth = depth;
      cloud->scale = depths[depth].scale * (0.75 + 0.5 * noise(i, 1)) * unit;
      cloud->x = wrap(noise(i, 3) * loop + seconds * depths[depth].speed * unit * (0.85 + 0.3 * noise(i, 4)), loop) - 180 * unit;
      cloud->y = frame->skyline * (depths[depth].from + (depths[depth].to - depths[depth].from) * noise(i, 5));
    }
  }
  return written;
}

double kaps_city_gloom(const kaps_city_weather *weather) {
  return clamp01(weather->wet) * 0.42 + (weather->flash ? 0.14 : 0);
}

void kaps_city_cloud_tint(const double ambient[3], double lights, const kaps_city_weather *weather, int depth, double out[3]) {
  static const double dusk[3] = {0.17, 0.19, 0.30};
  const double base = fmax(fmax(fmax(ambient[0], ambient[1]), ambient[2]), 0.001);
  const double dull = weather->cloud * weather->cloud, gloom = kaps_city_gloom(weather);
  /* The city's light from below: warm and strong low over the skyline, cooler and weaker high up. */
  static const double city[3][3] = {{0.34, 0.25, 0.17}, {0.25, 0.20, 0.17}, {0.18, 0.16, 0.17}};
  const double *glow = city[depth < 0 ? 0 : (depth > 2 ? 2 : depth)];
  const double lit = lights * lights * (1 - 0.35 * gloom);
  for (int i = 0; i < 3; i++) {
    const double own = (dusk[i] + (ambient[i] / base - dusk[i]) * fmin(1, base * 1.1)) * (1 - 0.45 * dull * (0.4 + weather->dim * 2)) * (1 - gloom);
    out[i] = clamp01(own + glow[i] * lit);
  }
}

kaps_city_moon_light kaps_city_moon_light_of(double sun, const kaps_city_weather *weather) {
  const double dull = weather->cloud * weather->cloud;
  const double up = clamp01((6 - sun) / 8);
  kaps_city_moon_light light = {up * (1 - 0.55 * dull), up * 0.3 * dull * (1 - kaps_city_gloom(weather))};
  return light;
}

void kaps_city_overcast_of(double sun, const double ambient[3], const kaps_city_weather *weather, kaps_city_overcast *out) {
  static const double top[3] = {0.72, 0.735, 0.765}, horizon[3] = {0.86, 0.87, 0.885};
  static const double clouds[3][3] = {{0.90, 0.915, 0.945}, {0.87, 0.885, 0.915}, {0.84, 0.855, 0.885}};
  const int dry = weather->cloud >= 1 && weather->wet == 0 && weather->snow == 0;
  const double bright = clamp01(fmax(fmax(ambient[0], ambient[1]), ambient[2]));
  out->share = dry ? clamp01((sun + 4) / 10) : 0;
  out->glow = 0.68 * out->share;
  for (int i = 0; i < 3; i++) {
    out->top[i] = top[i] * bright;
    out->horizon[i] = horizon[i] * bright;
    for (int depth = 0; depth < 3; depth++) out->clouds[depth][i] = clouds[depth][i] * bright;
  }
}

/* --- the forecast card --- */

#define CARD_PILL 38.0

kaps_city_card kaps_city_card_of(double width, double height, double pet_right, double name_width, double open) {
  const double margin = 10, above = 10, line = 16, under = 10, between = 10, enough = 300;
  const double names = 15, icons = 24, highs = 15, lows = 15, inside = 4; /* `inside`: room in the pill above and below a day */
  kaps_city_card card;
  card.pad = 14;
  card.open = open;
  card.week_h = inside + names + icons + highs + lows + inside;
  card.h = above + line + between + card.week_h + under;
  card.x = margin;
  if (pet_right > 0 && width - margin - (pet_right + 8) >= enough) card.x = pet_right + 8;
  card.w = width - margin - card.x;
  /* Shut, its top edge is the screen's bottom edge; open, it floats just off the bottom. */
  card.y = height - (card.h + 8) * (open < 0 ? 0 : (open > 1 ? 1 : open));
  card.tab_h = 26;
  card.tab_w = name_width > 0 ? name_width + 32 : 0; /* not so for a width that is not a number */
  if (card.tab_w < 64) card.tab_w = 64;
  if (card.tab_w > card.w - 48) card.tab_w = card.w - 48;
  card.tab_x = card.x + card.w / 2 - card.tab_w / 2;
  card.tab_y = card.y - card.tab_h;
  card.line_y = card.y + above;
  card.line_h = line;
  card.rule_y = card.line_y + line + between / 2;
  card.week_y = card.line_y + line + between;
  card.names_y = card.week_y + inside + names / 2;
  card.icons_y = card.week_y + inside + names + icons / 2;
  card.highs_y = card.week_y + inside + names + icons + highs / 2;
  card.lows_y = card.week_y + inside + names + icons + highs + lows / 2;
  return card;
}

static double card_step(const kaps_city_card *card) { return (card->w - 2 * card->pad - CARD_PILL) / 6; }

double kaps_city_card_slot(const kaps_city_card *card, int day) { return card->x + card->pad + CARD_PILL / 2 + day * card_step(card); }

int kaps_city_card_day_at(const kaps_city_card *card, double x, double y, int days) {
  if (!(card->open >= 1)) return -1;
  if (!(x >= card->x && x <= card->x + card->w) || !(y >= card->week_y - 3 && y <= card->y + card->h + 8)) return -1;
  double nearest = floor((x - kaps_city_card_slot(card, 0)) / card_step(card) + 0.5);
  int day = nearest < 0 ? 0 : (nearest > 6 ? 6 : (int)nearest);
  return day < days ? day : -1;
}

int kaps_city_card_tab_at(const kaps_city_card *card, double x, double y) {
  const double slack = 10;
  if (x >= card->tab_x - slack && x <= card->tab_x + card->tab_w + slack && y >= card->tab_y - slack && y <= card->y) return 1;
  return card->open > 0 && x >= card->x && x <= card->x + card->w && y >= card->y && y < card->week_y - 3;
}

double kaps_city_drawer(double from, int opening, double since) {
  const double to = opening ? 1 : 0;
  if (isnan(since)) return to;
  double t = since / KAPS_CITY_DRAWER_SECONDS;
  t = t < 0 ? 0 : (t > 1 ? 1 : t);
  return from + (to - from) * (t * t * (3 - 2 * t));
}

int kaps_city_drawer_timed_out(double since_touch) { return since_touch >= KAPS_CITY_FORECAST_HOLD; }

/* --- the ticker --- */

double kaps_city_marquee(double seconds, double text_width, double box_width, double gap, double speed) {
  if (text_width <= box_width || !isfinite(seconds)) return 0;
  return wrap(seconds * speed, text_width + gap);
}

/* --- the billboards --- */

double kaps_city_panel_celsius(const kaps_om_current *outside) { return outside->apparent_temperature; }

void kaps_city_temperature_colour(double celsius, double out[3]) {
  static const double at[4] = {0, 12, 22, 35};
  static const double colour[4][3] = {{0.16, 0.36, 0.78}, {0.12, 0.60, 0.62}, {0.92, 0.66, 0.20}, {0.84, 0.24, 0.18}};
  int i = 1;
  if (celsius <= at[0]) {
    blend3(colour[0], colour[0], 0, out);
    return;
  }
  while (i < 4 && celsius > at[i]) i++;
  if (i == 4) {
    blend3(colour[3], colour[3], 0, out);
    return;
  }
  blend3(colour[i - 1], colour[i], (celsius - at[i - 1]) / (at[i] - at[i - 1]), out);
}

size_t kaps_city_panel_text(kaps_city_panel shows, double value, char *buf, size_t size) {
  int written = 0;
  if (size == 0) return 0;
  buf[0] = '\0';
  if (isnan(value)) return 0;
  if (shows == KAPS_CITY_SHOWS_TEMPERATURE) {
    written = snprintf(buf, size, "%ld\xC2\xB0", lround(value)); /* the degree sign, in UTF-8 */
  } else if (value >= 1) {
    written = value > 9 ? snprintf(buf, size, "9+") : snprintf(buf, size, "%d", (int)value);
  }
  return written < 0 ? 0 : (size_t)written;
}
