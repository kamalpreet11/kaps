#include "version.h"

#ifndef KAPS_VERSION
#error "KAPS_VERSION must be defined by the build"
#endif

const char *kaps_version_string(void) {
  return KAPS_VERSION;
}
