/* One HTTPS request, start to finish. Blocks, so call it off the main thread. */
#ifndef KAPS_HTTPS_H
#define KAPS_HTTPS_H

#include <stddef.h>

#include "buf.h"
#include "http.h"
#include "neterr.h"
#include "tls.h"

typedef struct {
  const char *method; /* "GET" when NULL */
  const char *url;
  const kaps_http_header *headers;
  size_t header_count;
  const char *body;
  size_t body_len;
  size_t max_body; /* 0 means 1 MB */
  kaps_tls_options tls;
} kaps_https_request;

typedef struct {
  kaps_net_error error;
  int status;
  char content_type[128];
  kaps_buf body;
  char tls_version[16];
  char cipher[64];
  long elapsed_ms;
} kaps_https_result;

void kaps_https_fetch(const kaps_https_request *request, kaps_https_result *result);
void kaps_https_result_free(kaps_https_result *result);

/* Milliseconds on a clock that only moves forward. */
long long kaps_monotonic_ms(void);

#endif
