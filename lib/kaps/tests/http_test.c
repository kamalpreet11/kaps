/* HTTP/1.1 request text and the reply parser. */
#include "check.h"
#include "http.h"

static kaps_http_state feed_all(kaps_http_response *r, const char *text, size_t step) {
  kaps_http_state s = KAPS_HTTP_MORE;
  size_t len = strlen(text);
  for (size_t i = 0; i < len && s == KAPS_HTTP_MORE; i += step) {
    s = kaps_http_response_feed(r, text + i, i + step > len ? len - i : step);
  }
  return s;
}

int main(void) {
  kaps_url u;
  kaps_url_parse("https://api.example.com/v1/x?q=1", &u);
  kaps_buf b;
  kaps_buf_init(&b);
  kaps_http_header h[] = {{"Accept", "application/json"}};
  kaps_http_request_text(&b, "GET", &u, h, 1, 0);
  expect_str("a GET carries the path, host, agent, close and the caller's headers", kaps_buf_cstr(&b),
             "GET /v1/x?q=1 HTTP/1.1\r\nHost: api.example.com\r\nUser-Agent: Kaps/" KAPS_VERSION
             "\r\nConnection: close\r\nAccept: application/json\r\n\r\n");
  kaps_buf_reset(&b);
  kaps_url_parse("https://example.com:8443/hook", &u);
  kaps_http_request_text(&b, "POST", &u, NULL, 0, 17);
  expect_str("a POST names its length, and a non-default port goes in Host", kaps_buf_cstr(&b),
             "POST /hook HTTP/1.1\r\nHost: example.com:8443\r\nUser-Agent: Kaps/" KAPS_VERSION
             "\r\nConnection: close\r\nContent-Length: 17\r\n\r\n");
  kaps_http_header bad[] = {{"X-Evil", "a\r\nInjected: yes"}};
  expect_int("a header with a line break is refused", kaps_http_request_text(&b, "GET", &u, bad, 1, 0), -1);
  kaps_buf_free(&b);

  kaps_http_response r;
  const char *sized = "HTTP/1.1 200 OK\r\nContent-Type: application/json; charset=utf-8\r\nContent-Length: 11\r\n\r\n{\"a\":\"bc\"}\n";
  kaps_http_response_init(&r, 1024);
  expect_int("a Content-Length reply completes", feed_all(&r, sized, 1000), KAPS_HTTP_DONE);
  expect_int("the status is read", r.status, 200);
  expect_str("the content type is read", r.content_type, "application/json; charset=utf-8");
  expect_str("the body is the declared length", kaps_buf_cstr(&r.body), "{\"a\":\"bc\"}\n");
  kaps_http_response_free(&r);

  kaps_http_response_init(&r, 1024);
  expect_int("a reply fed one byte at a time completes", feed_all(&r, sized, 1), KAPS_HTTP_DONE);
  expect_str("byte-at-a-time gives the same body", kaps_buf_cstr(&r.body), "{\"a\":\"bc\"}\n");
  kaps_http_response_free(&r);

  const char *chunked =
      "HTTP/1.1 201 Created\r\ntransfer-encoding: chunked\r\n\r\n4\r\nWiki\r\n6;ext=1\r\npedia \r\nE\r\nin \r\n\r\nchunks.\r\n0\r\nX-Trailer: t\r\n\r\n";
  kaps_http_response_init(&r, 1024);
  expect_int("a chunked reply completes", feed_all(&r, chunked, 3), KAPS_HTTP_DONE);
  expect_int("its status is read", r.status, 201);
  expect_str("chunks are joined, extensions and trailers dropped", kaps_buf_cstr(&r.body), "Wikipedia in \r\n\r\nchunks.");
  kaps_http_response_free(&r);

  kaps_http_response_init(&r, 1024);
  feed_all(&r, "HTTP/1.1 404 Not Found\r\nContent-Type: text/plain\r\n\r\nnope, gone", 5);
  expect_int("a reply without a length ends when the connection closes", kaps_http_response_finish(&r), KAPS_HTTP_DONE);
  expect_str("the body is everything until the close", kaps_buf_cstr(&r.body), "nope, gone");
  expect_int("a 404 is a reply, not an error", r.status, 404);
  kaps_http_response_free(&r);

  kaps_http_response_init(&r, 1024);
  expect_int("a 204 has no body", feed_all(&r, "HTTP/1.1 204 No Content\r\n\r\n", 100), KAPS_HTTP_DONE);
  kaps_http_response_free(&r);

  kaps_http_response_init(&r, 1024);
  feed_all(&r, "HTTP/1.1 200 OK\r\nContent-Length: 10\r\n\r\nabc", 100);
  expect_int("a short Content-Length body fails at close", kaps_http_response_finish(&r), KAPS_HTTP_FAILED);
  expect_int("it fails as truncated", r.error, KAPS_HTTP_ERR_TRUNCATED);
  kaps_http_response_free(&r);

  kaps_http_response_init(&r, 1024);
  feed_all(&r, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nab", 100);
  expect_int("a chunked reply cut mid-chunk fails at close", kaps_http_response_finish(&r), KAPS_HTTP_FAILED);
  kaps_http_response_free(&r);

  kaps_http_response_init(&r, 1024);
  kaps_http_response_feed(&r, "HTTP/1.1 200", 12);
  expect_int("a reply cut in the status line fails at close", kaps_http_response_finish(&r), KAPS_HTTP_FAILED);
  kaps_http_response_free(&r);

  kaps_http_response_init(&r, 8);
  expect_int("a body over the limit fails", feed_all(&r, "HTTP/1.1 200 OK\r\nContent-Length: 9\r\n\r\n123456789", 100),
             KAPS_HTTP_FAILED);
  expect_int("it fails as too large", r.error, KAPS_HTTP_ERR_TOO_LARGE);
  kaps_http_response_free(&r);

  kaps_http_response_init(&r, 8);
  expect_int("a chunked body over the limit fails", feed_all(&r, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n9\r\n123456789\r\n0\r\n\r\n", 4),
             KAPS_HTTP_FAILED);
  kaps_http_response_free(&r);

  kaps_http_response_init(&r, 1024);
  expect_int("a reply that isn't HTTP fails", feed_all(&r, "SSH-2.0-OpenSSH\r\n\r\n", 100), KAPS_HTTP_FAILED);
  expect_int("it fails as malformed", r.error, KAPS_HTTP_ERR_MALFORMED);
  kaps_http_response_free(&r);

  kaps_http_response_init(&r, 1024);
  expect_int("a bad chunk size fails", feed_all(&r, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\nzz\r\n", 100),
             KAPS_HTTP_FAILED);
  kaps_http_response_free(&r);

  char huge[10000];
  memcpy(huge, "HTTP/1.1 200 OK\r\nX-Big: ", 24);
  memset(huge + 24, 'a', sizeof huge - 25);
  huge[sizeof huge - 1] = '\0';
  kaps_http_response_init(&r, 1024);
  expect_int("a header line over 8 KB fails", feed_all(&r, huge, 512), KAPS_HTTP_FAILED);
  kaps_http_response_free(&r);
  return check_done();
}
