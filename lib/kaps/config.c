#include "config.h"

#include <stdio.h>
#include <string.h>

#define OPEN_METEO_CHECK "https://api.open-meteo.com/v1/forecast?latitude=0&longitude=0&current=temperature_2m"

static void copy_trimmed(char *dst, size_t size, const char *start, const char *end) {
  while (start < end && (*start == ' ' || *start == '\t')) start++;
  while (end > start && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) end--;
  size_t len = (size_t)(end - start);
  if (len >= size) len = size - 1;
  memcpy(dst, start, len);
  dst[len] = '\0';
}

static kaps_config_entry *find(kaps_config *config, const char *key) {
  for (size_t i = 0; i < config->count; i++) {
    if (strcmp(config->entries[i].key, key) == 0) return &config->entries[i];
  }
  return NULL;
}

void kaps_config_parse(const char *text, size_t len, kaps_config *config) {
  memset(config, 0, sizeof *config);
  const char *p = text, *end = text + len;
  while (p < end) {
    const char *nl = memchr(p, '\n', (size_t)(end - p));
    const char *line_end = nl ? nl : end;
    const char *eq = memchr(p, '=', (size_t)(line_end - p));
    const char *first = p;
    while (first < line_end && (*first == ' ' || *first == '\t')) first++;
    if (eq && first < eq && *first != '#') {
      char key[sizeof config->entries[0].key];
      copy_trimmed(key, sizeof key, p, eq);
      kaps_config_entry *entry = find(config, key);
      if (entry == NULL && config->count < KAPS_CONFIG_MAX) {
        entry = &config->entries[config->count++];
        strcpy(entry->key, key);
      }
      if (entry) copy_trimmed(entry->value, sizeof entry->value, eq + 1, line_end);
    }
    p = nl ? nl + 1 : end;
  }
}

const char *kaps_config_get(const kaps_config *config, const char *key) {
  if (key == NULL) return NULL;
  for (size_t i = 0; i < config->count; i++) {
    if (strcmp(config->entries[i].key, key) == 0) return config->entries[i].value;
  }
  return NULL;
}

static void resolve(char *dst, size_t size, const char *dir, const char *path) {
  if (path == NULL || path[0] == '\0') dst[0] = '\0';
  else if (path[0] == '/') snprintf(dst, size, "%s", path);
  else snprintf(dst, size, "%s/%s", dir, path);
}

size_t kaps_config_checks(const kaps_config *config, const char *dir, kaps_check *out, size_t max) {
  size_t n = 0;
  if (n < max) {
    memset(&out[n], 0, sizeof out[n]);
    strcpy(out[n].name, "Open-Meteo");
    strcpy(out[n].url, OPEN_METEO_CHECK);
    n++;
  }
  for (size_t i = 0; i < config->count && n < max; i++) {
    const char *key = config->entries[i].key;
    size_t klen = strlen(key);
    if (strncmp(key, "check.", 6) != 0 || klen <= 10 || strcmp(key + klen - 4, ".url") != 0) continue;
    kaps_check *c = &out[n];
    memset(c, 0, sizeof *c);
    size_t name_len = klen - 10;
    if (name_len >= sizeof c->name) continue;
    memcpy(c->name, key + 6, name_len);
    snprintf(c->url, sizeof c->url, "%s", config->entries[i].value);
    char k[96];
    snprintf(k, sizeof k, "check.%s.cert", c->name);
    resolve(c->cert, sizeof c->cert, dir, kaps_config_get(config, k));
    snprintf(k, sizeof k, "check.%s.key", c->name);
    resolve(c->key, sizeof c->key, dir, kaps_config_get(config, k));
    n++;
  }
  return n;
}

int kaps_config_agent(const kaps_config *config, const char *dir, kaps_agent *out) {
  const char *url = kaps_config_get(config, "agent.url");
  const char *secret = kaps_config_get(config, "agent.secret");
  memset(out, 0, sizeof *out);
  if (url) snprintf(out->url, sizeof out->url, "%s", url);
  if (secret) snprintf(out->secret, sizeof out->secret, "%s", secret);
  resolve(out->cert, sizeof out->cert, dir, kaps_config_get(config, "agent.cert"));
  resolve(out->key, sizeof out->key, dir, kaps_config_get(config, "agent.key"));
  return out->url[0] && out->secret[0] && out->cert[0] && out->key[0];
}

int kaps_config_broker(const kaps_config *config, const char *dir, kaps_broker *out) {
  const char *url = kaps_config_get(config, "mqtt.url");
  const char *user = kaps_config_get(config, "mqtt.user");
  const char *password = kaps_config_get(config, "mqtt.password");
  memset(out, 0, sizeof *out);
  if (url && strncmp(url, "wss://", 6) == 0) snprintf(out->url, sizeof out->url, "https://%s", url + 6);
  else if (url) snprintf(out->url, sizeof out->url, "%s", url);
  if (user) snprintf(out->user, sizeof out->user, "%s", user);
  if (password) snprintf(out->password, sizeof out->password, "%s", password);
  resolve(out->cert, sizeof out->cert, dir, kaps_config_get(config, "mqtt.cert"));
  resolve(out->key, sizeof out->key, dir, kaps_config_get(config, "mqtt.key"));
  return out->url[0] && out->user[0] && out->password[0] && out->cert[0] && out->key[0];
}

void kaps_config_mask(const char *secret, char *buf, size_t size) {
  if (secret == NULL || secret[0] == '\0') snprintf(buf, size, "not set");
  else snprintf(buf, size, "set, %lu characters", (unsigned long)strlen(secret));
}
