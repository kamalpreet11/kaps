#include "url.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

int kaps_url_parse(const char *text, kaps_url *url) {
  if (text == NULL || strncmp(text, "https://", 8) != 0) return -1;
  memset(url, 0, sizeof *url);
  for (const char *c = text; *c; c++) {
    if ((unsigned char)*c <= ' ' || *c == 0x7f) return -1;
  }
  const char *host = text + 8;
  size_t host_len = strcspn(host, ":/?#");
  if (host_len == 0 || host_len >= sizeof url->host) return -1;
  for (size_t i = 0; i < host_len; i++) {
    char c = host[i];
    if (!(isalnum((unsigned char)c) || c == '-' || c == '.')) return -1;
    url->host[i] = (char)tolower((unsigned char)c);
  }
  const char *rest = host + host_len;
  url->port = 443;
  if (*rest == ':') {
    char *end;
    long port = strtol(rest + 1, &end, 10);
    if (end == rest + 1 || port < 1 || port > 65535 || (*end && !strchr("/?#", *end))) return -1;
    url->port = (unsigned short)port;
    rest = end;
  }
  size_t path_len = strcspn(rest, "#");
  size_t prefix = (*rest == '/') ? 0 : 1;
  if (path_len + prefix >= sizeof url->path) return -1;
  if (prefix) url->path[0] = '/';
  memcpy(url->path + prefix, rest, path_len);
  url->path[path_len + prefix] = '\0';
  return 0;
}

int kaps_url_encode(kaps_buf *out, const char *text) {
  static const char hex[] = "0123456789ABCDEF";
  for (const unsigned char *p = (const unsigned char *)text; *p; p++) {
    if (isalnum(*p) || *p == '-' || *p == '_' || *p == '.' || *p == '~') {
      kaps_buf_putc(out, (char)*p);
    } else {
      char esc[3] = {'%', hex[*p >> 4], hex[*p & 15]};
      kaps_buf_append(out, esc, 3);
    }
  }
  return out->failed ? -1 : 0;
}
