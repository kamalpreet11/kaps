/* The app registry and the two app slots beside Home. Register a new app in
 * the table in slots.c; the app's view is registered in app/KapsAppPages.m. */
#ifndef KAPS_SLOTS_H
#define KAPS_SLOTS_H

#include <stddef.h>

typedef struct {
  const char *id;
  const char *title;
} kaps_app_info;

typedef enum { KAPS_SLOT_LEFT, KAPS_SLOT_RIGHT } kaps_slot;

typedef struct {
  const char *left;  /* app id */
  const char *right; /* app id */
} kaps_slots;

kaps_slots kaps_slots_default(void);

/* The app a slot shows. An unknown id shows the empty app. */
const kaps_app_info *kaps_slot_app(const kaps_slots *slots, kaps_slot slot);

/* The registered app with this id, or the empty app. Never NULL. */
const kaps_app_info *kaps_app_lookup(const char *id);

size_t kaps_app_count(void);

#endif
