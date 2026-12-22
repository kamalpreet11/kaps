#include "wallpapers.h"

#include <string.h>

static const char *const no_services[] = {NULL};
static const char *const weather_only[] = {"weather", NULL};

/* The city wallpaper's settings. */
static const kaps_wallpaper_option city_pets[] = {{"cat", "Cat"}, {"beagle", "Beagle"}, {"none", "None"}, {NULL, NULL}};
static const kaps_wallpaper_option on_off[] = {{"on", "On"}, {"off", "Off"}, {NULL, NULL}};
static const kaps_wallpaper_setting city_settings[] = {
    {"pet", "Pet on the balcony", city_pets},
    {"billboards", "Billboards", on_off},
    {NULL, NULL, NULL},
};

/* Every wallpaper in the gallery; the first is the default. */
static const kaps_wallpaper_info wallpapers[] = {
    {"still", "Still", no_services, NULL, 0},
    {"weather-text", "Weather (text)", weather_only, NULL, 0},
    {"city", "City", weather_only, city_settings, 1},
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

size_t kaps_wallpaper_setting_count(const kaps_wallpaper_info *wallpaper) {
  size_t count = 0;
  if (wallpaper != NULL && wallpaper->settings != NULL) {
    while (wallpaper->settings[count].key != NULL) count++;
  }
  return count;
}

const kaps_wallpaper_setting *kaps_wallpaper_setting_at(const kaps_wallpaper_info *wallpaper, size_t index) {
  return index < kaps_wallpaper_setting_count(wallpaper) ? &wallpaper->settings[index] : NULL;
}

const kaps_wallpaper_setting *kaps_wallpaper_setting_lookup(const kaps_wallpaper_info *wallpaper, const char *key) {
  if (key == NULL) return NULL;
  for (size_t i = 0; i < kaps_wallpaper_setting_count(wallpaper); i++) {
    if (strcmp(wallpaper->settings[i].key, key) == 0) return &wallpaper->settings[i];
  }
  return NULL;
}

size_t kaps_wallpaper_option_count(const kaps_wallpaper_setting *setting) {
  size_t count = 0;
  if (setting != NULL) {
    while (setting->options[count].id != NULL) count++;
  }
  return count;
}

const kaps_wallpaper_option *kaps_wallpaper_option_at(const kaps_wallpaper_setting *setting, size_t index) {
  return index < kaps_wallpaper_option_count(setting) ? &setting->options[index] : NULL;
}

const kaps_wallpaper_option *kaps_wallpaper_option_lookup(const kaps_wallpaper_setting *setting, const char *id) {
  if (setting == NULL) return NULL;
  if (id != NULL) {
    for (size_t i = 0; i < kaps_wallpaper_option_count(setting); i++) {
      if (strcmp(setting->options[i].id, id) == 0) return &setting->options[i];
    }
  }
  return &setting->options[0];
}
