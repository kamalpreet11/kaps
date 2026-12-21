/* Core services: system-level providers (network checks now, weather and MQTT
 * later) that wallpapers and apps read from. Register one in the table in
 * services.c; its Objective-C class lives in app/. */
#ifndef KAPS_SERVICES_H
#define KAPS_SERVICES_H

#include <stddef.h>

typedef struct {
  const char *id;
  const char *title;
} kaps_service_info;

size_t kaps_service_count(void);
const kaps_service_info *kaps_service_at(size_t index);
const kaps_service_info *kaps_service_lookup(const char *id); /* NULL if unknown */

/* Services run only while Kaps is in front and the iPod is unlocked. */
int kaps_services_should_run(int kaps_in_front, int locked);

/* Where a service keeps its cached data: <root>/services/<id>. Returns the
 * length, or 0 if it didn't fit or the id is empty or holds a "/" or "..". */
size_t kaps_service_state_dir(const char *root, const char *id, char *buf, size_t size);

#endif
