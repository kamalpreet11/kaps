/* The sun and moon dial's rules: a 24 hour ring with midnight at the top, the
 * sky's colour round it, the moon's phase, and the words written on the ring.
 * Angles are degrees clockwise from the top. Times are seconds since the epoch. */
#ifndef KAPS_SOLAR_DIAL_H
#define KAPS_SOLAR_DIAL_H

#include <stddef.h>

#define KAPS_DIAL_LABEL_GAP 6.0 /* degrees between sunrise or sunset and its label */

typedef struct {
  unsigned char r, g, b;
} kaps_rgb;

/* Where the city's wall clock stands at `utc`: 0 at midnight, 180 at noon. In [0, 360). */
double kaps_dial_angle(long utc, long utc_offset);

/* The ring's colour at `angle`: night, blue hour, golden and daylight around
 * the two events, blended between. Without a sun (`has_sun` 0) it is all night. */
kaps_rgb kaps_dial_sky(double angle, double sunrise_angle, double sunset_angle, int has_sun);

/* The moon. `phase` is a share of the synodic month: 0 new, 0.5 full. */
int kaps_dial_phase_index(double phase);        /* 0 new, 2 first quarter, 4 full, 6 third quarter */
const char *kaps_dial_phase_name(double phase); /* "WANING GIBBOUS" */
int kaps_dial_lit_percent(double phase);        /* 0 to 100 */
int kaps_dial_waxing(double phase);             /* 1 while the dark side is on the left */

/* The words on the ring. Each returns the length written; a missing phase or time writes "". */
size_t kaps_dial_phase_label(double phase, char *buf, size_t size);                                 /* "WANING GIBBOUS 90%" */
size_t kaps_dial_event_label(const char *word, long utc, long utc_offset, char *buf, size_t size); /* "SUNRISE 07:50" */
size_t kaps_dial_time_label(long utc, long utc_offset, char *buf, size_t size);                    /* "22:52" */

/* Whether the hour number at `hour` (0, 6, 12 or 18) shows: the one within 30 degrees of the hand hides. */
int kaps_dial_hour_shows(int hour, double hand_angle);

/* The stretch of ring a label `width` degrees long takes. A flipped label lies
 * on the lower half and reads left to right, from `to` back to `from`. */
typedef struct {
  double from, to;
  int flipped;
} kaps_dial_span;

kaps_dial_span kaps_dial_span_after(double angle, double width);   /* begins a gap after `angle` */
kaps_dial_span kaps_dial_span_before(double angle, double width);  /* ends a gap before `angle` */
kaps_dial_span kaps_dial_span_centred(double angle, double width); /* centred on `angle` */

#endif
