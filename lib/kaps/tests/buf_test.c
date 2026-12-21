/* The growable buffer. */
#include "buf.h"
#include "check.h"

int main(void) {
  kaps_buf b;
  kaps_buf_init(&b);
  expect_str("an empty buffer reads as an empty string", kaps_buf_cstr(&b), "");
  expect_int("an empty buffer has length 0", (long)b.len, 0);

  kaps_buf_puts(&b, "abc");
  kaps_buf_putc(&b, '-');
  kaps_buf_append(&b, "xyz123", 3);
  kaps_buf_printf(&b, "%d/%s", 42, "ok");
  expect_str("appends join in order", kaps_buf_cstr(&b), "abc-xyz42/ok");
  expect_int("the length counts every byte", (long)b.len, 12);

  kaps_buf_reset(&b);
  expect_str("reset empties the text", kaps_buf_cstr(&b), "");

  for (int i = 0; i < 5000; i++) kaps_buf_putc(&b, 'a' + (i % 26));
  expect_int("the buffer grows past its first allocation", (long)b.len, 5000);
  expect_int("growing keeps the bytes", b.data[4999], 'a' + (4999 % 26));
  expect_int("the text stays NUL-terminated", b.data[5000], 0);

  kaps_buf_append(&b, "\0z", 2);
  expect_int("binary bytes, NULs included, are kept", (long)b.len, 5002);
  expect_int("no allocation failed", b.failed, 0);
  kaps_buf_free(&b);
  expect_str("a freed buffer reads as empty", kaps_buf_cstr(&b), "");
  return check_done();
}
