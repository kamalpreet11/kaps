/* HTTP/1.1 over any byte stream: the request text, and an incremental reply parser. */
#ifndef KAPS_HTTP_H
#define KAPS_HTTP_H

#include <stddef.h>

#include "buf.h"
#include "url.h"

typedef struct {
  const char *name;
  const char *value;
} kaps_http_header;

/* The request line and headers, ending with the blank line. Adds Host,
 * User-Agent, Connection: close and, for a body or a POST, Content-Length.
 * Returns 0, or -1 if memory ran out or a header holds a line break. */
int kaps_http_request_text(kaps_buf *out, const char *method, const kaps_url *url, const kaps_http_header *headers,
                           size_t header_count, size_t body_len);

typedef enum { KAPS_HTTP_MORE, KAPS_HTTP_DONE, KAPS_HTTP_FAILED } kaps_http_state;
typedef enum { KAPS_HTTP_ERR_NONE, KAPS_HTTP_ERR_MALFORMED, KAPS_HTTP_ERR_TOO_LARGE, KAPS_HTTP_ERR_TRUNCATED } kaps_http_error;

typedef struct {
  kaps_http_state state;
  kaps_http_error error;
  int status;
  char content_type[128];
  kaps_buf body;
  /* private */
  int phase;
  size_t max_body;
  long content_length; /* -1: not given */
  int chunked;
  size_t chunk_left;
  kaps_buf line;
} kaps_http_response;

/* `max_body` caps the decoded body; a longer one fails with TOO_LARGE. */
void kaps_http_response_init(kaps_http_response *r, size_t max_body);
void kaps_http_response_free(kaps_http_response *r);

/* Feed bytes as they arrive, in pieces of any size. */
kaps_http_state kaps_http_response_feed(kaps_http_response *r, const char *data, size_t len);
/* Call when the connection closes. A reply that wasn't complete fails with TRUNCATED. */
kaps_http_state kaps_http_response_finish(kaps_http_response *r);

#endif
