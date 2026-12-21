/* The wallpaper gallery: each wallpaper is a small app that fills Home behind
 * the clock and may read core services. Register one in wallpapers.c; its view
 * lives in app/ (KapsWallpapers.m picks the class for each id). */
#ifndef KAPS_WALLPAPERS_H
#define KAPS_WALLPAPERS_H

#include <stddef.h>

typedef struct {
  const char *id;
  const char *title;
  const char *const *services; /* the core service ids it reads, NULL-terminated */
} kaps_wallpaper_info;

size_t kaps_wallpaper_count(void);
const kaps_wallpaper_info *kaps_wallpaper_at(size_t index); /* NULL past the end */
const char *kaps_wallpaper_default_id(void);
/* The wallpaper with `id`, or the default for an unknown or NULL id. */
const kaps_wallpaper_info *kaps_wallpaper_lookup(const char *id);
int kaps_wallpaper_uses(const kaps_wallpaper_info *wallpaper, const char *service_id);

#endif
