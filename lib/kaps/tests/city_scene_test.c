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

/* Runs the pet for `seconds` in small steps and writes the poses it passes through, as digits. */
static kaps_city_pet watch(kaps_city_pet pet, kaps_city_pet_pose wants, double seconds, char *seen, size_t size) {
  size_t count = 0;
  seen[count++] = (char)('0' + pet.pose);
  for (double t = 0; t < seconds; t += 0.1) {
    pet = kaps_city_pet_step(pet, wants, 0.1);
    if (seen[count - 1] != (char)('0' + pet.pose) && count + 1 < size) seen[count++] = (char)('0' + pet.pose);
  }
  seen[count] = '\0';
  return pet;
}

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
  kaps_city_place mid = kaps_city_sun_place(13 * 60, sunrise, sunset, &frame);
  kaps_city_place eleven = kaps_city_sun_place(11 * 60, sunrise, sunset, &frame);
  kaps_city_place set = kaps_city_sun_place(sunset, sunrise, sunset, &frame);
  expect_near("the sun rises from behind the skyline", rise.y, frame.skyline, 2);
  expect_near("and sets behind it", set.y, frame.skyline, 2);
  expect_near("through the middle of the day it rests at the top of the screen", mid.y, frame.top, 0);
  expect_near("already there at eleven", eleven.y, frame.top, 0);
  expect_true("and keeps drifting across while it rests", eleven.x < mid.x);
  expect_true("it rises and sets on different sides", rise.x != set.x);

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
  expect_int("mid-minute one train stands", (long)kaps_city_trains(30, along), 1);
  expect_near("at rest", along[0], 0, 0);
  expect_int("as the minute turns one leaves and one approaches", (long)kaps_city_trains(0, along), 2);
  expect_near("the leaving train starts from rest, without a jump", along[0], 0, 0);
  expect_true("the next train is still far down the line", along[1] > 5);
  kaps_city_trains(3, along);
  expect_true("the old train pulls toward the balcony", along[0] < 0);
  expect_int("once it has arrived there is one train", (long)kaps_city_trains(KAPS_CITY_TRAIN_ARRIVED, along), 1);
  expect_near("standing at rest", along[0], 0, 0);
  int closer = 1;
  kaps_city_trains(0, along);
  double before = along[1];
  for (double s = 0.1; s < KAPS_CITY_TRAIN_ARRIVED; s += 0.1) {
    size_t count = kaps_city_trains(s, along);
    if (along[count - 1] > before + 1e-9) closer = 0;
    before = along[count - 1];
  }
  expect_true("the arriving train only comes closer", closer);

  kaps_city_point still = kaps_city_along_track(300, 400, 0, 100, 200, 400);
  expect_near("at rest nothing moves", still.x, 300, 0);
  kaps_city_point far = kaps_city_along_track(300, 400, 9, 100, 200, 400);
  expect_near("ten times farther is a tenth of the way from the vanishing point", far.x, 120, 0.01);
  expect_near("in both directions", far.y, 220, 0.01);
  expect_near("and a tenth the size", far.scale, 0.1, 1e-9);
  expect_near("half as far is twice the size", kaps_city_along_track(300, 400, -0.5, 100, 200, 400).scale, 2, 1e-9);

  /* Traffic. */
  expect_near("a car starts where it is drawn", kaps_city_car_along(0, 1500, -1, 0, 852, 2000), 0, 1e-9);
  double near_move = kaps_city_along_track(700, 1500, kaps_city_car_along(1, 1500, -1, 0, 852, 2000), 428, 852, 1500).y - 1500;
  double far_move = kaps_city_along_track(560, 1100, kaps_city_car_along(1, 1100, -1, 0, 852, 2000), 428, 852, 1100).y - 1100;
  expect_true("toward the balcony is down the screen, faster when close", near_move > far_move && far_move > 0);
  int on_avenue = 1, seen = 0;
  for (double second = 0; second < 600; second += 5) {
    double y = kaps_city_along_track(700, 1500, kaps_city_car_along(second, 1500, -1, 0, 852, 2000), 428, 852, 1500).y;
    if (y <= 852 + 30 || y >= 2000 + 90) on_avenue = 0;
    if (y > 852 + 150) seen++;
  }
  expect_true("the car stays on the avenue", on_avenue);
  expect_true("and spends most of its loop where it can be seen", seen > 60);
  expect_near("by day all the traffic is out", kaps_city_traffic(0), 1, 0);
  expect_true("at night about a third", kaps_city_traffic(1) < 0.5 && kaps_city_traffic(1) > 0.2);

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

  /* The pet. */
  const kaps_city_weather *dry = kaps_city_weather_of(KAPS_CITY_CLEAR);
  expect_int("the pet sleeps at night", kaps_city_pet_wants(2 * 60, dry), KAPS_CITY_PET_SLEEP);
  expect_int("sits up for sunrise", kaps_city_pet_wants(7 * 60, dry), KAPS_CITY_PET_SIT);
  expect_int("and for sunset", kaps_city_pet_wants(18 * 60 + 30, dry), KAPS_CITY_PET_SIT);
  expect_int("is in for breakfast", kaps_city_pet_wants(8 * 60 + 30, dry), KAPS_CITY_PET_AWAY);
  expect_int("naps late in the morning", kaps_city_pet_wants(11 * 60, dry), KAPS_CITY_PET_SLEEP);
  expect_int("goes in when it rains", kaps_city_pet_wants(11 * 60, kaps_city_weather_of(KAPS_CITY_RAIN)), KAPS_CITY_PET_AWAY);
  expect_int("and when it snows", kaps_city_pet_wants(2 * 60, kaps_city_weather_of(KAPS_CITY_SNOW)), KAPS_CITY_PET_AWAY);
  char seen_poses[16];
  kaps_city_pet pet = watch((kaps_city_pet){KAPS_CITY_PET_SLEEP, 100}, KAPS_CITY_PET_AWAY, 20, seen_poses, sizeof seen_poses);
  expect_str("a sleeping pet that leaves stretches, then walks off", seen_poses, "0342");
  expect_int("and is then away", pet.pose, KAPS_CITY_PET_AWAY);
  watch((kaps_city_pet){KAPS_CITY_PET_AWAY, 100}, KAPS_CITY_PET_SLEEP, 30, seen_poses, sizeof seen_poses);
  expect_str("a pet that comes back walks in, sits, and only then curls up", seen_poses, "2510");
  watch((kaps_city_pet){KAPS_CITY_PET_AWAY, 100}, KAPS_CITY_PET_SIT, 30, seen_poses, sizeof seen_poses);
  expect_str("or stays sitting", seen_poses, "251");
  watch((kaps_city_pet){KAPS_CITY_PET_SLEEP, 0}, KAPS_CITY_PET_SLEEP, 60, seen_poses, sizeof seen_poses);
  expect_str("a settled pet stays put", seen_poses, "0");
  watch((kaps_city_pet){KAPS_CITY_PET_SLEEP, 50}, KAPS_CITY_PET_SIT, 20, seen_poses, sizeof seen_poses);
  expect_str("a waking pet stretches before it sits", seen_poses, "031");
  pet = kaps_city_pet_step((kaps_city_pet){KAPS_CITY_PET_SIT, 10}, KAPS_CITY_PET_AWAY, 0.1);
  expect_int("a sitting pet walks straight off", pet.pose, KAPS_CITY_PET_WALK_OUT);
  expect_near("a pet coming back starts from the far end", kaps_city_pet_walk_of((kaps_city_pet){KAPS_CITY_PET_WALK_IN, 0}).along, 1, 0);
  int steps[2] = {0, 0}, forward = 1;
  double walked = -1;
  while (pet.pose == KAPS_CITY_PET_WALK_OUT) {
    kaps_city_pet_walk walk = kaps_city_pet_walk_of(pet);
    if (walk.along < walked || walk.along > 1) forward = 0;
    walked = walk.along;
    steps[walk.step] = 1;
    pet = kaps_city_pet_step(pet, KAPS_CITY_PET_AWAY, 0.1);
  }
  expect_true("a walking pet only goes forward", forward);
  expect_true("two walking drawings alternate", steps[0] && steps[1]);
  expect_true("it walks the whole way before it is gone", walked > 0.95);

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
  return check_done();
}
