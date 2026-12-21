#include "json.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_DEPTH 64

struct kaps_json {
  kaps_json_type type;
  int boolean;
  double number;
  char *string; /* strings, NUL-terminated */
  size_t string_len;
  kaps_json **items; /* arrays and objects */
  char **keys;       /* objects */
  size_t count, cap;
};

typedef struct {
  const char *p, *end;
  const char *error;
} parser;

static kaps_json *parse_value(parser *ps, int depth);

static void skip_space(parser *ps) {
  while (ps->p < ps->end && (*ps->p == ' ' || *ps->p == '\t' || *ps->p == '\n' || *ps->p == '\r')) ps->p++;
}

static kaps_json *node(kaps_json_type type) {
  kaps_json *v = calloc(1, sizeof *v);
  if (v) v->type = type;
  return v;
}

static int add_item(kaps_json *parent, char *key, kaps_json *item) {
  if (parent->count == parent->cap) {
    size_t cap = parent->cap ? parent->cap * 2 : 8;
    kaps_json **items = realloc(parent->items, cap * sizeof *items);
    if (items == NULL) return -1;
    parent->items = items;
    if (parent->type == KAPS_JSON_OBJECT) {
      char **keys = realloc(parent->keys, cap * sizeof *keys);
      if (keys == NULL) return -1;
      parent->keys = keys;
    }
    parent->cap = cap;
  }
  if (parent->type == KAPS_JSON_OBJECT) parent->keys[parent->count] = key;
  parent->items[parent->count++] = item;
  return 0;
}

static int hex4(parser *ps, unsigned *out) {
  if (ps->end - ps->p < 4) return -1;
  unsigned v = 0;
  for (int i = 0; i < 4; i++) {
    char c = *ps->p++;
    v <<= 4;
    if (c >= '0' && c <= '9') v |= (unsigned)(c - '0');
    else if (c >= 'a' && c <= 'f') v |= (unsigned)(c - 'a' + 10);
    else if (c >= 'A' && c <= 'F') v |= (unsigned)(c - 'A' + 10);
    else return -1;
  }
  *out = v;
  return 0;
}

static void put_utf8(kaps_buf *b, unsigned cp) {
  if (cp < 0x80) {
    kaps_buf_putc(b, (char)cp);
  } else if (cp < 0x800) {
    kaps_buf_putc(b, (char)(0xc0 | (cp >> 6)));
    kaps_buf_putc(b, (char)(0x80 | (cp & 0x3f)));
  } else if (cp < 0x10000) {
    kaps_buf_putc(b, (char)(0xe0 | (cp >> 12)));
    kaps_buf_putc(b, (char)(0x80 | ((cp >> 6) & 0x3f)));
    kaps_buf_putc(b, (char)(0x80 | (cp & 0x3f)));
  } else {
    kaps_buf_putc(b, (char)(0xf0 | (cp >> 18)));
    kaps_buf_putc(b, (char)(0x80 | ((cp >> 12) & 0x3f)));
    kaps_buf_putc(b, (char)(0x80 | ((cp >> 6) & 0x3f)));
    kaps_buf_putc(b, (char)(0x80 | (cp & 0x3f)));
  }
}

