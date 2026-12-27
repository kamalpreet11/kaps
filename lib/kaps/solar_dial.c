#include "solar_dial.h"

#include <math.h>
#include <stdio.h>

#define DAY_SECONDS 86400L
#define DEGREES_PER_MINUTE 0.25

static const kaps_rgb NIGHT = {0x0E, 0x12, 0x20};
static const kaps_rgb BLUE_HOUR = {0x1E, 0x2F, 0x6E};
static const kaps_rgb GOLDEN = {0xF4, 0xA2, 0x4A};
static const kaps_rgb DAYLIGHT = {0x58, 0xAE, 0xFF};

/* `value` wrapped into [0, 360). */
static double turn(double value) {
  value = fmod(value, 360.0);
  return value < 0 ? value + 360.0 : value;
}

/* The city's seconds since its midnight. */
static long seconds_of_day(long utc, long utc_offset) {
  long s = (utc + utc_offset) % DAY_SECONDS;
  return s < 0 ? s + DAY_SECONDS : s;
}

double kaps_dial_angle(long utc, long utc_offset) { return seconds_of_day(utc, utc_offset) * 360.0 / DAY_SECONDS; }

static kaps_rgb blend(kaps_rgb a, kaps_rgb b, double share) {
  kaps_rgb c = {(unsigned char)lround(a.r + (b.r - a.r) * share), (unsigned char)lround(a.g + (b.g - a.g) * share),
                (unsigned char)lround(a.b + (b.b - a.b) * share)};
  return c;
}

/* The sky `minutes` after sunrise (negative: before), within an hour of it.
 * Sunset is the same ramp run backwards. */
static kaps_rgb dawn(double minutes) {
  if (minutes <= -60) return NIGHT;
  if (minutes < -30) return blend(NIGHT, BLUE_HOUR, (minutes + 60) / 30);
  if (minutes < -10) return blend(BLUE_HOUR, GOLDEN, (minutes + 30) / 20);
  if (minutes <= 10) return GOLDEN;
  if (minutes < 60) return blend(GOLDEN, DAYLIGHT, (minutes - 10) / 50);
  return DAYLIGHT;
}

/* How far `angle` is past `event`, in minutes, in (-720, 720]. */
static double minutes_past(double angle, double event) {
  double d = turn(angle - event);
  if (d > 180) d -= 360;
  return d / DEGREES_PER_MINUTE;
}

kaps_rgb kaps_dial_sky(double angle, double sunrise_angle, double sunset_angle, int has_sun) {
  if (!has_sun) return NIGHT;
  double since_rise = minutes_past(angle, sunrise_angle);
  double since_set = minutes_past(angle, sunset_angle);
  int near_rise = fabs(since_rise) <= 60, near_set = fabs(since_set) <= 60;
  if (near_rise && (!near_set || fabs(since_rise) <= fabs(since_set))) return dawn(since_rise);
  if (near_set) return dawn(-since_set);
  return turn(angle - sunrise_angle) < turn(sunset_angle - sunrise_angle) ? DAYLIGHT : NIGHT;
}

int kaps_dial_phase_index(double phase) {
  if (isnan(phase)) return 0;
  return (int)(lround(phase * 8) % 8 + 8) % 8;
}

const char *kaps_dial_phase_name(double phase) {
  static const char *const names[8] = {"NEW MOON",  "WAXING CRESCENT", "FIRST QUARTER", "WAXING GIBBOUS",
                                       "FULL MOON", "WANING GIBBOUS",  "THIRD QUARTER", "WANING CRESCENT"};
  return names[kaps_dial_phase_index(phase)];
}

int kaps_dial_lit_percent(double phase) {
  if (isnan(phase)) return 0;
  return (int)lround((1 - cos(2 * M_PI * phase)) / 2 * 100);
}

int kaps_dial_waxing(double phase) {
  if (isnan(phase)) return 0;
  phase -= floor(phase);
  return phase < 0.5;
}

static size_t written(int n, char *buf, size_t size) {
  if (n < 0 || (size_t)n >= size) {
    if (size) buf[0] = '\0';
    return 0;
  }
  return (size_t)n;
}

size_t kaps_dial_phase_label(double phase, char *buf, size_t size) {
  if (isnan(phase)) return written(snprintf(buf, size, "%s", ""), buf, size);
  return written(snprintf(buf, size, "%s %d%%", kaps_dial_phase_name(phase), kaps_dial_lit_percent(phase)), buf, size);
}

size_t kaps_dial_time_label(long utc, long utc_offset, char *buf, size_t size) {
  long s = seconds_of_day(utc, utc_offset);
  return written(snprintf(buf, size, "%02ld:%02ld", s / 3600, s % 3600 / 60), buf, size);
}

size_t kaps_dial_event_label(const char *word, long utc, long utc_offset, char *buf, size_t size) {
  if (utc == 0) return written(snprintf(buf, size, "%s", ""), buf, size);
  char time[8];
  kaps_dial_time_label(utc, utc_offset, time, sizeof time);
  return written(snprintf(buf, size, "%s %s", word, time), buf, size);
}

int kaps_dial_hour_shows(int hour, double hand_angle) {
  double apart = turn(hand_angle - hour * 15.0);
  if (apart > 180) apart = 360 - apart;
  return apart > 30;
}

static kaps_dial_span span(double from, double to) {
  double middle = turn((from + to) / 2);
  kaps_dial_span s = {from, to, middle > 90 && middle < 270};
  return s;
}

kaps_dial_span kaps_dial_span_after(double angle, double width) {
  return span(angle + KAPS_DIAL_LABEL_GAP, angle + KAPS_DIAL_LABEL_GAP + width);
}

kaps_dial_span kaps_dial_span_before(double angle, double width) {
  return span(angle - KAPS_DIAL_LABEL_GAP - width, angle - KAPS_DIAL_LABEL_GAP);
}

kaps_dial_span kaps_dial_span_centred(double angle, double width) { return span(angle - width / 2, angle + width / 2); }
