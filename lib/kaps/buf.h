/* A growable byte buffer, always NUL-terminated so its text can be read as a C string. */
#ifndef KAPS_BUF_H
#define KAPS_BUF_H

#include <stddef.h>

typedef struct {
  char *data; /* NULL until something is appended */
  size_t len;
  size_t cap;
  int failed; /* set once an allocation fails; later appends do nothing */
} kaps_buf;

void kaps_buf_init(kaps_buf *buf);
void kaps_buf_free(kaps_buf *buf);
void kaps_buf_reset(kaps_buf *buf);

/* Each returns 0, or -1 if memory ran out. */
int kaps_buf_append(kaps_buf *buf, const void *data, size_t len);
int kaps_buf_puts(kaps_buf *buf, const char *text);
int kaps_buf_putc(kaps_buf *buf, char c);
int kaps_buf_printf(kaps_buf *buf, const char *format, ...) __attribute__((format(printf, 2, 3)));

/* The text so far: "" for an empty buffer, never NULL. */
const char *kaps_buf_cstr(const kaps_buf *buf);

#endif
