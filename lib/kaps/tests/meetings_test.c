/* Meetings: the phone's list, the next one, the block that is on, and the tile's look. */
#include <stdlib.h>

#include "check.h"
#include "meetings.h"

static int read(const char *json, kaps_meetings *m) { return kaps_meetings_read(json, strlen(json), m); }

/* The next meeting's start, or -1 for none. */
static long next_start(const kaps_meetings *m, long now) {
  const kaps_meeting *next = kaps_meetings_next(m, now);
  return next ? next->start : -1;
}

static void expect_rgb(const char *name, kaps_rgb got, int r, int g, int b) {
  if (abs(got.r - r) <= 1 && abs(got.g - g) <= 1 && abs(got.b - b) <= 1) {
    printf("ok   %s\n", name);
  } else {
    printf("FAIL %s: got %d,%d,%d, want %d,%d,%d\n", name, got.r, got.g, got.b, r, g, b);
    check_failures++;
  }
}

static void payloads(void) {
  kaps_meetings m;
  memset(&m, 0, sizeof m);
  expect_int("a list reads", read("{\"v\":1,\"updated\":1000,\"events\":[{\"start\":300,\"end\":400},{\"start\":100,\"end\":200}]}", &m), 1);
  expect_int("with when the phone made it", m.updated, 1000);
  expect_int("and its events", (long)m.count, 2);
  expect_int("sorted by start", m.events[0].start, 100);
  expect_int("with each end", m.events[1].end, 400);

  expect_int("an empty list reads", read("{\"v\":1,\"updated\":2000,\"events\":[]}", &m), 1);
  expect_int("as no meetings", (long)m.count, 0);
  expect_int("made later", m.updated, 2000);

  expect_int("another version is refused", read("{\"v\":2,\"updated\":3000,\"events\":[]}", &m), 0);
  expect_int("and changes nothing", m.updated, 2000);
  expect_int("no version is refused", read("{\"updated\":3000,\"events\":[]}", &m), 0);
  expect_int("bad JSON is refused", read("{\"v\":1,\"updated\":3000,\"events\":[", &m), 0);
  expect_int("a list without events is refused", read("{\"v\":1,\"updated\":3000}", &m), 0);
  expect_int("a list without its time is refused", read("{\"v\":1,\"events\":[]}", &m), 0);
  expect_int("an array is refused", read("[]", &m), 0);
  expect_int("nothing at all is refused", kaps_meetings_read("", 0, &m), 0);
  expect_int("still unchanged", m.updated, 2000);

  expect_int("an event that ends before it starts is dropped",
             read("{\"v\":1,\"updated\":1,\"events\":[{\"start\":500,\"end\":400},{\"start\":100,\"end\":100},{\"start\":10,\"end\":20},{\"start\":\"x\"}]}", &m), 1);
  expect_int("leaving the good one", (long)m.count, 1);
  expect_int("which is the right one", m.events[0].start, 10);

  char big[4096] = "{\"v\":1,\"updated\":1,\"events\":[";
  for (int i = 0; i < 40; i++) {
    char one[64];
    snprintf(one, sizeof one, "%s{\"start\":%d,\"end\":%d}", i ? "," : "", 1000 + i * 100, 1050 + i * 100);
    strcat(big, one);
  }
  strcat(big, "]}");
  expect_int("a long list reads", read(big, &m), 1);
  expect_int("and keeps the first 32", (long)m.count, 32);
}

static void rules(void) {
  kaps_meetings m;
  read("{\"v\":1,\"updated\":1000,\"events\":[{\"start\":100,\"end\":200},{\"start\":200,\"end\":300},{\"start\":250,\"end\":400},{\"start\":500,\"end\":600}]}", &m);
  long end = 0;

  expect_int("before the first, it is next", next_start(&m, 50), 100);
  expect_int("one that is on isn't next", next_start(&m, 150), 200);
  expect_int("after the block, the last is next", next_start(&m, 450), 500);
  expect_true("after them all, none is", kaps_meetings_next(&m, 600) == NULL);

  expect_int("before a meeting none is on", kaps_meetings_on(&m, 99, &end), 0);
  expect_int("it is on from its start", kaps_meetings_on(&m, 100, &end), 1);
  expect_int("touching and overlapping meetings run as one block", end, 400);
  expect_int("it is on until just before the block ends", kaps_meetings_on(&m, 399, &end), 1);
  expect_int("and off at the end", kaps_meetings_on(&m, 400, &end), 0);
  expect_int("a later one is its own block", kaps_meetings_on(&m, 550, &end), 1);
  expect_int("ending at its end", end, 600);

  expect_int("the next change is the first start", kaps_meetings_next_change(&m, 50), 100);
  expect_int("during a block it is the block's end", kaps_meetings_next_change(&m, 150), 400);
  expect_int("between blocks it is the next start", kaps_meetings_next_change(&m, 450), 500);
  expect_int("after them all there is none", kaps_meetings_next_change(&m, 700), 0);

  expect_int("a list under an hour old is fresh", kaps_meetings_stale(&m, 1000 + 3599), 0);
  expect_int("at an hour it is stale", kaps_meetings_stale(&m, 1000 + 3600), 1);
  memset(&m, 0, sizeof m);
  expect_int("no list yet isn't stale", kaps_meetings_stale(&m, 99999), 0);
  expect_true("and has no next meeting", kaps_meetings_next(&m, 0) == NULL);
  expect_int("and nothing on", kaps_meetings_on(&m, 0, &end), 0);
}

