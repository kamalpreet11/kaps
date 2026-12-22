/* The wallpaper gallery: each wallpaper is a small app that fills Home behind
 * the clock and may read core services. Register one in wallpapers.c; its view
 * lives in app/ (KapsWallpapers.m picks the class for each id). */
#ifndef KAPS_WALLPAPERS_H
#define KAPS_WALLPAPERS_H

#include <stddef.h>

/* One choice of a setting. */
typedef struct {
  const char *id;    /* what is saved: "beagle" */
  const char *title; /* what is shown: "Beagle" */
} kaps_wallpaper_option;

/* A setting of a wallpaper: a short list of choices, the first being the default. */
typedef struct {
  const char *key;                      /* "pet" */
  const char *title;                    /* "Pet on the balcony" */
  const kaps_wallpaper_option *options; /* ends with an option whose id is NULL */
} kaps_wallpaper_setting;

typedef struct {
  const char *id;
  const char *title;
  const char *const *services;            /* the core service ids it reads, NULL-terminated */
  const kaps_wallpaper_setting *settings; /* ends with a setting whose key is NULL; NULL for none */
  int draws_clock;                        /* it shows the time itself, so Home hides its own clock */
} kaps_wallpaper_info;

size_t kaps_wallpaper_count(void);
const kaps_wallpaper_info *kaps_wallpaper_at(size_t index); /* NULL past the end */
const char *kaps_wallpaper_default_id(void);
/* The wallpaper with `id`, or the default for an unknown or NULL id. */
const kaps_wallpaper_info *kaps_wallpaper_lookup(const char *id);
int kaps_wallpaper_uses(const kaps_wallpaper_info *wallpaper, const char *service_id);

/* A wallpaper's own settings: each wallpaper is a small app. */
size_t kaps_wallpaper_setting_count(const kaps_wallpaper_info *wallpaper);
const kaps_wallpaper_setting *kaps_wallpaper_setting_at(const kaps_wallpaper_info *wallpaper, size_t index); /* NULL past the end */
const kaps_wallpaper_setting *kaps_wallpaper_setting_lookup(const kaps_wallpaper_info *wallpaper, const char *key);
size_t kaps_wallpaper_option_count(const kaps_wallpaper_setting *setting);
const kaps_wallpaper_option *kaps_wallpaper_option_at(const kaps_wallpaper_setting *setting, size_t index); /* NULL past the end */
/* The option with `id`, or the setting's default for an unknown or NULL id. */
const kaps_wallpaper_option *kaps_wallpaper_option_lookup(const kaps_wallpaper_setting *setting, const char *id);

#endif
