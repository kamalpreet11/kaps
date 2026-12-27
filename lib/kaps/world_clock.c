#include "world_clock.h"

#include <stdio.h>
#include <time.h>

#include "clock.h"

#define DAY_SECONDS 86400L

/* The whole days since the epoch on a clock `offset` seconds east of UTC. */
static long day_number(long utc, long offset) {
  long t = utc + offset;
  return t >= 0 ? t / DAY_SECONDS : -((-t + DAY_SECONDS - 1) / DAY_SECONDS);
}

size_t kaps_world_clock_time(long utc, long city_offset, int use_24h, char *buf, size_t size) {
  time_t t = (time_t)(utc + city_offset);
  struct tm tm;
  gmtime_r(&t, &tm);
  return kaps_clock_time_text(&tm, use_24h, buf, size);
}

const char *kaps_world_clock_day(long utc, long city_offset, long local_offset) {
  long apart = day_number(utc, city_offset) - day_number(utc, local_offset);
  return apart > 0 ? "Tomorrow" : apart < 0 ? "Yesterday" : "Today";
}

size_t kaps_world_clock_difference(long city_offset, long local_offset, char *buf, size_t size) {
  long apart = city_offset - local_offset;
  long minutes = (apart < 0 ? -apart : apart) / 60;
  int n = apart == 0 ? snprintf(buf, size, "Same time")
                     : snprintf(buf, size, "%c%ld:%02ld", apart < 0 ? '-' : '+', minutes / 60, minutes % 60);
  if (n < 0 || (size_t)n >= size) {
    if (size) buf[0] = '\0';
    return 0;
  }
  return (size_t)n;
}

/* Whether something that happened at `when` is `age` seconds old; never (0) and the future count as old. */
static int older(long when, long now, long age) { return when <= 0 || when > now || now - when >= age; }

int kaps_world_clock_offset_due(long fetched, long attempted, long now) {
  return older(fetched, now, KAPS_WORLD_CLOCK_REFRESH_SECONDS) && older(attempted, now, KAPS_WORLD_CLOCK_RETRY_SECONDS);
}
