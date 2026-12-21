/* Reads a recorded reply from lib/kaps/tests/fixtures (tests run from the repo root). */
#ifndef KAPS_FIXTURE_H
#define KAPS_FIXTURE_H

#include <stdio.h>
#include <stdlib.h>

static inline char *read_fixture(const char *name, size_t *len) {
  char path[256];
  snprintf(path, sizeof path, "lib/kaps/tests/fixtures/%s", name);
  FILE *f = fopen(path, "rb");
  if (f == NULL) {
    printf("FAIL cannot open %s\n", path);
    exit(1);
  }
  fseek(f, 0, SEEK_END);
  long size = ftell(f);
  fseek(f, 0, SEEK_SET);
  char *data = malloc((size_t)size + 1);
  *len = fread(data, 1, (size_t)size, f);
  data[*len] = '\0';
  fclose(f);
  return data;
}

#endif
