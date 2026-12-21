/* https:// URLs: parsing, and percent-encoding for query values. */
#ifndef KAPS_URL_H
#define KAPS_URL_H

#include "buf.h"

typedef struct {
  char host[256];
  unsigned short port;
  char path[2048]; /* path and query, always starting with "/" */
} kaps_url;

/* Returns 0, or -1 for anything that isn't a well-formed https:// URL. */
int kaps_url_parse(const char *text, kaps_url *url);

/* Appends `text` with everything but RFC 3986 unreserved characters
 * percent-encoded (UTF-8 bytes one by one). Returns 0, or -1 if memory ran out. */
int kaps_url_encode(kaps_buf *out, const char *text);

#endif