/* Reads a string at ps->p (on the opening quote) into a new buffer. */
static int parse_string(parser *ps, char **out, size_t *out_len) {
  kaps_buf b;
  kaps_buf_init(&b);
  ps->p++; /* the quote */
  for (;;) {
    if (ps->p >= ps->end) {
      ps->error = "unterminated string";
      goto fail;
    }
    unsigned char c = (unsigned char)*ps->p++;
    if (c == '"') break;
    if (c < 0x20) {
      ps->error = "control character in string";
      goto fail;
    }
    if (c != '\\') {
      kaps_buf_putc(&b, (char)c);
      continue;
    }
    if (ps->p >= ps->end) {
      ps->error = "unterminated escape";
      goto fail;
    }
    char e = *ps->p++;
    switch (e) {
      case '"': kaps_buf_putc(&b, '"'); break;
      case '\\': kaps_buf_putc(&b, '\\'); break;
      case '/': kaps_buf_putc(&b, '/'); break;
      case 'b': kaps_buf_putc(&b, '\b'); break;
      case 'f': kaps_buf_putc(&b, '\f'); break;
      case 'n': kaps_buf_putc(&b, '\n'); break;
      case 'r': kaps_buf_putc(&b, '\r'); break;
      case 't': kaps_buf_putc(&b, '\t'); break;
      case 'u': {
        unsigned cp;
        if (hex4(ps, &cp) != 0) {
          ps->error = "bad \\u escape";
          goto fail;
        }
        if (cp >= 0xdc00 && cp <= 0xdfff) {
          ps->error = "lone low surrogate";
          goto fail;
        }
        if (cp >= 0xd800 && cp <= 0xdbff) {
          unsigned low;
          if (ps->end - ps->p < 6 || ps->p[0] != '\\' || ps->p[1] != 'u') {
            ps->error = "lone high surrogate";
            goto fail;
          }
          ps->p += 2;
          if (hex4(ps, &low) != 0 || low < 0xdc00 || low > 0xdfff) {
            ps->error = "bad surrogate pair";
            goto fail;
          }
          cp = 0x10000 + ((cp - 0xd800) << 10) + (low - 0xdc00);
        }
        put_utf8(&b, cp);
        break;
      }
      default:
        ps->error = "bad escape";
        goto fail;
    }
  }
  if (b.failed || kaps_buf_append(&b, "", 0) != 0) {
    ps->error = "out of memory";
    goto fail;
  }
  *out = b.data;
  *out_len = b.len;
  return 0;
fail:
  kaps_buf_free(&b);
  return -1;
}

static kaps_json *parse_number(parser *ps) {
  const char *start = ps->p;
  if (ps->p < ps->end && *ps->p == '-') ps->p++;
  if (ps->p >= ps->end) goto bad;
  if (*ps->p == '0') {
    ps->p++;
  } else if (*ps->p >= '1' && *ps->p <= '9') {
    while (ps->p < ps->end && *ps->p >= '0' && *ps->p <= '9') ps->p++;
  } else {
    goto bad;
  }
  if (ps->p < ps->end && *ps->p == '.') {
    ps->p++;
    if (ps->p >= ps->end || *ps->p < '0' || *ps->p > '9') goto bad;
    while (ps->p < ps->end && *ps->p >= '0' && *ps->p <= '9') ps->p++;
  }
  if (ps->p < ps->end && (*ps->p == 'e' || *ps->p == 'E')) {
    ps->p++;
    if (ps->p < ps->end && (*ps->p == '+' || *ps->p == '-')) ps->p++;
    if (ps->p >= ps->end || *ps->p < '0' || *ps->p > '9') goto bad;
    while (ps->p < ps->end && *ps->p >= '0' && *ps->p <= '9') ps->p++;
  }
  char text[64];
  size_t len = (size_t)(ps->p - start);
  if (len >= sizeof text) goto bad;
  memcpy(text, start, len);
  text[len] = '\0';
  kaps_json *v = node(KAPS_JSON_NUMBER);
  if (v) v->number = strtod(text, NULL);
  else ps->error = "out of memory";
  return v;
bad:
  ps->error = "bad number";
  return NULL;
}

static int literal(parser *ps, const char *word) {
  size_t len = strlen(word);
  if ((size_t)(ps->end - ps->p) < len || memcmp(ps->p, word, len) != 0) return -1;
  ps->p += len;
  return 0;
}

