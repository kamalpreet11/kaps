#include "clock.h"

#include <math.h>
#include <stdio.h>

static const char *const weekdays[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
static const char *const months[] = {"January", "February", "March",     "April",   "May",      "June",
                                     "July",    "August",   "September", "October", "November", "December"};

static size_t written(int n, size_t size) {
  if (n < 0) return 0;
  return (size_t)n < size ? (size_t)n : (size ? size - 1 : 0);
}

size_t kaps_clock_time_text(const struct tm *t, int use_24h, char *buf, size_t size) {
  if (use_24h) return written(snprintf(buf, size, "%d:%02d", t->tm_hour, t->tm_min), size);
  int hour = t->tm_hour % 12;
  if (hour == 0) hour = 12;
  return written(snprintf(buf, size, "%d:%02d %s", hour, t->tm_min, t->tm_hour < 12 ? "AM" : "PM"), size);
}

size_t kaps_clock_date_text(const struct tm *t, char *buf, size_t size) {
  int wday = t->tm_wday >= 0 && t->tm_wday < 7 ? t->tm_wday : 0;
  int mon = t->tm_mon >= 0 && t->tm_mon < 12 ? t->tm_mon : 0;
  return written(snprintf(buf, size, "%s, %s %d", weekdays[wday], months[mon], t->tm_mday), size);
}

double kaps_clock_delay_to_next_minute(double now) {
  double into = fmod(now, 60.0);
  if (into < 0) into += 60.0;
  return 60.0 - into;
}
