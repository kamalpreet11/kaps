/* The clock's text and its minute tick. */
#include "check.h"
#include "clock.h"

static struct tm at(int year, int month, int day, int hour, int minute, int second, int weekday) {
  struct tm t;
  memset(&t, 0, sizeof t);
  t.tm_year = year - 1900;
  t.tm_mon = month - 1;
  t.tm_mday = day;
  t.tm_hour = hour;
  t.tm_min = minute;
  t.tm_sec = second;
  t.tm_wday = weekday; /* 0 is Sunday */
  return t;
}

int main(void) {
  char buf[64];
  struct tm evening = at(2026, 12, 18, 21, 5, 30, 5);
  struct tm midnight = at(2026, 1, 4, 0, 0, 0, 0);
  struct tm noon = at(2026, 7, 1, 12, 30, 0, 3);

  kaps_clock_time_text(&evening, 1, buf, sizeof buf);
  expect_str("24-hour time pads the minutes", buf, "21:05");
  kaps_clock_time_text(&evening, 0, buf, sizeof buf);
  expect_str("12-hour time shows PM in the evening", buf, "9:05 PM");
  kaps_clock_time_text(&midnight, 0, buf, sizeof buf);
  expect_str("12-hour time shows midnight as 12 AM", buf, "12:00 AM");
  kaps_clock_time_text(&midnight, 1, buf, sizeof buf);
  expect_str("24-hour time shows midnight as 0:00", buf, "0:00");
  kaps_clock_time_text(&noon, 0, buf, sizeof buf);
  expect_str("12-hour time shows noon as 12 PM", buf, "12:30 PM");

  kaps_clock_date_text(&evening, buf, sizeof buf);
  expect_str("the date names the weekday, month and day", buf, "Friday, December 18");
  kaps_clock_date_text(&midnight, buf, sizeof buf);
  expect_str("the date handles Sunday and January", buf, "Sunday, January 4");

  expect_near("the next tick waits until the next minute", kaps_clock_delay_to_next_minute(1000.0 * 60 + 15.25), 44.75,
              0.001);
  expect_near("on the minute exactly, the next tick is a full minute away", kaps_clock_delay_to_next_minute(60.0 * 7),
              60.0, 0.001);
  return check_done();
}