static void words(void) {
  char buf[40];
  kaps_meetings_countdown(3 * 86400 + 4 * 3600 + 12 * 60, buf, sizeof buf);
  expect_str("days, hours and minutes", buf, "3d 4h 12m");
  kaps_meetings_countdown(2 * 3600 + 42 * 60, buf, sizeof buf);
  expect_str("hours and minutes", buf, "2h 42m");
  kaps_meetings_countdown(42 * 60, buf, sizeof buf);
  expect_str("minutes alone", buf, "42m");
  kaps_meetings_countdown(2 * 3600, buf, sizeof buf);
  expect_str("whole hours have no minutes", buf, "2h");
  kaps_meetings_countdown(86400 + 5 * 60, buf, sizeof buf);
  expect_str("a part that is zero is left out", buf, "1d 5m");
  kaps_meetings_countdown(41 * 60 + 1, buf, sizeof buf);
  expect_str("a part of a minute counts as a whole one", buf, "42m");
  kaps_meetings_countdown(30, buf, sizeof buf);
  expect_str("the last seconds are one minute", buf, "1m");
  kaps_meetings_countdown(0, buf, sizeof buf);
  expect_str("none left is now", buf, "now");

  /* 1 January 1970 was a Thursday. Now is 10:00 that day on the iPod's clock, UTC-5. */
  long now = 15 * 3600, offset = -18000;
  kaps_meetings_at_text(19 * 3600, now, offset, 0, buf, sizeof buf);
  expect_str("a meeting today has its time", buf, "at 2:00 PM");
  kaps_meetings_at_text(19 * 3600, now, offset, 1, buf, sizeof buf);
  expect_str("in 24 hour style too", buf, "at 14:00");
  kaps_meetings_at_text(86400 + 14 * 3600 + 30 * 60, now, offset, 0, buf, sizeof buf);
  expect_str("one on another day has the day", buf, "at Fri 9:30 AM");
  kaps_meetings_at_text(4 * 86400 + 14 * 3600 + 30 * 60, now, offset, 1, buf, sizeof buf);
  expect_str("days later, in 24 hour style", buf, "at Mon 9:30");
  kaps_meetings_at_text(86400 + 3600, now, offset, 0, buf, sizeof buf);
  expect_str("the day is the iPod's, not UTC's", buf, "at 8:00 PM");
}

static void look(void) {
  kaps_tile_look none, far, hour, mid, late, amber, ten, red, due;
  kaps_meetings_tile_look(-1, &none);
  kaps_meetings_tile_look(90 * 60, &far);
  kaps_meetings_tile_look(60 * 60, &hour);
  kaps_meetings_tile_look(38 * 60, &mid);
  kaps_meetings_tile_look(25 * 60, &late);
  kaps_meetings_tile_look(15 * 60, &amber);
  kaps_meetings_tile_look(10 * 60, &ten);
  kaps_meetings_tile_look(5 * 60, &red);
  kaps_meetings_tile_look(0, &due);

  expect_rgb("with no meeting the tile is dark", none.left, 0x17, 0x1a, 0x22);
  expect_rgb("from edge to edge", none.right, 0x17, 0x1a, 0x22);
  expect_rgb("with white text", none.text, 255, 255, 255);
  expect_rgb("an amber ring", none.ring, 0xEF, 0x9F, 0x27);
  expect_rgb("more than an hour away it is dark too", far.right, 0x17, 0x1a, 0x22);
  expect_rgb("with an amber badge", far.badge, 0xEF, 0x9F, 0x27);
  expect_rgb("and dark words on it", far.badge_text, 0x41, 0x24, 0x02);
  expect_rgb("at an hour exactly it is still dark", hour.right, 0x17, 0x1a, 0x22);

  expect_true("inside the hour the right side warms first", mid.right.r > mid.left.r && mid.left.r > hour.left.r);
  expect_true("and keeps warming", late.right.r > mid.right.r && late.left.r > mid.left.r);
  expect_rgb("its text is still white", mid.text, 255, 255, 255);

  expect_rgb("at 15 minutes it is amber", amber.left, 0xF4, 0xA9, 0x3A);
  expect_rgb("deeper on the right", amber.right, 0xD9, 0x86, 0x1A);
  expect_rgb("with dark text", amber.text, 0x2a, 0x17, 0x01);
  expect_rgb("a dark badge", amber.badge, 0x41, 0x24, 0x02);
  expect_rgb("and light words on it", amber.badge_text, 0xFA, 0xC7, 0x75);

  expect_true("between amber and red it reddens", ten.left.g < amber.left.g && ten.left.g > red.left.g);
  expect_rgb("at 5 minutes it is red", red.left, 0xE8, 0x50, 0x4E);
  expect_rgb("deeper on the right", red.right, 0xA3, 0x2D, 0x2D);
  expect_rgb("with white text", red.text, 255, 255, 255);
  expect_rgb("a white badge", red.badge, 255, 255, 255);
  expect_rgb("and red words on it", red.badge_text, 0xA3, 0x2D, 0x2D);
  expect_rgb("a white ring", red.ring, 255, 255, 255);
  expect_rgb("and it stays red until the meeting starts", due.left, 0xE8, 0x50, 0x4E);
}

int main(void) {
  payloads();
  rules();
  words();
  look();
  return check_done();
}
