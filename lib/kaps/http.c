#include "http.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define MAX_LINE 8192

enum { P_STATUS, P_HEADERS, P_BODY_LENGTH, P_BODY_EOF, P_CHUNK_SIZE, P_CHUNK_DATA, P_CHUNK_END, P_TRAILERS, P_DONE };

static int has_line_break(const char *s) { return s && strpbrk(s, "\r\n") != NULL; }

int kaps_http_request_text(kaps_buf *out, const char *method, const kaps_url *url, const kaps_http_header *headers,
                           size_t header_count, size_t body_len) {
  if (has_line_break(method)) return -1;
  for (size_t i = 0; i < header_count; i++) {
    if (has_line_break(headers[i].name) || has_line_break(headers[i].value)) return -1;
  }
  kaps_buf_printf(out, "%s %s HTTP/1.1\r\nHost: %s", method, url->path, url->host);
  if (url->port != 443) kaps_buf_printf(out, ":%u", url->port);
  kaps_buf_puts(out, "\r\nUser-Agent: Kaps/" KAPS_VERSION "\r\nConnection: close\r\n");
  for (size_t i = 0; i < header_count; i++) kaps_buf_printf(out, "%s: %s\r\n", headers[i].name, headers[i].value);
  if (body_len > 0 || strcmp(method, "POST") == 0) kaps_buf_printf(out, "Content-Length: %lu\r\n", (unsigned long)body_len);
  kaps_buf_puts(out, "\r\n");
  return out->failed ? -1 : 0;
}

void kaps_http_response_init(kaps_http_response *r, size_t max_body) {
  memset(r, 0, sizeof *r);
  r->state = KAPS_HTTP_MORE;
  r->phase = P_STATUS;
  r->max_body = max_body;
  r->content_length = -1;
  kaps_buf_init(&r->body);
  kaps_buf_init(&r->line);
}

void kaps_http_response_free(kaps_http_response *r) {
  kaps_buf_free(&r->body);
  kaps_buf_free(&r->line);
}

static kaps_http_state fail(kaps_http_response *r, kaps_http_error e) {
  r->state = KAPS_HTTP_FAILED;
  r->error = e;
  r->phase = P_DONE;
  return r->state;
}

static kaps_http_state done(kaps_http_response *r) {
  r->state = KAPS_HTTP_DONE;
  r->phase = P_DONE;
  return r->state;
}

static kaps_http_state add_body(kaps_http_response *r, const char *data, size_t len) {
  if (r->body.len + len > r->max_body) return fail(r, KAPS_HTTP_ERR_TOO_LARGE);
  if (kaps_buf_append(&r->body, data, len) != 0) return fail(r, KAPS_HTTP_ERR_TOO_LARGE);
  return KAPS_HTTP_MORE;
}

static kaps_http_state status_line(kaps_http_response *r, const char *line) {
  /* HTTP/1.x NNN reason */
  if (strncmp(line, "HTTP/1.", 7) != 0 || !isdigit((unsigned char)line[7]) || line[8] != ' ') {
    return fail(r, KAPS_HTTP_ERR_MALFORMED);
  }
  const char *code = line + 9;
  if (!isdigit((unsigned char)code[0]) || !isdigit((unsigned char)code[1]) || !isdigit((unsigned char)code[2]) ||
      (code[3] != ' ' && code[3] != '\0')) {
    return fail(r, KAPS_HTTP_ERR_MALFORMED);
  }
  r->status = (code[0] - '0') * 100 + (code[1] - '0') * 10 + (code[2] - '0');
  r->phase = P_HEADERS;
  return KAPS_HTTP_MORE;
}

static kaps_http_state end_of_headers(kaps_http_response *r) {
  if ((r->status >= 100 && r->status < 200) || r->status == 204 || r->status == 304) return done(r);
  if (r->chunked) {
    r->phase = P_CHUNK_SIZE;
  } else if (r->content_length >= 0) {
    if ((size_t)r->content_length > r->max_body) return fail(r, KAPS_HTTP_ERR_TOO_LARGE);
    if (r->content_length == 0) return done(r);
    r->phase = P_BODY_LENGTH;
  } else {
    r->phase = P_BODY_EOF;
  }
  return KAPS_HTTP_MORE;
}

