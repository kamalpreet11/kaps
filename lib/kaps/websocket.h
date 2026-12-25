/* The client's side of WebSocket (RFC 6455): the upgrade and the frames. No I/O. */
#ifndef KAPS_WEBSOCKET_H
#define KAPS_WEBSOCKET_H

#include <stddef.h>

#include "buf.h"
#include "url.h"

#define KAPS_WS_KEY_SIZE 25    /* 16 random bytes in base64, and the NUL */
#define KAPS_WS_ACCEPT_SIZE 29 /* a SHA-1 in base64, and the NUL */

typedef enum { KAPS_WS_CONTINUE = 0, KAPS_WS_TEXT = 1, KAPS_WS_BINARY = 2, KAPS_WS_CLOSE = 8, KAPS_WS_PING = 9, KAPS_WS_PONG = 10 } kaps_ws_opcode;

void kaps_ws_make_key(const unsigned char random[16], char key[KAPS_WS_KEY_SIZE]);
/* What the server must answer to `key`. Returns 0, or -1 if hashing failed. */
int kaps_ws_accept_for(const char *key, char accept[KAPS_WS_ACCEPT_SIZE]);

/* The upgrade request, for the "mqtt" subprotocol. Returns 0 or -1. */
int kaps_ws_request(kaps_buf *out, const kaps_url *url, const char *key);
/* Reads the server's answer. Returns the bytes its headers took, 0 when they
 * aren't all there yet, or -1 when it isn't a WebSocket upgrade for `key`. */
long kaps_ws_read_answer(const char *data, size_t len, const char *key);

/* One whole masked frame. Returns 0 or -1. */
int kaps_ws_write(kaps_buf *out, kaps_ws_opcode opcode, const void *data, size_t len, const unsigned char mask[4]);

typedef struct {
  int opcode;
  int final;
  const char *data; /* points into the bytes that were read */
  size_t len;
} kaps_ws_frame;

/* Reads one frame from the front of `data`. Returns the bytes it took, 0 when
 * it isn't all there yet, or -1 when it breaks the protocol or is over `max`. */
long kaps_ws_read(const char *data, size_t len, size_t max, kaps_ws_frame *frame);

#endif
