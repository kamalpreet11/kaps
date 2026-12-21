/* What an HTTPS request reports before it touches the network. Real requests
 * are tested against a local server in tools/net/tls.test.mjs. */
#include "check.h"
#include "https.h"

int main(void) {
  kaps_https_request req = {0};
  kaps_https_result res;
  req.url = "http://example.com/";
  req.tls.ca_file = "/nonexistent";
  kaps_https_fetch(&req, &res);
  expect_int("a non-https URL fails as a bad URL", res.error, KAPS_NET_BAD_URL);
  kaps_https_result_free(&res);

  req.url = "https://example.invalid/";
  req.tls.ca_file = "/nonexistent/ca.pem";
  kaps_https_fetch(&req, &res);
  expect_int("a missing CA bundle fails before connecting", res.error, KAPS_NET_CA_FILE);
  kaps_https_result_free(&res);

  long long a = kaps_monotonic_ms();
  long long b = kaps_monotonic_ms();
  expect_true("the monotonic clock never goes back", b >= a && a > 0);
  return check_done();
}
