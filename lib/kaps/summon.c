#include "summon.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "json.h"

void kaps_summon_init(kaps_summon *s) { memset(s, 0, sizeof *s); }

static void set_id(char dst[KAPS_SUMMON_ID_SIZE], const char *id) { snprintf(dst, KAPS_SUMMON_ID_SIZE, "%s", id); }

static int active(const kaps_summon *s) { return s->id[0] && strcmp(s->id, s->cleared) != 0; }

kaps_summon_state kaps_summon_state_of(const kaps_summon *s) {
  if (s->sending[0]) return KAPS_SUMMON_SENDING;
  if (active(s)) return KAPS_SUMMON_ACTIVE;
  return s->failed ? KAPS_SUMMON_FAILED : KAPS_SUMMON_IDLE;
}

int kaps_summon_begin(kaps_summon *s, const char *id) {
  if (s->sending[0] || active(s)) return 0;
  s->failed = 0;
  set_id(s->sending, id);
  return 1;
}

void kaps_summon_confirmed(kaps_summon *s, const char *id) {
  if (s->sending[0] && strcmp(s->sending, id) == 0) kaps_summon_heard(s, id);
}

void kaps_summon_give_up(kaps_summon *s) {
  if (s->sending[0] == '\0') return;
  s->sending[0] = '\0';
  s->failed = 1;
}

void kaps_summon_forget_failure(kaps_summon *s) { s->failed = 0; }

void kaps_summon_heard(kaps_summon *s, const char *id) {
  set_id(s->id, id);
  if (strcmp(s->sending, id) == 0) s->sending[0] = '\0';
  if (active(s)) s->failed = 0;
}

void kaps_summon_heard_clear(kaps_summon *s, const char *id) { set_id(s->cleared, id); }

void kaps_summon_write(kaps_buf *out, const char *id, long at) {
  kaps_json_writer w;
  kaps_jw_init(&w, out);
  kaps_jw_begin_object(&w);
  kaps_jw_key(&w, "id");
  kaps_jw_string(&w, id);
  kaps_jw_key(&w, "at");
  kaps_jw_int(&w, at);
  kaps_jw_end_object(&w);
}

int kaps_summon_read_id(const char *json, size_t len, char id[KAPS_SUMMON_ID_SIZE]) {
  char err[64];
  kaps_json *root = kaps_json_parse(json, len, err, sizeof err);
  const kaps_json *value = kaps_json_get(root, "id");
  const char *text = kaps_json_string(value);
  int ok = text != NULL && kaps_json_string_length(value) == KAPS_SUMMON_ID_SIZE - 1 &&
           strspn(text, "0123456789abcdef") == KAPS_SUMMON_ID_SIZE - 1;
  if (ok) set_id(id, text);
  kaps_json_free(root);
  return ok;
}

int kaps_summon_read_owner(const char *json, size_t len, char owner[KAPS_OWNER_SIZE]) {
  char err[64];
  kaps_json *root = kaps_json_parse(json, len, err, sizeof err);
  const kaps_json *value = kaps_json_get(root, "owner");
  const char *text = kaps_json_string(value);
  int ok = 0;
  if (text != NULL) {
    size_t size = kaps_json_string_length(value), characters = 0;
    while (size && *text == ' ') text++, size--;
    while (size && text[size - 1] == ' ') size--;
    ok = size > 0 && size < KAPS_OWNER_SIZE;
    for (size_t i = 0; ok && i < size; i++) {
      unsigned char c = (unsigned char)text[i];
      if (c < 0x20 || c == 0x7f) ok = 0;
      if ((c & 0xc0) != 0x80) characters++;
    }
    if (characters > KAPS_OWNER_MAX) ok = 0;
    if (ok) {
      memcpy(owner, text, size);
      owner[size] = '\0';
    }
  }
  kaps_json_free(root);
  return ok;
}

int kaps_summon_is_picture(const void *data, size_t len) {
  return len >= 3 && len <= KAPS_AVATAR_MAX && memcmp(data, "\xff\xd8\xff", 3) == 0;
}

void kaps_summon_title(const kaps_summon *s, const char *owner, char *buf, size_t size) {
  switch (kaps_summon_state_of(s)) {
    case KAPS_SUMMON_IDLE: snprintf(buf, size, "Summon %s", owner); break;
    case KAPS_SUMMON_SENDING: snprintf(buf, size, "Calling %s", owner); break;
    case KAPS_SUMMON_ACTIVE: snprintf(buf, size, "%s has been summoned", owner); break;
    case KAPS_SUMMON_FAILED: snprintf(buf, size, "Couldn't reach %s", owner); break;
  }
}

void kaps_summon_detail(const kaps_summon *s, char *buf, size_t size) {
  const char *text = "";
  switch (kaps_summon_state_of(s)) {
    case KAPS_SUMMON_IDLE: text = "Press and hold"; break;
    case KAPS_SUMMON_SENDING: break;
    case KAPS_SUMMON_ACTIVE: text = "Waiting for an answer"; break;
    case KAPS_SUMMON_FAILED: text = "Try again."; break;
  }
  snprintf(buf, size, "%s", text);
}

void kaps_summon_meeting_line(const kaps_summon *s, const char *owner, char *buf, size_t size) {
  switch (kaps_summon_state_of(s)) {
    case KAPS_SUMMON_IDLE: snprintf(buf, size, "Press and hold to summon %s", owner); break;
    case KAPS_SUMMON_FAILED: snprintf(buf, size, "Couldn't reach %s. Try again.", owner); break;
    default: kaps_summon_title(s, owner, buf, size); break;
  }
}

void kaps_summon_initial(const char *owner, char buf[8]) {
  size_t n = owner[0] ? 1 : 0;
  while (n && n < 4 && ((unsigned char)owner[n] & 0xc0) == 0x80) n++;
  memcpy(buf, owner, n);
  buf[n] = '\0';
  if (n == 1) buf[0] = (char)toupper((unsigned char)buf[0]);
}
