/* World clocks: a city's time, its day, its difference, and when to ask for its offset. */
#include "check.h"
#include "world_clock.h"

#define UTC_2252 82320L /* 22:52 UTC on 1 January 1970 */

int main(void) {
  char buf[32];
  kaps_world_clock_time(UTC_2252, 19800, 0, buf, sizeof buf);
  expect_str("a city's time in 12 hour style", buf, "4:22 AM");
  kaps_world_clock_time(UTC_2252, 19800, 1, buf, sizeof buf);
  expect_str("and in 24 hour style", buf, "4:22");
  kaps_world_clock_time(UTC_2252, -18000, 0, buf, sizeof buf);
  expect_str("west of UTC", buf, "5:52 PM");

  expect_str("a city past midnight is tomorrow", kaps_world_clock_day(UTC_2252, 19800, -18000), "Tomorrow");
  expect_str("a city on the same date is today", kaps_world_clock_day(UTC_2252, -36000, -18000), "Today");
  expect_str("a city still on the day before is yesterday", kaps_world_clock_day(UTC_2252, -18000, 19800), "Yesterday");
  expect_str("the iPod's own zone is today", kaps_world_clock_day(UTC_2252, -18000, -18000), "Today");

  kaps_world_clock_difference(19800, -18000, buf, sizeof buf);
  expect_str("a city ahead, with a half hour", buf, "+10:30");
  kaps_world_clock_difference(0, -18000, buf, sizeof buf);
  expect_str("whole hours ahead", buf, "+5:00");
  kaps_world_clock_difference(-28800, -18000, buf, sizeof buf);
  expect_str("a city behind", buf, "-3:00");
  kaps_world_clock_difference(20700, 0, buf, sizeof buf);
  expect_str("a quarter hour", buf, "+5:45");
  kaps_world_clock_difference(3600, 3600, buf, sizeof buf);
  expect_str("no difference", buf, "Same time");

  expect_int("an offset never fetched is due", kaps_world_clock_offset_due(0, 0, 1000000), 1);
  expect_int("a fresh one isn't", kaps_world_clock_offset_due(1000000 - 1799, 1000000 - 1799, 1000000), 0);
  expect_int("after 30 minutes it is due", kaps_world_clock_offset_due(1000000 - 1800, 1000000 - 1800, 1000000), 1);
  expect_int("one from the future is due", kaps_world_clock_offset_due(1000500, 0, 1000000), 1);
  expect_int("after a failed try it waits", kaps_world_clock_offset_due(0, 1000000 - 299, 1000000), 0);
  expect_int("and tries again 5 minutes later", kaps_world_clock_offset_due(0, 1000000 - 300, 1000000), 1);
  return check_done();
}
