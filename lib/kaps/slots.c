#include "slots.h"

#include <string.h>

/* Every app Kaps knows. The first entry is the fallback for unknown ids. */
static const kaps_app_info apps[] = {
    {"empty", "No app assigned"},
    {"summon", "Summon"},
    {"glance", "Glance"},
};

#define APP_COUNT (sizeof apps / sizeof apps[0])

kaps_slots kaps_slots_default(void) {
  kaps_slots slots = {"summon", "glance"};
  return slots;
}

const kaps_app_info *kaps_app_lookup(const char *id) {
  if (id != NULL) {
    for (size_t i = 0; i < APP_COUNT; i++) {
      if (strcmp(apps[i].id, id) == 0) return &apps[i];
    }
  }
  return &apps[0];
}

const kaps_app_info *kaps_slot_app(const kaps_slots *slots, kaps_slot slot) {
  return kaps_app_lookup(slot == KAPS_SLOT_LEFT ? slots->left : slots->right);
}

size_t kaps_app_count(void) { return APP_COUNT; }
