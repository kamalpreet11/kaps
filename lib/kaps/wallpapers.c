#include "wallpapers.h"

#include <string.h>

static const char *const no_services[] = {NULL};
static const char *const weather_only[] = {"weather", NULL};

/* Every wallpaper in the gallery; the first is the default. */
static const kaps_wallpaper_info wallpapers[] = {
    {"still", "Still", no_services},
    {"weather-text", "Weather (text)", weather_only},
};

#define WALLPAPER_COUNT (sizeof wallpapers / sizeof wallpapers[0])

size_t kaps_wallpaper_count(void) { return WALLPAPER_COUNT; }

const kaps_wallpaper_info *kaps_wallpaper_at(size_t index) { return index < WALLPAPER_COUNT ? &wallpapers[index] : NULL; }

const char *kaps_wallpaper_default_id(void) { return wallpapers[0].id; }

const kaps_wallpaper_info *kaps_wallpaper_lookup(const char *id) {
  if (id != NULL) {
    for (size_t i = 0; i < WALLPAPER_COUNT; i++) {
      if (strcmp(wallpapers[i].id, id) == 0) return &wallpapers[i];
    }
  }
  return &wallpapers[0];
}

int kaps_wallpaper_uses(const kaps_wallpaper_info *wallpaper, const char *service_id) {
  if (wallpaper == NULL || service_id == NULL) return 0;
  for (const char *const *s = wallpaper->services; *s; s++) {
    if (strcmp(*s, service_id) == 0) return 1;
  }
  return 0;
}
