/* The WebSocket upgrade and frames. */
#include <stdlib.h>

#include "check.h"
#include "websocket.h"

#define KEY "dGhlIHNhbXBsZSBub25jZQ=="
#define ACCEPT "s3pPLMBiTxaQ9kYGzzhZRbK+xOo="
#define ANSWER(status, upgrade, accept) \
  "HTTP/1.1 " status "\r\nupgrade: " upgrade "\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " accept "\r\n\r\n"

static long answer(const char *text) { return kaps_ws_read_answer(text, strlen(text), KEY); }

int main(void) {
  char key[KAPS_WS_KEY_SIZE], accept[KAPS_WS_ACCEPT_SIZE];
  kaps_ws_make_key((const unsigned char *)"the sample nonce", key);
  expect_str("a key is its 16 bytes in base64", key, KEY);
  expect_int("the accept value is worked out", kaps_ws_accept_for(KEY, accept), 0);
  expect_str("as in RFC 6455's example", accept, ACCEPT);

  kaps_buf b;
  kaps_buf_init(&b);
  kaps_url url;
  kaps_url_parse("https://mqtt.example.com/x", &url);
  kaps_ws_request(&b, &url, KEY);
  const char *text = kaps_buf_cstr(&b);
  expect_true("the request asks for the path", strncmp(text, "GET /x HTTP/1.1\r\nHost: mqtt.example.com\r\n", 41) == 0);
  expect_true("for an upgrade", strstr(text, "\r\nUpgrade: websocket\r\n") && strstr(text, "\r\nConnection: Upgrade\r\n"));
  expect_true("with the key and version", strstr(text, "\r\nSec-WebSocket-Key: " KEY "\r\n") && strstr(text, "\r\nSec-WebSocket-Version: 13\r\n"));
  expect_true("for mqtt, and ends", strstr(text, "\r\nSec-WebSocket-Protocol: mqtt\r\n") && strcmp(text + b.len - 4, "\r\n\r\n") == 0);

  static const char good[] = ANSWER("101 Switching Protocols", "WebSocket", ACCEPT);
  expect_int("an upgrade is accepted", answer(good), sizeof good - 1);
  int early = 0;
  for (size_t n = 0; n < sizeof good - 1; n++) early += kaps_ws_read_answer(good, n, KEY) != 0;
  expect_int("an answer split at any byte waits for the rest", early, 0);
  expect_int("bytes after the headers are left alone", kaps_ws_read_answer("" ANSWER("101 x", "websocket", ACCEPT) "\x82\x00", sizeof ANSWER("101 x", "websocket", ACCEPT) + 1, KEY),
             sizeof ANSWER("101 x", "websocket", ACCEPT) - 1);
  expect_int("another status is refused", answer(ANSWER("404 Not Found", "websocket", ACCEPT)), -1);
  expect_int("another protocol is refused", answer(ANSWER("101 x", "h2c", ACCEPT)), -1);
  expect_int("a wrong accept value is refused", answer(ANSWER("101 x", "websocket", "AAAA")), -1);
  expect_int("an answer without one is refused", answer("HTTP/1.1 101 x\r\nUpgrade: websocket\r\n\r\n"), -1);
  char *endless = malloc(20000);
  memset(endless, 'x', 20000);
  expect_int("endless headers are refused", kaps_ws_read_answer(endless, 20000, KEY), -1);

  const unsigned char mask[4] = {0x37, 0xfa, 0x21, 0x3d};
  kaps_buf_reset(&b);
  kaps_ws_write(&b, KAPS_WS_TEXT, "Hello", 5, mask);
  expect_true("a frame is masked, as in RFC 6455", b.len == 11 && memcmp(b.data, "\x81\x85\x37\xfa\x21\x3d\x7f\x9f\x4d\x51\x58", 11) == 0);
  char *big = calloc(1, 70000);
  const unsigned char none[4] = {0};
  kaps_buf_reset(&b);
  kaps_ws_write(&b, KAPS_WS_BINARY, big, 200, none);
  expect_true("200 bytes use a 16-bit length", b.len == 208 && memcmp(b.data, "\x82\xfe\x00\xc8", 4) == 0);
  kaps_buf_reset(&b);
  kaps_ws_write(&b, KAPS_WS_BINARY, big, 70000, none);
  expect_true("70000 bytes use a 64-bit length", b.len == 70014 && memcmp(b.data, "\x82\xff\x00\x00\x00\x00\x00\x01\x11\x70", 10) == 0);

  kaps_ws_frame f;
  static const char two[] = "\x02\x03" "abc" "\x89\x00";
  expect_int("a part of a message is read", kaps_ws_read(two, 7, 100, &f), 5);
  expect_true("and says more follows", f.opcode == KAPS_WS_BINARY && !f.final && f.len == 3 && memcmp(f.data, "abc", 3) == 0);
  expect_int("a ping behind it", kaps_ws_read(two + 5, 2, 100, &f), 2);
  expect_true("is final", f.opcode == KAPS_WS_PING && f.final && f.len == 0);
  char wide[4 + 200] = "\x82\x7e\x00\xc8";
  early = 0;
  for (size_t n = 0; n < sizeof wide; n++) early += kaps_ws_read(wide, n, 1000, &f) != 0;
  expect_int("a 16-bit frame split at any byte waits", early, 0);
  expect_int("and is then read", kaps_ws_read(wide, sizeof wide, 1000, &f), 204);
  expect_int("a frame over the limit is refused before it arrives", kaps_ws_read(wide, 4, 100, &f), -1);
  expect_int("so is an absurd 64-bit length", kaps_ws_read("\x82\x7f\xff\xff\xff\xff\xff\xff\xff\xff", 10, 100, &f), -1);
  expect_int("a masked frame from a server is refused", kaps_ws_read("\x82\x80\x00\x00\x00\x00", 6, 100, &f), -1);
  expect_int("so are reserved bits", kaps_ws_read("\xc2\x00", 2, 100, &f), -1);
  expect_int("and a ping in parts", kaps_ws_read("\x09\x00", 2, 100, &f), -1);
  free(big);
  free(endless);
  kaps_buf_free(&b);
  return check_done();
}
