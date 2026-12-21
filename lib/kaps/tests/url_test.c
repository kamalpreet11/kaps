/* https:// URL parsing and query encoding. */
#include "check.h"
#include "url.h"

int main(void) {
  kaps_url u;
  expect_int("a full URL parses", kaps_url_parse("https://api.example.com:8443/v1/forecast?a=1&b=2", &u), 0);
  expect_str("the host is read", u.host, "api.example.com");
  expect_int("the port is read", u.port, 8443);
  expect_str("the path keeps its query", u.path, "/v1/forecast?a=1&b=2");

  expect_int("a URL without a port parses", kaps_url_parse("https://example.com/x", &u), 0);
  expect_int("https defaults to port 443", u.port, 443);
  expect_int("a bare host parses", kaps_url_parse("https://Example.COM", &u), 0);
  expect_str("a bare host gets the path /", u.path, "/");
  expect_str("the host is lowercased", u.host, "example.com");
  expect_int("a query right after the host parses", kaps_url_parse("https://example.com?q=1", &u), 0);
  expect_str("a query right after the host gets a leading /", u.path, "/?q=1");
  expect_int("a fragment is dropped", kaps_url_parse("https://example.com/a#top", &u), 0);
  expect_str("the path stops at the fragment", u.path, "/a");

  expect_int("plain http is rejected", kaps_url_parse("http://example.com/", &u), -1);
  expect_int("other schemes are rejected", kaps_url_parse("ftp://example.com/", &u), -1);
  expect_int("a missing host is rejected", kaps_url_parse("https:///path", &u), -1);
  expect_int("user info is rejected", kaps_url_parse("https://user:pw@example.com/", &u), -1);
  expect_int("port 0 is rejected", kaps_url_parse("https://example.com:0/", &u), -1);
  expect_int("a port above 65535 is rejected", kaps_url_parse("https://example.com:70000/", &u), -1);
  expect_int("a non-numeric port is rejected", kaps_url_parse("https://example.com:ab/", &u), -1);
  expect_int("spaces are rejected", kaps_url_parse("https://example.com/a b", &u), -1);
  expect_int("NULL is rejected", kaps_url_parse(NULL, &u), -1);

  kaps_buf b;
  kaps_buf_init(&b);
  kaps_url_encode(&b, "S\xc3\xa3o Paulo & co/x=1~a_b-c.d");
  expect_str("encoding escapes spaces, UTF-8 bytes and reserved characters", kaps_buf_cstr(&b),
             "S%C3%A3o%20Paulo%20%26%20co%2Fx%3D1~a_b-c.d");
  kaps_buf_free(&b);
  return check_done();
}
