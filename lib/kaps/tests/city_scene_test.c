/* The city wallpaper's scene rules, with the same cases as the Mac preview's
 * tools/wallpaper/city-sim.test.mjs. */
#include "check.h"
#include "city_scene.h"

static const kaps_city_times times = {
    .day = {{1, 1, 1}, 0, {0.3, 0.6, 0.9}, {0.8, 0.9, 1}},
    .golden = {{1, 0.8, 0.6}, 0, {0.6, 0.5, 0.6}, {1, 0.8, 0.5}},
    .blue = {{0.3, 0.3, 0.45}, 0.55, {0.2, 0.3, 0.6}, {0.8, 0.5, 0.5}},
    .night = {{0, 0, 0}, 1, {0.05, 0.06, 0.14}, {0.1, 0.1, 0.2}},
};
static const double sunrise = 6 * 60, sunset = 20 * 60;
static const kaps_city_frame frame = {320, 480, 210, 28};

int main(void) {
  /* The sun. */
  expect_near("the sun is on the horizon at sunrise", kaps_city_height(sunrise, sunrise, sunset), 0, 0.01);
  expect_near("and at sunset", kaps_city_height(sunset, sunrise, sunset), 0, 0.01);
  expect_true("it is higher at one than at nine", kaps_city_height(13 * 60, sunrise, sunset) > kaps_city_height(9 * 60, sunrise, sunset));
  expect_true("it is high at midday", kaps_city_height(13 * 60, sunrise, sunset) > 45);
  expect_true("it is well down at one at night", kaps_city_height(60, sunrise, sunset) < -12);
  expect_true("midnight is night on both sides", kaps_city_height(23 * 60 + 59, sunrise, sunset) < 0 && kaps_city_height(0, sunrise, sunset) < 0);
  expect_true("a moon that sets after midnight is up at one", kaps_city_height(60, 20 * 60 + 30, 5 * 60 + 20) > 0);

  kaps_city_place rise = kaps_city_sun_place(sunrise, sunrise, sunset, &frame);
  kaps_city_place noon = kaps_city_sun_place(13 * 60, sunrise, sunset, &frame);
  kaps_city_place set = kaps_city_sun_place(sunset, sunrise, sunset, &frame);
  expect_near("the sun rises on the skyline's row", rise.y, frame.skyline, 0.01);
  expect_near("and sets on it", set.y, frame.skyline, 0.01);
  expect_near("at the middle of the day it is at the top of the screen", noon.y, frame.top, 0.01);
  expect_near("half way across", noon.x, (rise.x + set.x) / 2, 0.01);
  expect_true("having risen on one side to set on the other", rise.x < set.x);
  kaps_city_place early = kaps_city_sun_place(sunrise + 30, sunrise, sunset, &frame);
  expect_true("at first it climbs far more than it drifts", rise.y - early.y > 3 * (early.x - rise.x));
  int arcs = 1;
  kaps_city_place sun_was = rise;
  for (double minutes = sunrise + 10; minutes <= 13 * 60; minutes += 10) {
    kaps_city_place now = kaps_city_sun_place(minutes, sunrise, sunset, &frame);
    if (!(now.y < sun_was.y && now.x > sun_was.x)) arcs = 0;
    sun_was = now;
  }
  expect_true("all morning it keeps climbing and crossing: never a flat slide", arcs);
  expect_near("the afternoon mirrors the morning", kaps_city_sun_place(13 * 60 + 200, sunrise, sunset, &frame).y, kaps_city_sun_place(13 * 60 - 200, sunrise, sunset, &frame).y, 0.01);
  expect_true("at night it is below the skyline, behind the city", kaps_city_sun_place(60, sunrise, sunset, &frame).y > frame.skyline);
  kaps_city_place just_down = kaps_city_sun_place(sunset + 1, sunrise, sunset, &frame);
  expect_true("and it goes down without a jump", fabs(just_down.x - set.x) < 2 && fabs(just_down.y - set.y) < 2);

  /* Which of the moon's pictures to show: never one that isn't there, whatever the weather service sent. */
  expect_int("a new moon is the first picture", kaps_city_moon_picture(0, 8), 0);
  expect_int("a full moon is the fifth", kaps_city_moon_picture(0.5, 8), 4);
  expect_int("just before new wraps round to the first", kaps_city_moon_picture(0.98, 8), 0);
  expect_int("a phase past one wraps", kaps_city_moon_picture(1.5, 8), 4);
  expect_int("a negative phase wraps", kaps_city_moon_picture(-0.25, 8), 6);
  expect_int("a huge phase stays inside", kaps_city_moon_picture(1e30, 8) >= 0 && kaps_city_moon_picture(1e30, 8) < 8, 1);
  expect_int("a phase that is not a number is a gibbous moon", kaps_city_moon_picture(NAN, 8), 5);
  expect_int("infinity too", kaps_city_moon_picture(INFINITY, 8), 5);
  expect_int("no pictures, no moon", kaps_city_moon_picture(0.5, 0), -1);

  /* Light. */
  kaps_city_light light;
  kaps_city_light_at(40, &times, &light);
  expect_near("a high sun is plain day", light.ambient[1], 1, 0);
  expect_near("with the city's lights off", light.lights, 0, 0);
  expect_near("and the string lights off", light.strings, 0, 0);
  expect_near("and no stars", light.stars, 0, 0);
  kaps_city_light_at(-30, &times, &light);
  expect_near("a sun well down is night", light.ambient[0], 0, 0);
  expect_near("with the city's lights on", light.lights, 1, 0);
  expect_near("and stars out", light.stars, 1, 0);
  kaps_city_light_at(-3, &times, &light);
  expect_near("the string lights are on from dusk", light.strings, 1, 0);
  int smooth = 1, rising = 1;
  kaps_city_light last;
  kaps_city_light_at(30, &times, &last);
  for (double sun = 30; sun >= -20; sun -= 0.05) {
    kaps_city_light_at(sun, &times, &light);
    for (int c = 0; c < 3; c++) {
      if (fabs(light.ambient[c] - last.ambient[c]) >= 0.01 || fabs(light.sky_top[c] - last.sky_top[c]) >= 0.01) smooth = 0;
    }
    if (light.lights < last.lights - 1e-9) rising = 0;
    last = light;
  }
  expect_true("light changes without a jump as the sun goes down", smooth);
  expect_true("the city's lights only come on as it gets darker", rising);

  /* The train. */
  double along[2];
  expect_int("mid-minute one train stands", (long)kaps_city_trains(45, along), 1);
  expect_near("at rest", along[0], 0, 0);
  expect_int("as the minute turns one leaves and one approaches", (long)kaps_city_trains(0, along), 2);
  expect_near("the leaving train starts from rest, without a jump", along[0], 0, 0);
  expect_true("the next train is still far down the line", along[1] > 5);
  kaps_city_trains(3, along);
  expect_true("the old train pulls toward the balcony", along[0] < 0);
  kaps_city_trains(KAPS_CITY_TRAIN_LEAVE - 0.001, along);
  expect_near("and is past the balcony by the time it is dropped", along[0], KAPS_CITY_TRAIN_GONE, 0.01);
  expect_int("once it has arrived there is one train", (long)kaps_city_trains(KAPS_CITY_TRAIN_ARRIVED, along), 1);
  expect_near("standing at rest", along[0], 0, 0);

  /* It moves as a heavy thing does. */
  const double tick = 0.05;
  int evenly = 1, closer = 1, steady = 1;
  double a0, a1, a2, first_gain = 0, fastest = 0, pace = 0, last_speed = 0;
  kaps_city_trains(0, along);
  a0 = along[0];
  kaps_city_trains(tick, along);
  a1 = along[0];
  for (int i = 2; i * tick < KAPS_CITY_TRAIN_LEAVE - tick; i++) {
    kaps_city_trains(i * tick, along);
    a2 = along[0];
    double gain = a2 - 2 * a1 + a0;
    if (i == 2) first_gain = gain;
    if (fabs(gain - first_gain) > 1e-9) evenly = 0;
    a0 = a1;
    a1 = a2;
  }
  expect_true("the leaving train gains pace evenly", evenly);
  kaps_city_trains(0, along);
  double before = along[1];
  for (int i = 1; i * tick <= KAPS_CITY_TRAIN_ARRIVED + tick; i++) {
    size_t count = kaps_city_trains(i * tick, along);
    pace = (before - along[count - 1]) / tick;
    if (pace < -1e-9) closer = 0;
    if (i > 1 && fabs(pace - last_speed) > 0.01) steady = 0;
    if (pace > fastest) fastest = pace;
    last_speed = pace;
    before = along[count - 1];
  }
  expect_true("the arriving train only comes closer", closer);
  expect_true("and its pace never jumps", steady);
  expect_near("it cruises at one pace", fastest, KAPS_CITY_TRAIN_SPEED, 1e-6);

  /* A solid thing on the line keeps its shape as it moves. */
  const double face[4][2] = {{300, 380}, {340, 380}, {340, 420}, {300, 420}};
  kaps_city_solid_point rest = kaps_city_solid(face[2][0], face[2][1], 1, 0, 100, 200);
  expect_near("at rest every point is where it was drawn", rest.x / rest.w, 340, 1e-9);
  expect_near("in both directions", rest.y / rest.w, 420, 1e-9);
  const double moves[3] = {-0.5, 3, 9};
  int square = 1;
  for (int m = 0; m < 3; m++) {
    double at[4][2];
    for (int i = 0; i < 4; i++) {
      kaps_city_solid_point point = kaps_city_solid(face[i][0], face[i][1], 1, moves[m], 100, 200);
      at[i][0] = point.x / point.w;
      at[i][1] = point.y / point.w;
    }
    if (fabs(at[1][0] - at[0][0] - 40 / (1 + moves[m])) > 1e-9 || fabs(at[3][1] - at[0][1] - 40 / (1 + moves[m])) > 1e-9) square = 0;
    if (fabs(at[0][1] - at[1][1]) > 1e-9 || fabs(at[1][0] - at[2][0]) > 1e-9) square = 0;
  }
  expect_true("the face stays an upright square, only bigger or smaller", square);
  kaps_city_solid_point tail = kaps_city_solid(300, 380, 2, 0, 100, 200);
  expect_near("a point twice as deep is drawn half as far from the vanishing point", tail.x / tail.w, 200, 1e-9);
  expect_near("on its own line", tail.y / tail.w, 290, 1e-9);
  int rigid = 1;
  const double places[3] = {-0.5, 0, 4};
  for (int m = 0; m < 3; m++) {
    kaps_city_solid_point head = kaps_city_solid(300, 380, 1, places[m], 100, 200);
    kaps_city_solid_point back = kaps_city_solid(300, 380, 2, places[m], 100, 200);
    double hx = head.x / head.w - 100, hy = head.y / head.w - 200, bx = back.x / back.w - 100, by = back.y / back.w - 200;
    if (fabs(hy / hx - by / bx) > 1e-9) rigid = 0;      /* still on the same line to the vanishing point */
    if (fabs(200 / bx - 200 / hx - 1) > 1e-9) rigid = 0; /* still one front-depth apart */
  }
  expect_true("the train stays the same length in depth, wherever it is", rigid);
  kaps_city_solid_point speck = kaps_city_solid(340, 420, 1, 999, 100, 200);
  expect_true("far down the line it shrinks into the vanishing point", hypot(speck.x / speck.w - 100, speck.y / speck.w - 200) < 0.4);
  expect_true("past the eye it is behind the viewer", kaps_city_solid(300, 380, 1, -1.2, 100, 200).w < 0);

  /* Traffic. */
  kaps_city_point car = kaps_city_car_place(0, 700, 1500, -1, 0, 428, 852, 2000);
  expect_near("a car starts where it is drawn", car.x, 700, 1e-9);
  expect_near("on its row", car.y, 1500, 1e-9);
  expect_near("at its drawn size", car.scale, 1, 1e-9);
  double d0 = 2000 / (car.y - 852);
  double d1 = 2000 / (kaps_city_car_place(1, 700, 1500, -1, 0, 428, 852, 2000).y - 852);
  double d2 = 2000 / (kaps_city_car_place(2, 700, 1500, -1, 0, 428, 852, 2000).y - 852);
  expect_near("equal times, equal distances along the road", d0 - d1, d1 - d2, 1e-9);
  expect_near("at the cars' speed", d0 - d1, KAPS_CITY_CAR_SPEED, 1e-9);
  expect_true("toward the balcony is down the screen, faster as it nears", 2000 / d2 - 2000 / d1 > 2000 / d1 - 2000 / d0 && d1 < d0);
  kaps_city_point away = kaps_city_car_place(1, 700, 1500, 1, 0, 428, 852, 2000);
  expect_true("the other way it climbs the screen and shrinks", away.y < 1500 && away.scale < 1);
  int on_avenue = 1, in_lane = 1, sized = 1, seen = 0;
  for (double second = 0; second < 600; second += 3) {
    kaps_city_point at = kaps_city_car_place(second, 700, 1500, -1, 0, 428, 852, 2000);
    if (fabs((at.x - 428) / (at.y - 852) - (700.0 - 428) / (1500 - 852)) > 1e-9) in_lane = 0;
    if (fabs(at.scale - (at.y - 852) / (1500 - 852)) > 1e-9) sized = 0;
    if (at.y <= 852 + 0.05 * 2000 || at.y >= 2000 * 1.2) on_avenue = 0;
    if (at.y > 852 + 0.1 * 2000 && at.y < 2000) seen++;
  }
  expect_true("it never leaves its lane", in_lane);
  expect_true("its size is its distance and nothing else", sized);
  expect_true("the car stays on the avenue", on_avenue);
  expect_true("and spends a fair share of its loop where it can be seen", seen > 60);
  expect_near("by day all the traffic is out", kaps_city_traffic(0), 1, 0);
  expect_true("at night about a third", kaps_city_traffic(1) < 0.5 && kaps_city_traffic(1) > 0.2);

  /* Snow lying on the city at night: the snowy night picture comes in as the dry one goes out. */
  expect_near("a dry night has no snowy picture", kaps_city_night_pictures(1, 0).snowy, 0, 0);
  expect_near("and all of the dry one", kaps_city_night_pictures(1, 0).dry, 1, 0);
  expect_near("settled snow brings all of the snowy one", kaps_city_night_pictures(1, 1).snowy, 1, 0);
  expect_near("and none of the dry one", kaps_city_night_pictures(1, 1).dry, 0, 0);
  expect_near("by day the snowy one is not added", kaps_city_night_pictures(0, 1).snowy, 0, 0);
  int unbroken = 1;
  for (double lights = 0; lights <= 1; lights += 0.25) {
    for (double white = 0; white <= 1; white += 0.25) {
      const kaps_city_night night = kaps_city_night_pictures(lights, white);
      if (fabs(night.dry + night.snowy - lights) > 1e-9) unbroken = 0;
    }
  }
  expect_true("the city's lights don't jump as snow settles", unbroken);

  /* Weather. */
  static const int codes[] = {0, 1, 2, 3, 45, 48, 51, 53, 55, 56, 57, 61, 63, 65, 66, 67, 71, 73, 75, 77, 80, 81, 82, 85, 86, 95, 96, 99, 1234};
  int known = 1;
  for (size_t i = 0; i < sizeof codes / sizeof codes[0]; i++) {
    if (kaps_city_weather_kind_of(codes[i]) >= KAPS_CITY_WEATHER_KINDS) known = 0;
  }
  expect_true("every weather code has a scene", known);
  expect_int("0 is clear", kaps_city_weather_kind_of(0), KAPS_CITY_CLEAR);
  expect_int("65 is rain", kaps_city_weather_kind_of(65), KAPS_CITY_RAIN);
  expect_int("75 is snow", kaps_city_weather_kind_of(75), KAPS_CITY_SNOW);
  expect_int("86 is snow", kaps_city_weather_kind_of(86), KAPS_CITY_SNOW);
  expect_int("95 is a storm", kaps_city_weather_kind_of(95), KAPS_CITY_STORM);
  expect_int("45 is fog", kaps_city_weather_kind_of(45), KAPS_CITY_FOG);
  expect_int("an unknown code is cloudy", kaps_city_weather_kind_of(1234), KAPS_CITY_CLOUDY);
  expect_true("a storm flashes", kaps_city_weather_of(KAPS_CITY_STORM)->flash);
  expect_near("a second of rain wets the street an eighth of the way", kaps_city_approach(0, 1, 1, 0.125), 0.125, 1e-9);
  expect_near("and it stops at the target", kaps_city_approach(0.95, 1, 1, 0.125), 1, 0);
  expect_near("drying goes the other way at the same rate", kaps_city_approach(1, 0, 2, 0.125), 0.75, 1e-9);
  expect_int("with no tap today shows", kaps_city_shown_day(-1, 0), 0);
  expect_int("a tapped day shows", kaps_city_shown_day(3, 5), 3);
  expect_int("for just under 30 seconds", kaps_city_shown_day(3, 29.9), 3);
  expect_int("then today comes back", kaps_city_shown_day(3, 30), 0);

  /* Clouds. */
  kaps_city_cloud field[KAPS_CITY_MAX_CLOUDS], later[KAPS_CITY_MAX_CLOUDS];
  size_t count = kaps_city_cloud_field(100, 0.5, &frame, 18, field, KAPS_CITY_MAX_CLOUDS);
  kaps_city_cloud_field(101, 0.5, &frame, 18, later, KAPS_CITY_MAX_CLOUDS);
  expect_true("half cover is a good number of clouds", count >= 8);
  double drift[3] = {0, 0, 0}, biggest[3] = {0, 0, 0}, row[3] = {0, 0, 0};
  int moved[3] = {0, 0, 0}, each[3] = {0, 0, 0}, ordered = 1;
  for (size_t i = 0; i < count; i++) {
    int depth = field[i].depth;
    if (i > 0 && depth < field[i - 1].depth) ordered = 0;
    if (later[i].x > field[i].x) {
      drift[depth] += later[i].x - field[i].x;
      moved[depth]++;
    }
    if (field[i].scale > biggest[depth]) biggest[depth] = field[i].scale;
    row[depth] += field[i].y;
    each[depth]++;
  }
  expect_true("there are clouds at all three depths", each[0] && each[1] && each[2]);
  expect_true("far ones are drawn first", ordered);
  expect_true("parallax: near faster than far", drift[2] / moved[2] > drift[1] / moved[1] && drift[1] / moved[1] > drift[0] / moved[0]);
  expect_true("near clouds are bigger", biggest[2] > biggest[0]);
  expect_true("far clouds sit lower, toward the skyline", row[0] / each[0] > row[2] / each[2]);
  expect_int("a clear sky has none", (long)kaps_city_cloud_field(0, 0, &frame, 18, field, KAPS_CITY_MAX_CLOUDS), 0);
  expect_true("more cover means more clouds", kaps_city_cloud_field(0, 1, &frame, 18, field, KAPS_CITY_MAX_CLOUDS) >
                                                  kaps_city_cloud_field(0, 0.4, &frame, 18, later, KAPS_CITY_MAX_CLOUDS));
  expect_int("it never writes past the room it is given", (long)kaps_city_cloud_field(0, 1, &frame, 18, field, 4), 4);

  /* Clouds at night catch the city's light. */
  static const double dark[3] = {0, 0, 0}, full[3] = {1, 1, 1};
  static const double night_sky[3] = {0.15, 0.18, 0.23}; /* the overcast night sky behind them */
  int clouds_show = 1, colours_fit = 1;
  for (int k = 0; k < KAPS_CITY_WEATHER_KINDS; k++) {
    for (int depth = 0; depth < 3; depth++) {
      double at_night[3], by_day[3];
      kaps_city_cloud_tint(dark, 1, kaps_city_weather_of(k), depth, at_night);
      kaps_city_cloud_tint(full, 1, kaps_city_weather_of(k), depth, by_day);
      const double sky_there = (night_sky[0] + night_sky[1] + night_sky[2]) * (1 - 0.35 * kaps_city_gloom(kaps_city_weather_of(k)));
      if (at_night[0] + at_night[1] + at_night[2] < sky_there * 1.3) clouds_show = 0;
      for (int c = 0; c < 3; c++) {
        if (at_night[c] < 0 || at_night[c] > 1 || by_day[c] < 0 || by_day[c] > 1) colours_fit = 0;
      }
    }
  }
  expect_true("night clouds stand out from the sky in all weather, at every depth", clouds_show);
  expect_true("a cloud's colour stays between 0 and 1", colours_fit);
  double low[3], high[3], rainy[3], noon_cloud[3];
  kaps_city_cloud_tint(dark, 1, kaps_city_weather_of(KAPS_CITY_CLOUDY), 0, low);
  kaps_city_cloud_tint(dark, 1, kaps_city_weather_of(KAPS_CITY_CLOUDY), 2, high);
  kaps_city_cloud_tint(dark, 1, kaps_city_weather_of(KAPS_CITY_RAIN), 2, rainy);
  kaps_city_cloud_tint(full, 0, kaps_city_weather_of(KAPS_CITY_PARTLY), 0, noon_cloud);
  expect_true("clouds low over the skyline are the brightest", low[0] + low[1] + low[2] > high[0] + high[1] + high[2]);
  expect_true("and the warmest", low[0] - low[2] > high[0] - high[2] + 0.05);
  expect_true("rain cloud is darker than dry cloud", rainy[0] + rainy[1] + rainy[2] < high[0] + high[1] + high[2]);
  expect_near("by day the city adds nothing", noon_cloud[0], 1 - 0.45 * 0.16 * 0.4, 0.001);

  /* The moon behind clouds. */
  kaps_city_moon_light moon = kaps_city_moon_light_of(-20, kaps_city_weather_of(KAPS_CITY_CLEAR));
  expect_near("on a clear night the moon is at full strength", moon.behind, 1, 0.001);
  expect_near("with no cloud to shine through", moon.through, 0, 0.001);
  moon = kaps_city_moon_light_of(-20, kaps_city_weather_of(KAPS_CITY_CLOUDY));
  expect_near("an overcast sky leaves it 45%", moon.behind, 0.45, 0.001);
  expect_true("and it shines faintly through a cloud", moon.through > 0.15 && moon.through < moon.behind);
  expect_true("less through rain cloud", kaps_city_moon_light_of(-20, kaps_city_weather_of(KAPS_CITY_RAIN)).through < moon.through);
  moon = kaps_city_moon_light_of(10, kaps_city_weather_of(KAPS_CITY_CLOUDY));
  expect_true("by day it does not show", moon.behind == 0 && moon.through == 0);

  /* An overcast day is grey, and its clouds read as one layer. */
  static const double day_light[3] = {0.86, 0.86, 0.86};
  kaps_city_overcast grey_noon, other;
  kaps_city_overcast_of(50, day_light, kaps_city_weather_of(KAPS_CITY_CLOUDY), &grey_noon);
  expect_near("an overcast noon is fully grey", grey_noon.share, 1, 0.0001);
  int neutral = 1, pale = 1, one_layer = 1, others_keep = 1, no_jump = 1;
  const double *greys[5] = {grey_noon.top, grey_noon.horizon, grey_noon.clouds[0], grey_noon.clouds[1], grey_noon.clouds[2]};
  for (int i = 0; i < 5; i++) {
    const double *c = greys[i];
    if (fmax(fmax(c[0], c[1]), c[2]) - fmin(fmin(c[0], c[1]), c[2]) >= 0.08) neutral = 0;
    for (int k = 0; k < 3; k++) {
      if (c[k] <= 0.4 || c[k] > 1) pale = 0;
      if (i >= 2 && fabs(c[k] - (grey_noon.top[k] + grey_noon.horizon[k]) / 2) >= 0.16) one_layer = 0;
    }
  }
  expect_true("nothing in it is blue", neutral);
  expect_true("it is a pale grey", pale);
  expect_true("clouds are close to the sky's colour", one_layer);
  expect_true("the sun is a faint glow", grey_noon.glow > 0.2 && grey_noon.glow < 0.7);
  for (int k = 0; k < KAPS_CITY_WEATHER_KINDS; k++) {
    if (k == KAPS_CITY_CLOUDY) continue;
    kaps_city_overcast_of(50, day_light, kaps_city_weather_of(k), &other);
    if (other.share != 0 || other.glow != 0) others_keep = 0;
  }
  expect_true("other weather keeps its own sky", others_keep);
  double share_before = 1;
  for (double height = 20; height >= -20; height -= 0.5) {
    kaps_city_overcast_of(height, day_light, kaps_city_weather_of(KAPS_CITY_CLOUDY), &other);
    if (other.share > share_before || share_before - other.share >= 0.12) no_jump = 0;
    share_before = other.share;
  }
  expect_true("the grey goes with the light, without a jump", no_jump);
  kaps_city_overcast_of(-6, day_light, kaps_city_weather_of(KAPS_CITY_CLOUDY), &other);
  expect_true("an overcast night keeps its own sky", other.share == 0 && other.glow == 0);

  /* The billboards. */
  double cold[3], hot[3], now[3], was[3];
  kaps_city_temperature_colour(-8, cold);
  kaps_city_temperature_colour(40, hot);
  expect_true("cold is blue", cold[2] > cold[0]);
  expect_true("hot is red", hot[0] > hot[2]);
  int even = 1;
  kaps_city_temperature_colour(-10, was);
  for (double t = -10; t <= 45; t += 0.5) {
    kaps_city_temperature_colour(t, now);
    for (int c = 0; c < 3; c++) {
      if (fabs(now[c] - was[c]) >= 0.05) even = 0;
      was[c] = now[c];
    }
  }
  expect_true("the colour never jumps", even);
  kaps_om_current outside = {.temperature = 4, .apparent_temperature = -2};
  expect_near("the temperature billboard reads feels-like", kaps_city_panel_celsius(&outside), -2, 0);
  outside.apparent_temperature = NAN;
  expect_true("and nothing when feels-like is missing", isnan(kaps_city_panel_celsius(&outside)));
  char text[8];
  kaps_city_panel_text(KAPS_CITY_SHOWS_TEMPERATURE, 17.6, text, sizeof text);
  expect_str("a temperature is whole degrees", text, "18\xC2\xB0");
  kaps_city_panel_text(KAPS_CITY_SHOWS_TEMPERATURE, -3.2, text, sizeof text);
  expect_str("below zero too", text, "-3\xC2\xB0");
  expect_int("a missing temperature shows nothing", (long)kaps_city_panel_text(KAPS_CITY_SHOWS_TEMPERATURE, NAN, text, sizeof text), 0);
  expect_int("nothing unread shows nothing", (long)kaps_city_panel_text(KAPS_CITY_SHOWS_UNREAD, 0, text, sizeof text), 0);
  kaps_city_panel_text(KAPS_CITY_SHOWS_UNREAD, 4, text, sizeof text);
  expect_str("a few unread show their count", text, "4");
  kaps_city_panel_text(KAPS_CITY_SHOWS_UNREAD, 23, text, sizeof text);
  expect_str("many show 9+", text, "9+");
  /* A line too long for its box scrolls round and round; one that fits stays put. */
  expect_near("a line that fits does not move", kaps_city_marquee(100, 80, 120, 40, 24), 0, 0);
  expect_near("nor one exactly as wide as its box", kaps_city_marquee(100, 120, 120, 40, 24), 0, 0);
  expect_near("a long line starts at its beginning", kaps_city_marquee(0, 300, 120, 40, 24), 0, 0);
  expect_near("and moves left at a steady speed", kaps_city_marquee(2, 300, 120, 40, 24), 48, 1e-9);
  expect_near("coming round after its own length and a gap", kaps_city_marquee(340.0 / 24 + 1, 300, 120, 40, 24), 24, 1e-9);
  int in_range = 1, steady_scroll = 1;
  double was_at = kaps_city_marquee(0, 300, 120, 40, 24);
  for (double t = 0.05; t < 60; t += 0.05) {
    double at = kaps_city_marquee(t, 300, 120, 40, 24);
    if (at < 0 || at >= 340) in_range = 0;
    double moved = fmod(at - was_at + 340, 340);
    if (fabs(moved - 1.2) > 1e-6) steady_scroll = 0;
    was_at = at;
  }
  expect_true("it never leaves its loop", in_range);
  expect_true("and never jumps: each moment moves it the same", steady_scroll);
  expect_near("a time that is not a number shows the start", kaps_city_marquee(NAN, 300, 120, 40, 24), 0, 0);

  /* The forecast card: shut, only its handle shows; open, it has slid up from under the screen. */
  kaps_city_card tall = kaps_city_card_of(320, 480, 112, 80, 0);
  expect_near("upright, the card starts a margin in", tall.x, 10, 0);
  expect_near("and runs the screen's width", tall.w, 300, 0);
  expect_near("shut, the card itself is under the screen's bottom edge", tall.y, 480, 0);
  expect_near("and only the tab shows, standing on that edge", tall.tab_y + tall.tab_h, 480, 0);
  expect_true("the tab is big enough for the city's name and a thumb", tall.tab_h >= 24 && tall.tab_h <= 30);
  expect_near("it is cut to the name, with room either side", tall.tab_w, 80 + 32, 0);
  expect_near("a short name still gets a tab worth touching", kaps_city_card_of(320, 480, 112, 20, 0).tab_w, 64, 0);
  expect_near("so does no name", kaps_city_card_of(320, 480, 112, 0, 0).tab_w, 64, 0);
  expect_near("and a width that is not a number", kaps_city_card_of(320, 480, 112, NAN, 0).tab_w, 64, 0);
  expect_near("a very long name's tab stops short of the card's corners", kaps_city_card_of(320, 480, 112, 900, 0).tab_w, 300 - 48, 0);
  kaps_city_card across = kaps_city_card_of(480, 320, 117, 80, 0);
  expect_near("turned, it is the same card", across.h, tall.h, 0);
  expect_near("which stands to the right of the cushion", across.x, 125, 0);
  expect_near("and keeps its margin on the right", 480 - (across.x + across.w), 10, 0);
  kaps_city_card alone = kaps_city_card_of(480, 320, 0, 80, 0);
  expect_true("with no pet's place to mind it runs the width", alone.x == 10 && alone.w == 460);
  kaps_city_card half = kaps_city_card_of(320, 480, 112, 80, 0.5), open = kaps_city_card_of(320, 480, 112, 80, 1);
  expect_near("open, it floats just off the bottom", 480 - (open.y + open.h), 8, 0);
  expect_near("half open is half way", half.y, (tall.y + open.y) / 2, 1e-9);
  int still = 1, tabbed = 1, riding = 1;
  const kaps_city_card *cards[3] = {&tall, &half, &open};
  for (int i = 0; i < 3; i++) {
    const kaps_city_card *c = cards[i];
    if (c->h != open.h || c->x != tall.x || c->w != tall.w) still = 0;
    if (fabs(c->tab_x + c->tab_w / 2 - (c->x + c->w / 2)) > 1e-9 || fabs(c->tab_y + c->tab_h - c->y) > 1e-9 || c->tab_w != tall.tab_w) tabbed = 0;
    if (fabs(c->line_y - c->y - (open.line_y - open.y)) > 1e-9 || fabs(c->lows_y - c->y - (open.lows_y - open.y)) > 1e-9 || c->pad < 12) riding = 0;
  }
  expect_true("its size and sides never change", still);
  expect_true("the tab stands in the middle of the top edge", tabbed);
  expect_true("everything on the card rides with it", riding);
  expect_true("there is air above the conditions line", open.line_y - open.y >= 10);
  expect_true("and under the week", open.y + open.h - (open.week_y + open.week_h) >= 10);
  expect_true("a day keeps clear of its pill's ends", open.names_y - open.week_y >= 10 && open.week_y + open.week_h - open.lows_y >= 10);
  expect_true("the hairline lies between the line and the week", open.rule_y > open.line_y + open.line_h && open.rule_y < open.week_y);
  expect_true("day, icon, high, low, top to bottom",
              open.week_y < open.names_y && open.names_y < open.icons_y && open.icons_y < open.highs_y && open.highs_y < open.lows_y && open.lows_y < open.week_y + open.week_h);
  expect_true("with room for each", open.highs_y - open.icons_y >= 14 && open.lows_y - open.highs_y >= 11);

  /* The slide. */
  const double T = KAPS_CITY_DRAWER_SECONDS;
  expect_true("the slide takes about a third of a second", T >= 0.25 && T <= 0.5);
  expect_near("it starts where it slid_to", kaps_city_drawer(0, 1, 0), 0, 0);
  expect_near("and is open when its time is up", kaps_city_drawer(0, 1, T), 1, 0);
  expect_near("and stays open", kaps_city_drawer(0, 1, 99), 1, 0);
  expect_near("half way at half time", kaps_city_drawer(0, 1, T / 2), 0.5, 1e-9);
  expect_true("it starts gently", kaps_city_drawer(0, 1, T * 0.1) < 0.05);
  expect_true("and ends gently", kaps_city_drawer(0, 1, T * 0.9) > 0.95);
  int widening = 1;
  double slid_to = 0;
  for (int i = 0; i <= 40; i++) {
    double at = kaps_city_drawer(0, 1, T * i / 40);
    if (at < slid_to || at > 1) widening = 0;
    slid_to = at;
  }
  expect_true("always opening", widening);
  expect_near("shutting starts open", kaps_city_drawer(1, 0, 0), 1, 0);
  expect_near("and ends shut", kaps_city_drawer(1, 0, T), 0, 0);
  expect_near("half way at half time too", kaps_city_drawer(1, 0, T / 2), 0.5, 1e-9);
  expect_near("turned round half way, it goes back from where it slid_to", kaps_city_drawer(0.4, 0, 0), 0.4, 0);
  expect_near("and can open again from there", kaps_city_drawer(0.4, 1, T), 1, 0);
  expect_near("a clock that went backwards moves nothing", kaps_city_drawer(0, 1, -1), 0, 0);
  expect_near("a time that is not a number shows it arrived", kaps_city_drawer(0, 1, NAN), 1, 0);
  expect_int("an open week stays for just under 30 seconds", kaps_city_drawer_timed_out(29.9), 0);
  expect_int("then shuts by itself", kaps_city_drawer_timed_out(30), 1);

  /* Touches. */
  double first_slot = kaps_city_card_slot(&open, 0), last_slot = kaps_city_card_slot(&open, 6), slot_step = kaps_city_card_slot(&open, 1) - first_slot;
  expect_near("the week's columns are one step apart", kaps_city_card_slot(&open, 4) - kaps_city_card_slot(&open, 3), slot_step, 1e-9);
  expect_near("as far from the left padding as from the right", first_slot - (open.x + open.pad), open.x + open.w - open.pad - last_slot, 1e-9);
  expect_true("wide enough for a day's temperatures", slot_step >= 34);
  int tab_hits = 1;
  for (int i = 0; i < 3; i++) {
    const kaps_city_card *c = cards[i];
    const double mid = c->x + c->w / 2;
    if (!kaps_city_card_tab_at(c, mid, c->tab_y + c->tab_h / 2) || !kaps_city_card_tab_at(c, mid, c->tab_y - 6)) tab_hits = 0;
    if (!kaps_city_card_tab_at(c, c->tab_x + 2, c->tab_y + 3) || !kaps_city_card_tab_at(c, c->tab_x + c->tab_w - 2, c->y - 1)) tab_hits = 0;
    if (kaps_city_card_tab_at(c, mid, c->tab_y - 30) || kaps_city_card_tab_at(c, c->x + 20, c->tab_y + 4) || kaps_city_card_tab_at(c, NAN, c->tab_y + 4)) tab_hits = 0;
  }
  expect_true("a touch on the tab or just above it counts; one well above or beside it does not", tab_hits);
  expect_int("on the open card the conditions line counts too", kaps_city_card_tab_at(&open, open.x + open.pad, open.line_y + 4), 1);
  expect_int("but not off its side", kaps_city_card_tab_at(&open, open.x - 4, open.line_y + 4), 0);
  expect_int("the week's rows are not the tab", kaps_city_card_tab_at(&open, kaps_city_card_slot(&open, 3), open.icons_y), 0);
  int each_day = 1;
  const double rows[4] = {open.names_y, open.icons_y, open.highs_y, open.lows_y};
  for (int day = 0; day < 7; day++) {
    for (int row = 0; row < 4; row++) {
      if (kaps_city_card_day_at(&open, kaps_city_card_slot(&open, day), rows[row], 7) != day) each_day = 0;
    }
  }
  expect_true("anywhere down a day's column picks it", each_day);
  expect_int("a tap a little off still finds the nearest day", kaps_city_card_day_at(&open, kaps_city_card_slot(&open, 2) + slot_step * 0.4, open.icons_y, 7), 2);
  expect_int("past half way it is the next day", kaps_city_card_day_at(&open, kaps_city_card_slot(&open, 2) + slot_step * 0.6, open.icons_y, 7), 3);
  expect_int("a tap on the conditions line picks no day", kaps_city_card_day_at(&open, kaps_city_card_slot(&open, 3), open.line_y + 4, 7), -1);
  expect_int("nor one on the tab", kaps_city_card_day_at(&open, kaps_city_card_slot(&open, 3), open.tab_y + 4, 7), -1);
  expect_int("nor one off its side", kaps_city_card_day_at(&open, open.x - 4, open.icons_y, 7), -1);
  expect_int("nor one on a day the forecast does not reach", kaps_city_card_day_at(&open, kaps_city_card_slot(&open, 5), open.icons_y, 4), -1);
  expect_int("a thumb landing just under the card still counts", kaps_city_card_day_at(&open, last_slot, open.y + open.h + 4, 7), 6);
  expect_int("a place that is not a number picks nothing", kaps_city_card_day_at(&open, NAN, open.icons_y, 7), -1);
  expect_int("while it is still moving there are no days to pick", kaps_city_card_day_at(&half, kaps_city_card_slot(&open, 3), half.icons_y, 7), -1);

  return check_done();
}
