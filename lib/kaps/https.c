#include "https.h"

#include <mach/mach_time.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define DEFAULT_MAX_BODY (1024 * 1024)

long long kaps_monotonic_ms(void) {
  static mach_timebase_info_data_t base;
  if (base.denom == 0) mach_timebase_info(&base);
  return (long long)(mach_absolute_time() * base.numer / base.denom / 1000000ULL) + 1;
}

void kaps_https_result_free(kaps_https_result *result) { kaps_buf_free(&result->body); }

static kaps_net_error exchange(const kaps_https_request *req, const kaps_url *url, kaps_tls *tls, kaps_https_result *res) {
  const char *method = req->method ? req->method : "GET";
  kaps_buf head;
  kaps_buf_init(&head);
  if (kaps_http_request_text(&head, method, url, req->headers, req->header_count, req->body_len) != 0) {
    kaps_buf_free(&head);
    return KAPS_NET_BAD_URL;
  }
  kaps_net_error error = kaps_tls_write_all(tls, head.data, head.len);
  kaps_buf_free(&head);
  if (error == KAPS_NET_OK && req->body_len > 0) error = kaps_tls_write_all(tls, req->body, req->body_len);
  if (error != KAPS_NET_OK) return error;

  kaps_http_response reply;
  kaps_http_response_init(&reply, req->max_body ? req->max_body : DEFAULT_MAX_BODY);
  char chunk[4096];
  kaps_http_state state = KAPS_HTTP_MORE;
  while (state == KAPS_HTTP_MORE) {
    long n = kaps_tls_read(tls, chunk, sizeof chunk, &error);
    if (n < 0) break;
    state = n == 0 ? kaps_http_response_finish(&reply) : kaps_http_response_feed(&reply, chunk, (size_t)n);
  }
  if (state == KAPS_HTTP_DONE) {
    error = KAPS_NET_OK;
    res->status = reply.status;
    snprintf(res->content_type, sizeof res->content_type, "%s", reply.content_type);
    res->body = reply.body; /* hand the buffer over */
    kaps_buf_init(&reply.body);
  } else if (state == KAPS_HTTP_FAILED) {
    error = reply.error == KAPS_HTTP_ERR_TOO_LARGE ? KAPS_NET_TOO_LARGE : KAPS_NET_BAD_REPLY;
  }
  kaps_http_response_free(&reply);
  return error;
}

void kaps_https_fetch(const kaps_https_request *req, kaps_https_result *res) {
  memset(res, 0, sizeof *res);
  kaps_buf_init(&res->body);
  long long start = kaps_monotonic_ms();
  kaps_url url;
  if (kaps_url_parse(req->url, &url) != 0) {
    res->error = KAPS_NET_BAD_URL;
  } else if (req->tls.ca_file == NULL || access(req->tls.ca_file, R_OK) != 0) {
    res->error = KAPS_NET_CA_FILE;
  } else {
    kaps_tls *tls;
    res->error = kaps_tls_connect(url.host, url.port, &req->tls, &tls);
    if (res->error == KAPS_NET_OK) {
      snprintf(res->tls_version, sizeof res->tls_version, "%s", kaps_tls_version(tls));
      snprintf(res->cipher, sizeof res->cipher, "%s", kaps_tls_cipher(tls));
      res->error = exchange(req, &url, tls, res);
      kaps_tls_close(tls);
    }
  }
  res->elapsed_ms = (long)(kaps_monotonic_ms() - start);
}
