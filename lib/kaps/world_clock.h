/* A world clock's rules: another city's time, its day against the iPod's, how
 * far it is from the iPod's time, and when its UTC offset is due again.
 * Offsets are seconds east of UTC; times are seconds since the epoch. */
#ifndef KAPS_WORLD_CLOCK_H
#define KAPS_WORLD_CLOCK_H

#include <stddef.h>

#define KAPS_WORLD_CLOCK_REFRESH_SECONDS (30 * 60)
#define KAPS_WORLD_CLOCK_RETRY_SECONDS (5 * 60)

/* The city's time: "23:48" with use_24h, "11:48 PM" without. Returns the length written. */
size_t kaps_world_clock_time(long utc, long city_offset, int use_24h, char *buf, size_t size);

/* "Today", "Tomorrow" or "Yesterday": the city's date against the iPod's. */
const char *kaps_world_clock_day(long utc, long city_offset, long local_offset);

/* "+10:30", "-5:00" or "Same time". Returns the length written. */
size_t kaps_world_clock_difference(long city_offset, long local_offset, char *buf, size_t size);

/* 1 when the city's offset should be fetched: there is none (`fetched` 0) or it
 * is 30 minutes old, and the last try (`attempted`, 0 for none) was 5 minutes ago or more. */
int kaps_world_clock_offset_due(long fetched, long attempted, long now);

#endif
