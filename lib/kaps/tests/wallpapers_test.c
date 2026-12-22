/* The wallpaper gallery's registry. */
#include "check.h"
#include "wallpapers.h"

int main(void) {
  expect_int("three wallpapers ship", (long)kaps_wallpaper_count(), 3);
  expect_str("the first is Still", kaps_wallpaper_at(0)->title, "Still");
  expect_str("the second is Weather (text)", kaps_wallpaper_at(1)->title, "Weather (text)");
  expect_str("the third is City", kaps_wallpaper_at(2)->title, "City");
  expect_true("an index past the end is NULL", kaps_wallpaper_at(3) == NULL);
  expect_str("Still is the default", kaps_wallpaper_default_id(), "still");
  expect_str("a known id is found", kaps_wallpaper_lookup("weather-text")->id, "weather-text");
  expect_str("an unknown id falls back to Still", kaps_wallpaper_lookup("aquarium")->id, "still");
  expect_str("a NULL id falls back to Still", kaps_wallpaper_lookup(NULL)->id, "still");
  expect_true("Weather (text) uses the weather service", kaps_wallpaper_uses(kaps_wallpaper_lookup("weather-text"), "weather"));
  expect_true("Still uses no service", !kaps_wallpaper_uses(kaps_wallpaper_lookup("still"), "weather"));
  expect_true("nothing uses a NULL service", !kaps_wallpaper_uses(kaps_wallpaper_lookup("weather-text"), NULL));

  /* Each wallpaper is a small app with its own settings. */
  const kaps_wallpaper_info *city = kaps_wallpaper_lookup("city");
  expect_true("City uses the weather service", kaps_wallpaper_uses(city, "weather"));
  expect_true("City draws its own clock", city->draws_clock);
  expect_true("Still leaves the clock to Home", !kaps_wallpaper_lookup("still")->draws_clock);
  expect_int("City has two settings", (long)kaps_wallpaper_setting_count(city), 2);
  expect_int("Still has none", (long)kaps_wallpaper_setting_count(kaps_wallpaper_lookup("still")), 0);
  expect_true("a setting past the end is NULL", kaps_wallpaper_setting_at(city, 2) == NULL);
  const kaps_wallpaper_setting *pet = kaps_wallpaper_setting_lookup(city, "pet");
  expect_str("the first setting is the pet", kaps_wallpaper_setting_at(city, 0)->key, "pet");
  expect_str("with a title to show", pet->title, "Pet on the balcony");
  expect_int("a cat, a beagle or none", (long)kaps_wallpaper_option_count(pet), 3);
  expect_str("the second choice is the beagle", kaps_wallpaper_option_at(pet, 1)->title, "Beagle");
  expect_true("a choice past the end is NULL", kaps_wallpaper_option_at(pet, 3) == NULL);
  expect_str("a saved choice is found", kaps_wallpaper_option_lookup(pet, "beagle")->id, "beagle");
  expect_str("an unknown choice falls back to the cat", kaps_wallpaper_option_lookup(pet, "dragon")->id, "cat");
  expect_str("no saved choice is the cat", kaps_wallpaper_option_lookup(pet, NULL)->id, "cat");
  expect_str("the billboards start on", kaps_wallpaper_option_lookup(kaps_wallpaper_setting_lookup(city, "billboards"), NULL)->id, "on");
  expect_true("an unknown setting is NULL", kaps_wallpaper_setting_lookup(city, "volume") == NULL);
  expect_true("a NULL setting key is NULL", kaps_wallpaper_setting_lookup(city, NULL) == NULL);
  expect_true("a wallpaper without settings has no pet", kaps_wallpaper_setting_lookup(kaps_wallpaper_lookup("still"), "pet") == NULL);
  return check_done();
}
