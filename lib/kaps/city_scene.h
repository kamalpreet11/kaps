/* The city wallpaper's scene rules: what the sky, the lights, the train, the
 * traffic, the weather, the clouds and the billboards do at a given
 * moment. Pure functions, no drawing. The Mac preview runs the same rules in
 * tools/wallpaper/city/sim/scene.mjs, with the same tests. Times of day are
 * minutes after the city's midnight. */
#ifndef KAPS_CITY_SCENE_H
#define KAPS_CITY_SCENE_H

#include <stddef.h>

#include "openmeteo.h"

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

/* Which of `count` pictures of the moon, new moon first, to show for a phase (0 new, 0.5 full).
 * The phase comes from the weather service: anything out of range wraps, and a value that is
 * not a number shows a gibbous moon. Returns -1 when there are no pictures. */
int kaps_city_moon_picture(double phase, int count);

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

/* --- snow at night --- */

typedef struct {
  double dry, snowy;
} kaps_city_night;

/* How strongly each night picture is added: the snowy one comes in as the dry
 * one goes out, so the city's lights keep their strength. `white` is how far
 * snow has settled, 0 to 1. */
kaps_city_night kaps_city_night_pictures(double lights, double white);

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

/* A cloud's colour at one of the three depths. `ambient` is the light on the city, already dimmed
 * by the weather. At night the clouds catch the city's `lights` (0 to 1) from below: far ones, low
 * over the skyline, the most and the warmest. Rain cloud is heavier and darker. */
void kaps_city_cloud_tint(const double ambient[3], double lights, const kaps_city_weather *weather, int depth, double out[3]);
/* How heavy the weather's clouds are, 0 to 1: how far they darken themselves and the sky behind them. */
double kaps_city_gloom(const kaps_city_weather *weather);

typedef struct {
  double behind;  /* the moon as drawn in the sky, before the clouds */
  double through; /* drawn again over the clouds: what shines through one that crosses it */
} kaps_city_moon_light;
/* How strongly the moon shows, 0 to 1, for the sun's height and the weather. */
kaps_city_moon_light kaps_city_moon_light_of(double sun, const kaps_city_weather *weather);

typedef struct {
  double share;            /* how far the sky has gone over to grey: 0 not at all, 1 fully */
  double top[3], horizon[3]; /* the grey sky's two colours */
  double clouds[3][3];     /* a cloud's colour at each depth, close to the sky's */
  double glow;             /* how strongly the sun glows through; its disc does not show */
} kaps_city_overcast;
/* An overcast day: a closed pale grey sky. The grey goes as the sun sets, and other weather has none.
 * `ambient` is the light on the city, already dimmed by the weather. */
void kaps_city_overcast_of(double sun, const double ambient[3], const kaps_city_weather *weather, kaps_city_overcast *out);

/* --- the forecast card --- */

/* Shut, the card is out of sight below the screen and only its handle shows: a
 * tab of glass standing on the bottom edge with the city's name on it. Opened,
 * the card slides up from under the edge, the tab riding on its top: the
 * conditions line, a hairline, and the week, each day with its name, icon, high
 * and low. */
typedef struct {
  double x, y, w, h;                        /* the glass under the tab, as far up as asked; `h` never changes */
  double pad;                               /* what text and icons keep clear of the card's sides */
  double open;                              /* how far open, 0 to 1 */
  double tab_x, tab_y, tab_w, tab_h;        /* the tab standing on the card's top edge, holding the city's name */
  double line_y, line_h;                    /* the conditions line */
  double rule_y;                            /* the hairline over the week */
  double week_y, week_h;                    /* the week */
  double names_y, icons_y, highs_y, lows_y; /* the middle of each of the week's rows */
} kaps_city_card;

/* The card stands beside the pet's cushion where that leaves it wide enough (the
 * landscape view); otherwise it runs the screen's width and, open, covers the
 * pet. `pet_right` is where the pet's drawing ends; 0 for none. `name_width` is
 * how wide the city's name is drawn: the tab is cut to fit it, within limits.
 * `open` is how far up the card is, 0 to 1. */
kaps_city_card kaps_city_card_of(double width, double height, double pet_right, double name_width, double open);
/* Where a day's column is centred: seven spread evenly, the first and last half a pill inside the padding. */
double kaps_city_card_slot(const kaps_city_card *card, int day);
/* The day a touch picks: the nearest column, for a touch on the week's rows or just under the
 * card, once the card is fully open. -1 for a touch anywhere else, on a day the forecast lacks,
 * or while the card is shut or moving. */
int kaps_city_card_day_at(const kaps_city_card *card, double x, double y, int days);
/* Whether a touch asks the card to open or shut: on the tab, with some slack round it, or, once
 * any of the card shows, on the conditions line. */
int kaps_city_card_tab_at(const kaps_city_card *card, double x, double y);

#define KAPS_CITY_DRAWER_SECONDS 0.35
/* How far open the week is, `since` seconds after it set off from `from` toward open
 * (`opening` not 0) or shut: it starts and ends gently. */
double kaps_city_drawer(double from, int opening, double since);
/* An open week shuts by itself 30 seconds after the last touch on the card. */
int kaps_city_drawer_timed_out(double since_touch);

/* --- the ticker --- */

/* A line too long for its box scrolls round and round, with a gap after it; a
 * line that fits stays put. Returns how far the line has moved left, in pixels:
 * draw it that far left of the box's edge, and again one length and a gap
 * later. Always 0 or more and under text_width + gap. */
double kaps_city_marquee(double seconds, double text_width, double box_width, double gap, double speed);

/* --- the billboards --- */

/* The temperature panel's reading, in °C: what it feels like outside, or NaN when that is missing. */
double kaps_city_panel_celsius(const kaps_om_current *outside);

/* The temperature panel's colour: deep blue at freezing, through teal and amber, to red by 35. */
void kaps_city_temperature_colour(double celsius, double out[3]);

typedef enum { KAPS_CITY_SHOWS_TEMPERATURE, KAPS_CITY_SHOWS_UNREAD } kaps_city_panel;
/* What a panel says: "18°", "4", "9+", or "" for nothing (a missing temperature is NaN). */
size_t kaps_city_panel_text(kaps_city_panel shows, double value, char *buf, size_t size);

#endif
