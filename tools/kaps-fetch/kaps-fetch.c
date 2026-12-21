/* kaps-fetch: one HTTPS request through Kaps's own TLS stack, printed as a line
 * of JSON. Used by the tests on the Mac and over SSH on the iPod:
 *
 *   kaps-fetch [--ca FILE] [--cert FILE --key FILE] [--timeout MS]
 *              [--method POST] [--body TEXT] [--header 'Name: value']... URL
 *
 * The CA bundle defaults to the one inside the installed Kaps.app. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "https.h"
#include "json.h"

#define MAX_HEADERS 16

int main(int argc, char **argv) {
  kaps_https_request req;
  memset(&req, 0, sizeof req);
  req.tls.ca_file = "/var/kaps/Kaps.app/cacert.pem";
  kaps_http_header headers[MAX_HEADERS];
  char names[MAX_HEADERS][128];
  size_t header_count = 0;

  for (int i = 1; i < argc; i++) {
    const char *arg = argv[i];
    const char *value = i + 1 < argc ? argv[i + 1] : NULL;
    if (strcmp(arg, "--ca") == 0 && value) req.tls.ca_file = argv[++i];
    else if (strcmp(arg, "--cert") == 0 && value) req.tls.cert_file = argv[++i];
    else if (strcmp(arg, "--key") == 0 && value) req.tls.key_file = argv[++i];
    else if (strcmp(arg, "--timeout") == 0 && value) req.tls.timeout_ms = atoi(argv[++i]);
    else if (strcmp(arg, "--method") == 0 && value) req.method = argv[++i];
    else if (strcmp(arg, "--body") == 0 && value) {
      req.body = argv[++i];
      req.body_len = strlen(req.body);
    } else if (strcmp(arg, "--header") == 0 && value && header_count < MAX_HEADERS) {
      const char *colon = strchr(argv[++i], ':');
      if (colon == NULL || (size_t)(colon - argv[i]) >= sizeof names[0]) continue;
      memcpy(names[header_count], argv[i], (size_t)(colon - argv[i]));
      names[header_count][colon - argv[i]] = '\0';
      headers[header_count].name = names[header_count];
      headers[header_count].value = colon[1] == ' ' ? colon + 2 : colon + 1;
      header_count++;
    } else if (arg[0] != '-' && req.url == NULL) {
      req.url = arg;
    } else {
      fprintf(stderr, "usage: kaps-fetch [--ca FILE] [--cert FILE --key FILE] [--timeout MS] "
                      "[--method M] [--body TEXT] [--header 'N: V'] URL\n");
      return 2;
    }
  }
  req.headers = headers;
  req.header_count = header_count;

  kaps_https_result res;
  kaps_https_fetch(&req, &res);

  kaps_buf out;
  kaps_buf_init(&out);
  kaps_json_writer w;
  kaps_jw_init(&w, &out);
  kaps_jw_begin_object(&w);
  kaps_jw_key(&w, "error");
  kaps_jw_string(&w, kaps_net_error_code(res.error));
  kaps_jw_key(&w, "message");
  kaps_jw_string(&w, kaps_net_error_text(res.error));
  kaps_jw_key(&w, "status");
  kaps_jw_int(&w, res.status);
  kaps_jw_key(&w, "tls");
  kaps_jw_string(&w, res.tls_version);
  kaps_jw_key(&w, "cipher");
  kaps_jw_string(&w, res.cipher);
  kaps_jw_key(&w, "ms");
  kaps_jw_int(&w, res.elapsed_ms);
  kaps_jw_key(&w, "contentType");
  kaps_jw_string(&w, res.content_type);
  kaps_jw_key(&w, "body");
  kaps_jw_string(&w, kaps_buf_cstr(&res.body));
  kaps_jw_end_object(&w);
  puts(kaps_buf_cstr(&out));
  kaps_buf_free(&out);
  int failed = res.error != KAPS_NET_OK;
  kaps_https_result_free(&res);
  return failed;
}