static kaps_http_state header_line(kaps_http_response *r, char *line) {
  if (line[0] == '\0') return end_of_headers(r);
  char *colon = strchr(line, ':');
  if (colon == NULL || colon == line) return fail(r, KAPS_HTTP_ERR_MALFORMED);
  *colon = '\0';
  char *value = colon + 1;
  while (*value == ' ' || *value == '\t') value++;
  size_t vlen = strlen(value);
  while (vlen > 0 && (value[vlen - 1] == ' ' || value[vlen - 1] == '\t')) value[--vlen] = '\0';
  if (strcasecmp(line, "Content-Length") == 0) {
    char *end;
    long n = strtol(value, &end, 10);
    if (end == value || *end != '\0' || n < 0) return fail(r, KAPS_HTTP_ERR_MALFORMED);
    r->content_length = n;
  } else if (strcasecmp(line, "Transfer-Encoding") == 0) {
    r->chunked = strcasestr(value, "chunked") != NULL;
  } else if (strcasecmp(line, "Content-Type") == 0) {
    strncpy(r->content_type, value, sizeof r->content_type - 1);
  }
  return KAPS_HTTP_MORE;
}

static kaps_http_state chunk_size_line(kaps_http_response *r, const char *line) {
  char *end;
  if (!isxdigit((unsigned char)line[0])) return fail(r, KAPS_HTTP_ERR_MALFORMED);
  unsigned long n = strtoul(line, &end, 16);
  if (*end != '\0' && *end != ';' && *end != ' ' && *end != '\t') return fail(r, KAPS_HTTP_ERR_MALFORMED);
  if (n > r->max_body) return fail(r, KAPS_HTTP_ERR_TOO_LARGE);
  r->chunk_left = n;
  r->phase = n == 0 ? P_TRAILERS : P_CHUNK_DATA;
  return KAPS_HTTP_MORE;
}

/* Handles one complete line (without its line ending) in the current phase. */
static kaps_http_state on_line(kaps_http_response *r, char *line) {
  switch (r->phase) {
    case P_STATUS: return status_line(r, line);
    case P_HEADERS: return header_line(r, line);
    case P_CHUNK_SIZE: return chunk_size_line(r, line);
    case P_CHUNK_END:
      if (line[0] != '\0') return fail(r, KAPS_HTTP_ERR_MALFORMED);
      r->phase = P_CHUNK_SIZE;
      return KAPS_HTTP_MORE;
    case P_TRAILERS: return line[0] == '\0' ? done(r) : KAPS_HTTP_MORE;
  }
  return fail(r, KAPS_HTTP_ERR_MALFORMED);
}

kaps_http_state kaps_http_response_feed(kaps_http_response *r, const char *data, size_t len) {
  size_t i = 0;
  while (i < len && r->state == KAPS_HTTP_MORE) {
    if (r->phase == P_BODY_LENGTH || r->phase == P_BODY_EOF || r->phase == P_CHUNK_DATA) {
      size_t n = len - i;
      if (r->phase == P_BODY_LENGTH && n > (size_t)r->content_length - r->body.len) n = (size_t)r->content_length - r->body.len;
      if (r->phase == P_CHUNK_DATA && n > r->chunk_left) n = r->chunk_left;
      if (add_body(r, data + i, n) != KAPS_HTTP_MORE) return r->state;
      i += n;
      if (r->phase == P_BODY_LENGTH && r->body.len == (size_t)r->content_length) return done(r);
      if (r->phase == P_CHUNK_DATA) {
        r->chunk_left -= n;
        if (r->chunk_left == 0) r->phase = P_CHUNK_END;
      }
      continue;
    }
    char c = data[i++];
    if (c == '\n') {
      size_t l = r->line.len;
      if (l > 0 && r->line.data[l - 1] == '\r') r->line.data[--r->line.len] = '\0';
      kaps_buf_append(&r->line, "", 0);
      char *line = r->line.data;
      on_line(r, line);
      kaps_buf_reset(&r->line);
    } else {
      if (r->line.len >= MAX_LINE) return fail(r, KAPS_HTTP_ERR_MALFORMED);
      kaps_buf_putc(&r->line, c);
    }
  }
  return r->state;
}

kaps_http_state kaps_http_response_finish(kaps_http_response *r) {
  if (r->state != KAPS_HTTP_MORE) return r->state;
  if (r->phase == P_BODY_EOF) return done(r);
  return fail(r, KAPS_HTTP_ERR_TRUNCATED);
}
