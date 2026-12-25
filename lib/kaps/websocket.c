#include "websocket.h"

#include <psa/crypto.h>
#include <string.h>
#include <strings.h>

#define MAX_ANSWER 8192
#define GUID "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"

static void base64(const unsigned char *in, size_t len, char *out) {
  static const char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  for (size_t i = 0; i < len; i += 3) {
    size_t left = len - i;
    unsigned v = (unsigned)in[i] << 16 | (left > 1 ? (unsigned)in[i + 1] << 8 : 0) | (left > 2 ? in[i + 2] : 0);
    *out++ = digits[v >> 18];
    *out++ = digits[v >> 12 & 63];
    *out++ = left > 1 ? digits[v >> 6 & 63] : '=';
    *out++ = left > 2 ? digits[v & 63] : '=';
  }
  *out = '\0';
}

void kaps_ws_make_key(const unsigned char random[16], char key[KAPS_WS_KEY_SIZE]) { base64(random, 16, key); }

int kaps_ws_accept_for(const char *key, char accept[KAPS_WS_ACCEPT_SIZE]) {
  unsigned char text[KAPS_WS_KEY_SIZE + sizeof GUID], hash[20];
  size_t key_len = strlen(key), hash_len = 0;
  if (key_len >= KAPS_WS_KEY_SIZE) return -1;
  memcpy(text, key, key_len);
  memcpy(text + key_len, GUID, sizeof GUID - 1);
  if (psa_crypto_init() != PSA_SUCCESS ||
      psa_hash_compute(PSA_ALG_SHA_1, text, key_len + sizeof GUID - 1, hash, sizeof hash, &hash_len) != PSA_SUCCESS) {
    return -1;
  }
  base64(hash, sizeof hash, accept);
  return 0;
}

int kaps_ws_request(kaps_buf *out, const kaps_url *url, const char *key) {
  kaps_buf_printf(out, "GET %s HTTP/1.1\r\nHost: %s", url->path, url->host);
  if (url->port != 443) kaps_buf_printf(out, ":%u", url->port);
  return kaps_buf_printf(out,
                         "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: %s\r\n"
                         "Sec-WebSocket-Version: 13\r\nSec-WebSocket-Protocol: mqtt\r\n\r\n",
                         key);
}

/* Whether the header `name` holds `value`; letter case counts only if `exact`. */
static int header_is(const char *headers, size_t len, const char *name, const char *value, int exact) {
  size_t name_len = strlen(name), value_len = strlen(value);
  const char *p = headers, *end = headers + len;
  while (p < end) {
    const char *stop = memchr(p, '\r', (size_t)(end - p));
    if (stop == NULL) stop = end;
    if ((size_t)(stop - p) > name_len && p[name_len] == ':' && strncasecmp(p, name, name_len) == 0) {
      const char *v = p + name_len + 1, *v_end = stop;
      while (v < v_end && (*v == ' ' || *v == '\t')) v++;
      while (v_end > v && (v_end[-1] == ' ' || v_end[-1] == '\t')) v_end--;
      return (size_t)(v_end - v) == value_len && (exact ? memcmp(v, value, value_len) : strncasecmp(v, value, value_len)) == 0;
    }
    p = stop + 2 <= end ? stop + 2 : end;
  }
  return 0;
}

long kaps_ws_read_answer(const char *data, size_t len, const char *key) {
  size_t end = 0;
  for (size_t i = 0; i + 4 <= len && i < MAX_ANSWER; i++) {
    if (memcmp(data + i, "\r\n\r\n", 4) == 0) {
      end = i + 4;
      break;
    }
  }
  if (end == 0) return len >= MAX_ANSWER ? -1 : 0;
  char accept[KAPS_WS_ACCEPT_SIZE];
  if (end < 13 || memcmp(data, "HTTP/1.1 101", 12) != 0 || kaps_ws_accept_for(key, accept) != 0) return -1;
  if (!header_is(data, end - 2, "Upgrade", "websocket", 0) || !header_is(data, end - 2, "Sec-WebSocket-Accept", accept, 1)) return -1;
  return (long)end;
}

int kaps_ws_write(kaps_buf *out, kaps_ws_opcode opcode, const void *data, size_t len, const unsigned char mask[4]) {
  kaps_buf_putc(out, (char)(0x80 | opcode));
  if (len < 126) {
    kaps_buf_putc(out, (char)(0x80 | len));
  } else {
    int bytes = len < 65536 ? 2 : 8;
    kaps_buf_putc(out, (char)(0x80 | (bytes == 2 ? 126 : 127)));
    for (int i = bytes - 1; i >= 0; i--) kaps_buf_putc(out, (char)((unsigned long long)len >> (8 * i)));
  }
  kaps_buf_append(out, mask, 4);
  size_t start = out->len;
  if (len) kaps_buf_append(out, data, len);
  if (out->failed) return -1;
  for (size_t i = 0; i < len; i++) out->data[start + i] ^= (char)mask[i % 4];
  return 0;
}

long kaps_ws_read(const char *data, size_t len, size_t max, kaps_ws_frame *frame) {
  const unsigned char *p = (const unsigned char *)data;
  if (len < 2) return 0;
  frame->opcode = p[0] & 0x0f;
  frame->final = p[0] >> 7;
  if ((p[0] & 0x70) || (p[1] & 0x80)) return -1; /* reserved bits, or a masked frame */
  if ((frame->opcode & 8) && (!frame->final || p[1] > 125)) return -1;
  size_t at = 2;
  unsigned long long size = p[1];
  if (size >= 126) {
    size_t bytes = size == 126 ? 2 : 8;
    if (len < at + bytes) return 0;
    size = 0;
    for (size_t i = 0; i < bytes; i++) size = size << 8 | p[at++];
  }
  if (size > max) return -1;
  if (len - at < size) return 0;
  frame->data = data + at;
  frame->len = (size_t)size;
  return (long)(at + frame->len);
}
