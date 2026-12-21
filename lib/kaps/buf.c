#include "buf.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void kaps_buf_init(kaps_buf *buf) { memset(buf, 0, sizeof *buf); }

void kaps_buf_free(kaps_buf *buf) {
  free(buf->data);
  kaps_buf_init(buf);
}

void kaps_buf_reset(kaps_buf *buf) {
  buf->len = 0;
  if (buf->data) buf->data[0] = '\0';
}

/* Makes room for `extra` more bytes plus the terminating NUL. */
static int reserve(kaps_buf *buf, size_t extra) {
  if (buf->failed) return -1;
  if (extra > (size_t)-1 / 2 - buf->len) {
    buf->failed = 1;
    return -1;
  }
  size_t need = buf->len + extra + 1;
  if (need <= buf->cap) return 0;
  size_t cap = buf->cap ? buf->cap : 64;
  while (cap < need) cap *= 2;
  char *data = realloc(buf->data, cap);
  if (data == NULL) {
    buf->failed = 1;
    return -1;
  }
  buf->data = data;
  buf->cap = cap;
  return 0;
}

int kaps_buf_append(kaps_buf *buf, const void *data, size_t len) {
  if (reserve(buf, len) != 0) return -1;
  if (len) memcpy(buf->data + buf->len, data, len);
  buf->len += len;
  buf->data[buf->len] = '\0';
  return 0;
}

int kaps_buf_puts(kaps_buf *buf, const char *text) { return kaps_buf_append(buf, text, strlen(text)); }

int kaps_buf_putc(kaps_buf *buf, char c) { return kaps_buf_append(buf, &c, 1); }

int kaps_buf_printf(kaps_buf *buf, const char *format, ...) {
  va_list args;
  va_start(args, format);
  int n = vsnprintf(NULL, 0, format, args);
  va_end(args);
  if (n < 0 || reserve(buf, (size_t)n) != 0) return -1;
  va_start(args, format);
  vsnprintf(buf->data + buf->len, (size_t)n + 1, format, args);
  va_end(args);
  buf->len += (size_t)n;
  return 0;
}

const char *kaps_buf_cstr(const kaps_buf *buf) { return buf->data ? buf->data : ""; }