static kaps_json *parse_container(parser *ps, int depth, int object) {
  if (depth >= MAX_DEPTH) {
    ps->error = "nested too deeply";
    return NULL;
  }
  kaps_json *v = node(object ? KAPS_JSON_OBJECT : KAPS_JSON_ARRAY);
  if (v == NULL) {
    ps->error = "out of memory";
    return NULL;
  }
  ps->p++; /* [ or { */
  skip_space(ps);
  char close = object ? '}' : ']';
  if (ps->p < ps->end && *ps->p == close) {
    ps->p++;
    return v;
  }
  for (;;) {
    char *key = NULL;
    if (object) {
      skip_space(ps);
      size_t key_len;
      if (ps->p >= ps->end || *ps->p != '"') {
        ps->error = "expected a key";
        goto fail;
      }
      if (parse_string(ps, &key, &key_len) != 0) goto fail;
      skip_space(ps);
      if (ps->p >= ps->end || *ps->p != ':') {
        free(key);
        ps->error = "expected ':'";
        goto fail;
      }
      ps->p++;
    }
    kaps_json *item = parse_value(ps, depth + 1);
    if (item == NULL || add_item(v, key, item) != 0) {
      if (item) ps->error = "out of memory";
      free(key);
      kaps_json_free(item);
      goto fail;
    }
    skip_space(ps);
    if (ps->p >= ps->end) {
      ps->error = "unexpected end";
      goto fail;
    }
    if (*ps->p == ',') {
      ps->p++;
      continue;
    }
    if (*ps->p == close) {
      ps->p++;
      return v;
    }
    ps->error = object ? "expected ',' or '}'" : "expected ',' or ']'";
    goto fail;
  }
fail:
  kaps_json_free(v);
  return NULL;
}

static kaps_json *parse_value(parser *ps, int depth) {
  skip_space(ps);
  if (ps->p >= ps->end) {
    ps->error = "unexpected end";
    return NULL;
  }
  char c = *ps->p;
  if (c == '{') return parse_container(ps, depth, 1);
  if (c == '[') return parse_container(ps, depth, 0);
  if (c == '"') {
    kaps_json *v = node(KAPS_JSON_STRING);
    if (v == NULL) {
      ps->error = "out of memory";
      return NULL;
    }
    if (parse_string(ps, &v->string, &v->string_len) != 0) {
      free(v);
      return NULL;
    }
    return v;
  }
  if (c == '-' || (c >= '0' && c <= '9')) return parse_number(ps);
  kaps_json *v = NULL;
  if (literal(ps, "true") == 0) {
    v = node(KAPS_JSON_BOOL);
    if (v) v->boolean = 1;
  } else if (literal(ps, "false") == 0) {
    v = node(KAPS_JSON_BOOL);
  } else if (literal(ps, "null") == 0) {
    v = node(KAPS_JSON_NULL);
  } else {
    ps->error = "unexpected character";
    return NULL;
  }
  if (v == NULL) ps->error = "out of memory";
  return v;
}

kaps_json *kaps_json_parse(const char *text, size_t len, char *err, size_t err_size) {
  parser ps = {text, text + len, NULL};
  kaps_json *root = text ? parse_value(&ps, 0) : NULL;
  if (root) {
    skip_space(&ps);
    if (ps.p != ps.end) {
      kaps_json_free(root);
      root = NULL;
      ps.error = "text after the value";
    }
  } else if (ps.error == NULL) {
    ps.error = "no input";
  }
  if (root == NULL && err && err_size) snprintf(err, err_size, "%s at byte %ld", ps.error, (long)(ps.p - text));
  return root;
}

void kaps_json_free(kaps_json *v) {
  if (v == NULL) return;
  for (size_t i = 0; i < v->count; i++) {
    kaps_json_free(v->items[i]);
    if (v->keys) free(v->keys[i]);
  }
  free(v->items);
  free(v->keys);
  free(v->string);
  free(v);
}

kaps_json_type kaps_json_type_of(const kaps_json *v) { return v ? v->type : KAPS_JSON_NULL; }

const kaps_json *kaps_json_get(const kaps_json *v, const char *key) {
  if (v == NULL || v->type != KAPS_JSON_OBJECT || key == NULL) return NULL;
  /* Last one wins for repeated keys. */
  for (size_t i = v->count; i-- > 0;) {
    if (strcmp(v->keys[i], key) == 0) return v->items[i];
  }
  return NULL;
}

const kaps_json *kaps_json_at(const kaps_json *v, size_t index) {
  if (v == NULL || (v->type != KAPS_JSON_ARRAY && v->type != KAPS_JSON_OBJECT) || index >= v->count) return NULL;
  return v->items[index];
}

