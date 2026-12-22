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

/* How high something is, in degrees, from when it rises and sets; negative while it is down. */
double kaps_city_height(double minutes, double rise, double set);

typedef struct {
  double width, height;
  double skyline; /* the row the sun rises from behind */
  double top;     /* the row it reaches at the middle of the day */
} kaps_city_frame;

typedef struct {
  double x, y, height;
} kaps_city_place;

/* Where it is on the screen: half an oval. It comes straight up from behind the
 * skyline on one side, arcs over the top of the screen at the middle of its time
 * up, and goes down behind the skyline on the other. While it is down it travels
 * back underneath, behind the city. `from` and `to` are shares of the width. */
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

/* It moves as a heavy thing does: leaving, it gains speed evenly from rest;
 * arriving, it cruises at one speed, then brakes evenly to a stop. */
#define KAPS_CITY_TRAIN_LEAVE 9.0    /* seconds the old train takes to pass the balcony */
#define KAPS_CITY_TRAIN_GONE -1.6    /* where it is dropped: all of it is past the edge of the screen */
#define KAPS_CITY_TRAIN_BRAKES 18.0  /* when the next one starts to brake */
#define KAPS_CITY_TRAIN_ARRIVED 27.0
#define KAPS_CITY_TRAIN_SPEED 0.4    /* its cruising speed, per second */
#define KAPS_CITY_TRAIN_FAR (KAPS_CITY_TRAIN_SPEED * KAPS_CITY_TRAIN_BRAKES + KAPS_CITY_TRAIN_SPEED * (KAPS_CITY_TRAIN_ARRIVED - KAPS_CITY_TRAIN_BRAKES) / 2)

/* The trains on the line `second` seconds into the minute: one at rest, or the
 * old one leaving (first) and the next one coming. `along` is how far a train
 * is from its resting place, measured in the distance from the eye to its front
 * at rest: 0 at rest, positive down the line, negative toward the balcony (-1 is
 * level with the eye). Returns how many. */
size_t kaps_city_trains(double second, double along[2]);

typedef struct {
  double x, y, w;
} kaps_city_solid_point;

/* A point of a solid thing that travels the line, such as a train. The picture
 * looks down the line, so the thing is its front face pushed back toward the
 * vanishing point: (front_x, front_y) is where the point's own line to the
 * vanishing point meets the front face, and `zeta` is how deep the point is, in
 * front-face depths (1 on the front face, more toward the tail). Moving the
 * thing `along` adds the same depth to every point, so it keeps its shape and
 * its length. Returns the place times w: divide x and y by w, or hand all three
 * to OpenGL as they are. A w of zero or less is behind the viewer. */
kaps_city_solid_point kaps_city_solid(double front_x, double front_y, double zeta, double along, double vanish_x, double vanish_y);

/* --- traffic --- */

typedef struct {
  double x, y, scale;
} kaps_city_point;

#define KAPS_CITY_CAR_SPEED 0.25
/* A car drawn with its wheels at (x, rest_y) drives its lane, the line from
 * there to the vanishing point. It covers the same distance every second, so it
 * crawls far away and sweeps past close by, and it is one drawing made bigger or
 * smaller, never bent. It loops between the far end of the avenue and just past
 * the bottom of the screen. `bottom` is the screen's height. */
kaps_city_point kaps_city_car_place(double seconds, double x, double rest_y, int direction, double head, double vanish_x, double vanish_y, double bottom);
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
