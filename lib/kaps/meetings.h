/* Meetings: the list the phone publishes, and what the iPod works out from it
 * with its own clock: the next meeting, whether one is on, the countdown and
 * the owner's tile's colours. Only start and end times ever arrive. Times are
 * seconds since the epoch. */
#ifndef KAPS_MEETINGS_H
#define KAPS_MEETINGS_H

#include <stddef.h>

#include "rgb.h"

#define KAPS_MEETINGS_TOPIC "kaps/ipod/meetings"
#define KAPS_MEETINGS_MAX 32
#define KAPS_MEETINGS_STALE_SECONDS (60 * 60)

typedef struct {
  long start, end;
} kaps_meeting;

typedef struct {
  long updated; /* when the phone made the list; 0 for no list yet */
  size_t count;
  kaps_meeting events[KAPS_MEETINGS_MAX]; /* sorted by start, then end */
} kaps_meetings;

/* Reads {"v":1,"updated":…,"events":[{"start":…,"end":…}]}. Returns 1, or 0 and
 * leaves `out` alone for anything that isn't right. An event that doesn't end
 * after it starts is dropped, and only the first 32 are kept. */
int kaps_meetings_read(const char *json, size_t len, kaps_meetings *out);

/* The next meeting to start after `now`, or NULL. One already on isn't next. */
const kaps_meeting *kaps_meetings_next(const kaps_meetings *m, long now);

/* 1 while a meeting is on, with the end of the block in `block_end`: meetings
 * that touch or overlap run together. */
int kaps_meetings_on(const kaps_meetings *m, long now, long *block_end);

/* When what the iPod shows changes next: the block's end while one is on,
 * else the next start. 0 for never. */
long kaps_meetings_next_change(const kaps_meetings *m, long now);

/* 1 when the list is over an hour old. No list yet isn't stale, just missing. */
int kaps_meetings_stale(const kaps_meetings *m, long now);

/* The time left, minutes rounded up, with only the parts it has: "3d 4h 12m",
 * "2h 42m", "42m", and "now" for none left. Returns the length written. */
size_t kaps_meetings_countdown(long seconds, char *buf, size_t size);

/* "at 2:00 PM", or with the day when it isn't today on the iPod's clock:
 * "at Mon 9:30 AM". Returns the length written. */
size_t kaps_meetings_at_text(long start, long now, long local_offset, int use_24h, char *buf, size_t size);

/* The owner's tile for the time left: a gradient from `left` to `right`, and
 * the colours that read on it. Dark at an hour or more (or with no meeting,
 * `seconds_left` below 0), amber at 15 minutes, red from 5. */
typedef struct {
  kaps_rgb left, right;
  kaps_rgb text, quiet;       /* the name, and the line under the badge */
  kaps_rgb badge, badge_text; /* the pill and its words */
  kaps_rgb ring;              /* round the picture */
} kaps_tile_look;

void kaps_meetings_tile_look(long seconds_left, kaps_tile_look *out);

#endif