const char *kaps_json_key_at(const kaps_json *v, size_t index) {
  if (v == NULL || v->type != KAPS_JSON_OBJECT || index >= v->count) return NULL;
  return v->keys[index];
}

size_t kaps_json_count(const kaps_json *v) {
  return v && (v->type == KAPS_JSON_ARRAY || v->type == KAPS_JSON_OBJECT) ? v->count : 0;
}

double kaps_json_number(const kaps_json *v, double fallback) {
  return v && v->type == KAPS_JSON_NUMBER ? v->number : fallback;
}

int kaps_json_bool(const kaps_json *v, int fallback) { return v && v->type == KAPS_JSON_BOOL ? v->boolean : fallback; }

const char *kaps_json_string(const kaps_json *v) { return v && v->type == KAPS_JSON_STRING ? v->string : NULL; }

size_t kaps_json_string_length(const kaps_json *v) { return v && v->type == KAPS_JSON_STRING ? v->string_len : 0; }

/* --- Writer ------------------------------------------------------------ */

void kaps_jw_init(kaps_json_writer *w, kaps_buf *out) {
  memset(w, 0, sizeof *w);
  w->out = out;
}

/* Puts a comma before every item but the first in its container. */
static void before_value(kaps_json_writer *w) {
  if (w->after_key) {
    w->after_key = 0;
    return;
  }
  if (w->depth > 0 && w->depth <= (int)sizeof w->has_items) {
    if (w->has_items[w->depth - 1]) kaps_buf_putc(w->out, ',');
    w->has_items[w->depth - 1] = 1;
  }
}

static void open_container(kaps_json_writer *w, char c) {
  before_value(w);
  kaps_buf_putc(w->out, c);
  w->depth++;
  if (w->depth <= (int)sizeof w->has_items) w->has_items[w->depth - 1] = 0;
}

static void close_container(kaps_json_writer *w, char c) {
  kaps_buf_putc(w->out, c);
  if (w->depth > 0) w->depth--;
}

void kaps_jw_begin_object(kaps_json_writer *w) { open_container(w, '{'); }
void kaps_jw_end_object(kaps_json_writer *w) { close_container(w, '}'); }
void kaps_jw_begin_array(kaps_json_writer *w) { open_container(w, '['); }
void kaps_jw_end_array(kaps_json_writer *w) { close_container(w, ']'); }

static void put_string(kaps_buf *out, const char *text) {
  kaps_buf_putc(out, '"');
  for (const unsigned char *p = (const unsigned char *)(text ? text : ""); *p; p++) {
    switch (*p) {
      case '"': kaps_buf_puts(out, "\\\""); break;
      case '\\': kaps_buf_puts(out, "\\\\"); break;
      case '\n': kaps_buf_puts(out, "\\n"); break;
      case '\r': kaps_buf_puts(out, "\\r"); break;
      case '\t': kaps_buf_puts(out, "\\t"); break;
      default:
        if (*p < 0x20) kaps_buf_printf(out, "\\u%04x", *p);
        else kaps_buf_putc(out, (char)*p);
    }
  }
  kaps_buf_putc(out, '"');
}

void kaps_jw_key(kaps_json_writer *w, const char *key) {
  before_value(w);
  put_string(w->out, key);
  kaps_buf_putc(w->out, ':');
  w->after_key = 1;
}

void kaps_jw_string(kaps_json_writer *w, const char *text) {
  before_value(w);
  put_string(w->out, text);
}

void kaps_jw_number(kaps_json_writer *w, double number) {
  before_value(w);
  if (number != number || number > 1e308 || number < -1e308) kaps_buf_puts(w->out, "null");
  else kaps_buf_printf(w->out, "%.15g", number);
}

void kaps_jw_int(kaps_json_writer *w, long number) {
  before_value(w);
  kaps_buf_printf(w->out, "%ld", number);
}

void kaps_jw_bool(kaps_json_writer *w, int value) {
  before_value(w);
  kaps_buf_puts(w->out, value ? "true" : "false");
}

void kaps_jw_null(kaps_json_writer *w) {
  before_value(w);
  kaps_buf_puts(w->out, "null");
}
