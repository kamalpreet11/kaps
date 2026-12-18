/* The clock's text and its minute tick. */
#ifndef KAPS_CLOCK_H
#define KAPS_CLOCK_H

#include <stddef.h>
#include <time.h>

/* "21:05" with use_24h, "9:05 PM" without. Returns the length written. */
size_t kaps_clock_time_text(const struct tm *t, int use_24h, char *buf, size_t size);

/* "Friday, December 18". Returns the length written. */
size_t kaps_clock_date_text(const struct tm *t, char *buf, size_t size);

/* Seconds from `now` (seconds since the epoch) until the next whole minute, in (0, 60]. */
double kaps_clock_delay_to_next_minute(double now);

#endif
