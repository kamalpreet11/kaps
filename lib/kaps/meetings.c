#include "meetings.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "clock.h"
#include "json.h"

#define DAY_SECONDS 86400L

static int by_start(const void *a, const void *b) {
  const kaps_meeting *x = a, *y = b;
  if (x->start != y->start) return x->start < y->start ? -1 : 1;
  return x->end < y->end ? -1 : x->end > y->end;
}

int kaps_meetings_read(const char *json, size_t len, kaps_meetings *out) {
  char why[64];
  kaps_json *root = kaps_json_parse(json, len, why, sizeof why);
  if (root == NULL) return 0;
  const kaps_json *events = kaps_json_get(root, "events");
  double updated = kaps_json_number(kaps_json_get(root, "updated"), NAN);
  if (kaps_json_type_of(root) != KAPS_JSON_OBJECT || kaps_json_number(kaps_json_get(root, "v"), 0) != 1 ||
      kaps_json_type_of(events) != KAPS_JSON_ARRAY || isnan(updated)) {
    kaps_json_free(root);
    return 0;
  }
  kaps_meetings read;
  memset(&read, 0, sizeof read);
  read.updated = (long)updated;
  size_t listed = kaps_json_count(events);
  /* Sort every usable event before cutting the list, so the 32 kept are the earliest. */
  kaps_meeting *all = listed ? malloc(listed * sizeof *all) : NULL;
  size_t usable = 0;
  for (size_t i = 0; all != NULL && i < listed; i++) {
    const kaps_json *event = kaps_json_at(events, i);
    double start = kaps_json_number(kaps_json_get(event, "start"), NAN);
    double end = kaps_json_number(kaps_json_get(event, "end"), NAN);
    if (isnan(start) || isnan(end) || end <= start) continue;
    all[usable].start = (long)start;
    all[usable].end = (long)end;
    usable++;
  }
  if (usable) qsort(all, usable, sizeof *all, by_start);
  read.count = usable < KAPS_MEETINGS_MAX ? usable : KAPS_MEETINGS_MAX;
  if (read.count) memcpy(read.events, all, read.count * sizeof *all);
  free(all);
  kaps_json_free(root);
  *out = read;
  return 1;
}

const kaps_meeting *kaps_meetings_next(const kaps_meetings *m, long now) {
  for (size_t i = 0; i < m->count; i++) {
    if (m->events[i].start > now) return &m->events[i];
  }
  return NULL;
}

int kaps_meetings_on(const kaps_meetings *m, long now, long *block_end) {
  long end = 0;
  int on = 0;
  /* The events are in start order, so one pass carries the block's end forward. */
  for (size_t i = 0; i < m->count; i++) {
    const kaps_meeting *e = &m->events[i];
    if (!on) {
      if (e->start <= now && now < e->end) {
        on = 1;
        end = e->end;
      }
    } else if (e->start <= end && e->end > end) {
      end = e->end;
    }
  }
  if (on && block_end) *block_end = end;
  return on;
}

long kaps_meetings_next_change(const kaps_meetings *m, long now) {
  long end;
  if (kaps_meetings_on(m, now, &end)) return end;
  const kaps_meeting *next = kaps_meetings_next(m, now);
  return next ? next->start : 0;
}

int kaps_meetings_stale(const kaps_meetings *m, long now) {
  return m->updated > 0 && now - m->updated >= KAPS_MEETINGS_STALE_SECONDS;
}

static size_t written(int n, char *buf, size_t size) {
  if (n < 0 || (size_t)n >= size) {
    if (size) buf[0] = '\0';
    return 0;
  }
  return (size_t)n;
}

size_t kaps_meetings_countdown(long seconds, char *buf, size_t size) {
  if (seconds <= 0) return written(snprintf(buf, size, "now"), buf, size);
  long minutes = (seconds + 59) / 60;
  long days = minutes / (24 * 60), hours = minutes / 60 % 24, rest = minutes % 60;
  char text[40] = "";
  size_t used = 0;
  if (days) used += (size_t)snprintf(text + used, sizeof text - used, "%ldd ", days);
  if (hours) used += (size_t)snprintf(text + used, sizeof text - used, "%ldh ", hours);
  if (rest) used += (size_t)snprintf(text + used, sizeof text - used, "%ldm ", rest);
  if (used) text[used - 1] = '\0'; /* the last part's space */
  return written(snprintf(buf, size, "%s", text), buf, size);
}

