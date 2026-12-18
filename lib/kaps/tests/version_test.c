/* Host tests for the version string. `make test` builds and runs them on the Mac. */
#include "check.h"
#include "version.h"

int main(void) {
  /* make test passes the same KAPS_VERSION to the library and to this test. */
  expect_str("kaps_version_string returns the version from the build", kaps_version_string(), KAPS_VERSION);
  return check_done();
}
