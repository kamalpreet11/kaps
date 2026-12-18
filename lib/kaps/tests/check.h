/* A tiny test harness for the host tests. Each test file includes it once,
 * calls the expect_* helpers from main(), and returns check_done(). */
#ifndef KAPS_CHECK_H
#define KAPS_CHECK_H

#include <math.h>
#include <stdio.h>
#include <string.h>

static int check_failures = 0;

static inline void expect_str(const char *name, const char *got, const char *want) {
  if (got != NULL && strcmp(got, want) == 0) {
    printf("ok   %s\n", name);
  } else {
    printf("FAIL %s: got \"%s\", want \"%s\"\n", name, got ? got : "(null)", want);
    check_failures++;
  }
}

static inline void expect_int(const char *name, long got, long want) {
  if (got == want) {
    printf("ok   %s\n", name);
  } else {
    printf("FAIL %s: got %ld, want %ld\n", name, got, want);
    check_failures++;
  }
}

static inline void expect_near(const char *name, double got, double want, double tolerance) {
  if (fabs(got - want) <= tolerance) {
    printf("ok   %s\n", name);
  } else {
    printf("FAIL %s: got %.4f, want %.4f (within %.4f)\n", name, got, want, tolerance);
    check_failures++;
  }
}

static inline void expect_true(const char *name, int condition) {
  if (condition) {
    printf("ok   %s\n", name);
  } else {
    printf("FAIL %s\n", name);
    check_failures++;
  }
}

static inline int check_done(void) { return check_failures == 0 ? 0 : 1; }

#endif
