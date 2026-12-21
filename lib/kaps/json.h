/* JSON: a parser into a small tree, and a writer into a kaps_buf. iOS 4 has no
 * JSON support of its own (NSJSONSerialization arrived in iOS 5). */
#ifndef KAPS_JSON_H
#define KAPS_JSON_H

#include <stddef.h>

#include "buf.h"

typedef enum {
  KAPS_JSON_NULL,
  KAPS_JSON_BOOL,
  KAPS_JSON_NUMBER,
  KAPS_JSON_STRING,
  KAPS_JSON_ARRAY,
  KAPS_JSON_OBJECT,
} kaps_json_type;

typedef struct kaps_json kaps_json;

/* Parses exactly `len` bytes (no NUL needed). Returns the root, or NULL with a
 * short reason in `err` for malformed, truncated or too deeply nested input.
 * Free the root with kaps_json_free. */
kaps_json *kaps_json_parse(const char *text, size_t len, char *err, size_t err_size);
void kaps_json_free(kaps_json *root);

/* Readers. Each accepts NULL and a value of the wrong type. */
kaps_json_type kaps_json_type_of(const kaps_json *value);
const kaps_json *kaps_json_get(const kaps_json *object, const char *key); /* NULL if missing */
const kaps_json *kaps_json_at(const kaps_json *array, size_t index);      /* NULL if out of range */
const char *kaps_json_key_at(const kaps_json *object, size_t index);
size_t kaps_json_count(const kaps_json *array_or_object);
double kaps_json_number(const kaps_json *value, double fallback);
int kaps_json_bool(const kaps_json *value, int fallback);
const char *kaps_json_string(const kaps_json *value); /* NULL if not a string */
size_t kaps_json_string_length(const kaps_json *value);

/* The writer adds commas and quotes; call the pieces in document order. */
typedef struct {
  kaps_buf *out;
  int depth;
  int after_key;
  unsigned char has_items[32];
} kaps_json_writer;

void kaps_jw_init(kaps_json_writer *w, kaps_buf *out);
void kaps_jw_begin_object(kaps_json_writer *w);
void kaps_jw_end_object(kaps_json_writer *w);
void kaps_jw_begin_array(kaps_json_writer *w);
void kaps_jw_end_array(kaps_json_writer *w);
void kaps_jw_key(kaps_json_writer *w, const char *key);
void kaps_jw_string(kaps_json_writer *w, const char *text);
void kaps_jw_number(kaps_json_writer *w, double number);
void kaps_jw_int(kaps_json_writer *w, long number);
void kaps_jw_bool(kaps_json_writer *w, int value);
void kaps_jw_null(kaps_json_writer *w);

#endif
