#include "services.h"

#include <stdio.h>
#include <string.h>

/* Every core service Kaps runs. */
static const kaps_service_info services[] = {
    {"network", "Network"},
    {"weather", "Weather"},
    {"chat", "Chat"},
    {"summon", "Summon"},
    {"glance", "Glance"},
};

#define SERVICE_COUNT (sizeof services / sizeof services[0])

size_t kaps_service_count(void) { return SERVICE_COUNT; }

const kaps_service_info *kaps_service_at(size_t index) { return index < SERVICE_COUNT ? &services[index] : NULL; }

const kaps_service_info *kaps_service_lookup(const char *id) {
  if (id == NULL) return NULL;
  for (size_t i = 0; i < SERVICE_COUNT; i++) {
    if (strcmp(services[i].id, id) == 0) return &services[i];
  }
  return NULL;
}

int kaps_services_should_run(int kaps_in_front, int locked) { return kaps_in_front && !locked; }

size_t kaps_service_state_dir(const char *root, const char *id, char *buf, size_t size) {
  if (id == NULL || id[0] == '\0' || strchr(id, '/') || strstr(id, "..")) return 0;
  int n = snprintf(buf, size, "%s/services/%s", root, id);
  if (n < 0 || (size_t)n >= size) {
    if (size) buf[0] = '\0';
    return 0;
  }
  return (size_t)n;
}