/* The wall clock `offset` seconds east of UTC. */
static struct tm clock_at(long utc, long offset) {
  time_t t = (time_t)(utc + offset);
  struct tm tm;
  gmtime_r(&t, &tm);
  return tm;
}

size_t kaps_meetings_at_text(long start, long now, long local_offset, int use_24h, char *buf, size_t size) {
  static const char *const days[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  struct tm then = clock_at(start, local_offset), today = clock_at(now, local_offset);
  char time[16];
  kaps_clock_time_text(&then, use_24h, time, sizeof time);
  int same_day = then.tm_year == today.tm_year && then.tm_yday == today.tm_yday;
  return written(same_day ? snprintf(buf, size, "at %s", time) : snprintf(buf, size, "at %s %s", days[then.tm_wday], time),
                 buf, size);
}

/* --- the owner's tile --- */

static const kaps_rgb DARK = {0x17, 0x1a, 0x22};
static const kaps_rgb AMBER_LEFT = {0xF4, 0xA9, 0x3A}, AMBER_RIGHT = {0xD9, 0x86, 0x1A};
static const kaps_rgb RED_LEFT = {0xE8, 0x50, 0x4E}, RED_RIGHT = {0xA3, 0x2D, 0x2D};
static const kaps_rgb WHITE = {255, 255, 255};
static const kaps_rgb AMBER = {0xEF, 0x9F, 0x27}, INK = {0x41, 0x24, 0x02};

#define WARM_FROM 60.0 /* minutes left when the tile starts to warm */
#define AMBER_AT 15.0
#define RED_AT 5.0

static kaps_rgb blend(kaps_rgb a, kaps_rgb b, double share) {
  kaps_rgb c = {(unsigned char)lround(a.r + (b.r - a.r) * share), (unsigned char)lround(a.g + (b.g - a.g) * share),
                (unsigned char)lround(a.b + (b.b - a.b) * share)};
  return c;
}

/* How bright a colour looks, 0 to 1. */
static double brightness(kaps_rgb c) { return (0.299 * c.r + 0.587 * c.g + 0.114 * c.b) / 255; }

void kaps_meetings_tile_look(long seconds_left, kaps_tile_look *out) {
  double minutes = seconds_left < 0 ? WARM_FROM : seconds_left / 60.0;
  int reddening = 0;
  if (minutes >= WARM_FROM) {
    out->left = out->right = DARK;
  } else if (minutes > AMBER_AT) {
    /* The warmth comes in from the right: that side leads and the left follows. */
    double share = (WARM_FROM - minutes) / (WARM_FROM - AMBER_AT);
    out->left = blend(DARK, AMBER_LEFT, pow(share, 1.6));
    out->right = blend(DARK, AMBER_RIGHT, pow(share, 0.6));
  } else if (minutes > RED_AT) {
    double share = (AMBER_AT - minutes) / (AMBER_AT - RED_AT);
    out->left = blend(AMBER_LEFT, RED_LEFT, share);
    out->right = blend(AMBER_RIGHT, RED_RIGHT, share);
    reddening = share >= 0.5;
  } else {
    out->left = RED_LEFT;
    out->right = RED_RIGHT;
    reddening = 1;
  }

  /* What reads on it: dark ink on a bright tile, white on a dark or red one. */
  if (brightness(blend(out->left, out->right, 0.5)) > 0.5) {
    kaps_rgb text = {0x2a, 0x17, 0x01}, quiet = {0x5a, 0x34, 0x04}, pale = {0xFA, 0xC7, 0x75};
    out->text = text;
    out->quiet = quiet;
    out->badge = out->ring = INK;
    out->badge_text = pale;
  } else if (reddening) {
    kaps_rgb quiet = {0xFF, 0xD9, 0xD6};
    out->text = out->badge = out->ring = WHITE;
    out->quiet = quiet;
    out->badge_text = RED_RIGHT;
  } else {
    kaps_rgb cool = {0x9a, 0xa0, 0xad}, warm = {0xe6, 0xd5, 0xb0};
    out->text = WHITE;
    out->quiet = blend(cool, warm, minutes >= WARM_FROM ? 0 : (WARM_FROM - minutes) / (WARM_FROM - AMBER_AT));
    out->badge = out->ring = AMBER;
    out->badge_text = INK;
  }
}
