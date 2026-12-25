/* The iPod's own config: endpoints and secret paths that never go in the repo.
 * It lives at KAPS_CONFIG_DIR/kaps.conf as `key = value` lines; # starts a comment. */
#ifndef KAPS_CONFIG_H
#define KAPS_CONFIG_H

#include <stddef.h>

#define KAPS_CONFIG_DIR "/var/mobile/Library/Kaps"
#define KAPS_CONFIG_FILE "kaps.conf"
#define KAPS_CONFIG_MAX 64

typedef struct {
  char key[64];
  char value[512];
} kaps_config_entry;

typedef struct {
  kaps_config_entry entries[KAPS_CONFIG_MAX];
  size_t count;
} kaps_config;

/* Reads `len` bytes of config text. A later line for a key replaces an earlier one. */
void kaps_config_parse(const char *text, size_t len, kaps_config *config);
const char *kaps_config_get(const kaps_config *config, const char *key); /* NULL if missing */

/* One endpoint for Settings → Network: `check.<name>.url`, and optionally
 * `.cert` and `.key`, relative to the config folder unless they start with "/". */
typedef struct {
  char name[32];
  char url[512];
  char cert[512]; /* "" for none */
  char key[512];
} kaps_check;

/* Open-Meteo first, built in, then the config's checks in the order they
 * first appear. Returns how many were written to `out`. */
size_t kaps_config_checks(const kaps_config *config, const char *dir, kaps_check *out, size_t max);

/* How to reach the agent: `agent.url`, `agent.secret`, `agent.cert` and
 * `agent.key`, with paths as for a check. */
typedef struct {
  char url[512];
  char secret[512];
  char cert[512];
  char key[512];
} kaps_agent;

/* Returns 1 when all four are set, and 0 otherwise. */
int kaps_config_agent(const kaps_config *config, const char *dir, kaps_agent *out);

/* How to reach the broker: `mqtt.url` (https:// or wss://), `mqtt.user`,
 * `mqtt.password`, `mqtt.cert` and `mqtt.key`, with paths as for a check. */
typedef struct {
  char url[512]; /* always https:// */
  char user[512];
  char password[512];
  char cert[512];
  char key[512];
} kaps_broker;

/* Returns 1 when all five are set, and 0 otherwise. */
int kaps_config_broker(const kaps_config *config, const char *dir, kaps_broker *out);

/* What may be shown or logged about a secret: "set, 24 characters" or "not set". */
void kaps_config_mask(const char *secret, char *buf, size_t size);

#endif
