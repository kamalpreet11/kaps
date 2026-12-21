/* The wallpaper gallery's registry. */
#include "check.h"
#include "wallpapers.h"

int main(void) {
  expect_int("two wallpapers ship", (long)kaps_wallpaper_count(), 2);
  expect_str("the first is Still", kaps_wallpaper_at(0)->title, "Still");
  expect_str("the second is Weather (text)", kaps_wallpaper_at(1)->title, "Weather (text)");
  expect_true("an index past the end is NULL", kaps_wallpaper_at(2) == NULL);
  expect_str("Still is the default", kaps_wallpaper_default_id(), "still");
  expect_str("a known id is found", kaps_wallpaper_lookup("weather-text")->id, "weather-text");
  expect_str("an unknown id falls back to Still", kaps_wallpaper_lookup("aquarium")->id, "still");
  expect_str("a NULL id falls back to Still", kaps_wallpaper_lookup(NULL)->id, "still");
  expect_true("Weather (text) uses the weather service", kaps_wallpaper_uses(kaps_wallpaper_lookup("weather-text"), "weather"));
  expect_true("Still uses no service", !kaps_wallpaper_uses(kaps_wallpaper_lookup("still"), "weather"));
  expect_true("nothing uses a NULL service", !kaps_wallpaper_uses(kaps_wallpaper_lookup("weather-text"), NULL));
  return check_done();
}
