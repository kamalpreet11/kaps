/* The city wallpaper's scene rules: what the sky, the lights, the train, the
 * traffic, the weather, the clouds, the pet and the billboards do at a given
 * moment. Pure functions, no drawing. The Mac preview runs the same rules in
 * tools/wallpaper/city/sim/scene.mjs, with the same tests. Times of day are
 * minutes after the city's midnight. */
#ifndef KAPS_CITY_SCENE_H
#define KAPS_CITY_SCENE_H

#include <stddef.h>

/* --- the sun and the moon --- */

#define KAPS_CITY_SUN_PEAK 62.0    /* degrees at the middle of the day */
#define KAPS_CITY_NIGHT_DEPTH 28.0 /* degrees below the horizon at the middle of the night */
#define KAPS_CITY_TOP_AT 22.0      /* degrees at which the sun reaches the top of the screen */

/* How high something is, in degrees, from when it rises and sets; negative while it is down. */
double kaps_city_height(double minutes, double rise, double set);

typedef struct {
  double width, height;
  double skyline; /* the row the sun rises from behind */
  double top;     /* the row it rests at through the middle of the day */
} kaps_city_frame;

typedef struct {
  double x, y, height;
} kaps_city_place;

/* Where it is on the screen: up from behind the skyline on one side, resting at
 * the top, drifting across, and down on the other. `from` and `to` are shares of the width. */
kaps_city_place kaps_city_place_of(double minutes, double rise, double set, const kaps_city_frame *frame, double from, double to);
kaps_city_place kaps_city_sun_place(double minutes, double sunrise, double sunset, const kaps_city_frame *frame);
kaps_city_place kaps_city_moon_place(double minutes, double moonrise, double moonset, const kaps_city_frame *frame);

/* --- light --- */

/* One of the owner's four pictures, as the tints read off it. */
typedef struct {
  double ambient[3];
  double lights; /* how far the night picture is added, 0 to 1 */
  double sky_top[3];
  double sky_horizon[3];
} kaps_city_moment;

typedef struct {
  kaps_city_moment day, golden, blue, night; /* at 16, 4, -5 and -12 degrees of sun */
} kaps_city_times;

typedef struct {
  double ambient[3];
  double lights;
  double sky_top[3];
  double sky_horizon[3];
  double strings; /* the balcony string lights, on from dusk */
  double stars;
} kaps_city_light;

void kaps_city_light_at(double sun, const kaps_city_times *times, kaps_city_light *out);

/* --- the train --- */

#define KAPS_CITY_TRAIN_LEAVE 7.0
#define KAPS_CITY_TRAIN_COMES 4.0
#define KAPS_CITY_TRAIN_ARRIVED 13.0
#define KAPS_CITY_TRAIN_FAR 14.0
#define KAPS_CITY_TRAIN_GONE -0.86

/* The trains on the line `second` seconds into the minute: one at rest, or the
 * old one leaving (first) and the next one coming. `along` is 0 at rest,
 * positive down the line, negative toward the balcony. Returns how many. */
size_t kaps_city_trains(double second, double along[2]);

typedef struct {
  double x, y, scale;
} kaps_city_point;

/* Where a point drawn at rest goes when its train or car is `along` the track. */
kaps_city_point kaps_city_along_track(double x, double y, double along, double vanish_x, double vanish_y, double rest_y);

/* --- traffic --- */

/* A car drawn at row `rest_y` loops along the avenue; returns its `along`. */
double kaps_city_car_along(double seconds, double rest_y, int direction, double head, double vanish_y, double bottom);
/* How much of the traffic is out: all by day, about a third late at night. */
double kaps_city_traffic(double lights);

/* --- weather --- */

typedef enum {
  KAPS_CITY_CLEAR,
  KAPS_CITY_PARTLY,
  KAPS_CITY_CLOUDY,
  KAPS_CITY_FOG,
  KAPS_CITY_RAIN,
  KAPS_CITY_STORM,
  KAPS_CITY_SNOW,
  KAPS_CITY_WEATHER_KINDS
} kaps_city_weather_kind;

typedef struct {
  double cloud; /* how much sky the clouds cover */
  double dim;   /* how much light the city loses */
  double wet;   /* how hard it rains */
  double snow;
  double fog;
  int flash; /* lightning */
} kaps_city_weather;

kaps_city_weather_kind kaps_city_weather_kind_of(int wmo_code);
const kaps_city_weather *kaps_city_weather_of(kaps_city_weather_kind kind);

/* A value moved toward its target by at most `rate` per second: weather arrives over seconds, never as a cut. */
double kaps_city_approach(double value, double target, double seconds, double rate);

#define KAPS_CITY_FORECAST_HOLD 30.0
/* The forecast day being shown: a tapped day (-1 for none) for 30 seconds, then today (0). */
int kaps_city_shown_day(int tapped, double since_tap);

/* --- clouds --- */

typedef struct {
  int shape; /* which cloud drawing */
  int depth; /* 0 far, 1 middle, 2 near */
  double x, y, scale;
} kaps_city_cloud;

#define KAPS_CITY_MAX_CLOUDS 32
/* Every cloud in the sky, far ones first. Returns how many were written (at most `max`). */
size_t kaps_city_cloud_field(double seconds, double cover, const kaps_city_frame *frame, int shapes, kaps_city_cloud *out, size_t max);

/* --- the pet --- */

typedef enum {
  KAPS_CITY_PET_SLEEP,
  KAPS_CITY_PET_SIT,
  KAPS_CITY_PET_AWAY,
  KAPS_CITY_PET_STRETCH,
  KAPS_CITY_PET_WALK_OUT,
  KAPS_CITY_PET_WALK_IN
} kaps_city_pet_pose;

typedef struct {
  kaps_city_pet_pose pose;
  double time; /* seconds in this pose */
} kaps_city_pet;

#define KAPS_CITY_PET_STRETCH_SECONDS 2.2
#define KAPS_CITY_PET_WALK_SECONDS 5.0
#define KAPS_CITY_PET_SETTLE_SECONDS 3.0

/* What the pet's routine asks for now: sleep, sit or away. In rain or snow it stays in. */
kaps_city_pet_pose kaps_city_pet_wants(double minutes, const kaps_city_weather *weather);
/* One step of the pet. It never jumps between being there and being gone. */
kaps_city_pet kaps_city_pet_step(kaps_city_pet pet, kaps_city_pet_pose wants, double seconds);

typedef struct {
  double along; /* 0 by the cushion, 1 off the balcony's edge */
  int step;     /* which of the two walking drawings */
} kaps_city_pet_walk;

kaps_city_pet_walk kaps_city_pet_walk_of(kaps_city_pet pet);

/* --- the billboards --- */

/* The temperature panel's colour: deep blue at freezing, through teal and amber, to red by 35. */
void kaps_city_temperature_colour(double celsius, double out[3]);

typedef enum { KAPS_CITY_SHOWS_TEMPERATURE, KAPS_CITY_SHOWS_UNREAD } kaps_city_panel;
/* What a panel says: "18°", "4", "9+", or "" for nothing (a missing temperature is NaN). */
size_t kaps_city_panel_text(kaps_city_panel shows, double value, char *buf, size_t size);

#endif
