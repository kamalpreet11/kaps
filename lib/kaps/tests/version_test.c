/* Host tests for the shared Kaps library. `make test` builds and runs them on the Mac. */
#include <stdio.h>
#include <string.h>

#include "version.h"

static int failures = 0;

static void expect_str(const char *name, const char *got, const char *want) {
  if (strcmp(got, want) == 0) {
    printf("ok   %s\n", name);
  } else {
    printf("FAIL %s: got \"%s\", want \"%s\"\n", name, got, want);
    failures++;
  }
}

int main(void) {
  /* make test passes the same KAPS_VERSION to the library and to this test. */
  expect_str("kaps_version_string returns the version from the build", kaps_version_string(), KAPS_VERSION);
  return failures == 0 ? 0 : 1;
}
