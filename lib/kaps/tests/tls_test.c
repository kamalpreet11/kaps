/* The rules behind TLS error reports. Real handshakes are tested in tools/net/tls.test.mjs. */
#include <mbedtls/x509.h>

#include <netdb.h>
#include <pthread.h>
#include <sys/socket.h>

#include "check.h"
#include "https.h"
#include "tls.h"

/* Address order: IPv4 first, because an iPod on Wi-Fi without IPv6 waits out the
 * whole timeout on an IPv6 address before trying the next one. */
static void address_order(void) {
  struct addrinfo v6a = {0}, v4a = {0}, v6b = {0}, v4b = {0};
  v6a.ai_family = AF_INET6;
  v4a.ai_family = AF_INET;
  v6b.ai_family = AF_INET6;
  v4b.ai_family = AF_INET;
  v6a.ai_next = &v4a;
  v4a.ai_next = &v6b;
  v6b.ai_next = &v4b;
  struct addrinfo *list = &v6a;
  kaps_tls_prefer_ipv4(&list);
  expect_true("the first IPv4 address comes first", list == &v4a);
  expect_true("then the second IPv4 address", list->ai_next == &v4b);
  expect_true("then the IPv6 addresses, in order", list->ai_next->ai_next == &v6a && v6a.ai_next == &v6b);
  expect_true("and the list ends", v6b.ai_next == NULL);
  struct addrinfo *empty = NULL;
  kaps_tls_prefer_ipv4(&empty);
  expect_true("an empty list stays empty", empty == NULL);

  expect_int("with another address left, an attempt gets 3 s", kaps_tls_attempt_timeout(20000, 1), 3000);
  expect_int("the last address gets the whole timeout", kaps_tls_attempt_timeout(20000, 0), 20000);
  expect_int("a short timeout is never stretched", kaps_tls_attempt_timeout(2000, 1), 2000);
}

/* The chat's request runs beside the others, so two may load the CA bundle at
 * once. Nothing listens on port 1: getting as far as "connect" means it loaded. */
static void *fetch(void *error) {
  kaps_https_request request = {0};
  kaps_https_result result;
  request.url = "https://127.0.0.1:1/";
  request.tls.ca_file = KAPS_TEST_CA;
  request.tls.timeout_ms = 5000;
  kaps_https_fetch(&request, &result);
  *(kaps_net_error *)error = result.error;
  kaps_https_result_free(&result);
  return NULL;
}

static void at_once(void) {
  pthread_t threads[8];
  kaps_net_error errors[8];
  for (int i = 0; i < 8; i++) pthread_create(&threads[i], NULL, fetch, &errors[i]);
  for (int i = 0; i < 8; i++) pthread_join(threads[i], NULL);
  for (int i = 0; i < 8; i++) expect_int("requests at once share the CA bundle", errors[i], KAPS_NET_CONNECT);
}

int main(void) {
  address_order();
  at_once();
  time_t now = KAPS_TLS_EARLIEST_SANE_TIME + 86400;
  time_t past = (time_t)1262304000; /* 2010-01-01: an iPod whose clock reset */

  expect_int("an unknown issuer is untrusted", kaps_tls_verify_error(MBEDTLS_X509_BADCERT_NOT_TRUSTED, now),
             KAPS_NET_CERT_UNTRUSTED);
  expect_int("a name mismatch is a host name error", kaps_tls_verify_error(MBEDTLS_X509_BADCERT_CN_MISMATCH, now),
             KAPS_NET_CERT_HOSTNAME);
  expect_int("an expired certificate with a sane clock is expired", kaps_tls_verify_error(MBEDTLS_X509_BADCERT_EXPIRED, now),
             KAPS_NET_CERT_EXPIRED);
  expect_int("a not-yet-valid certificate with a clock in the past is the clock",
             kaps_tls_verify_error(MBEDTLS_X509_BADCERT_FUTURE, past), KAPS_NET_CLOCK);
  expect_int("an expired certificate with a clock in the past is the clock",
             kaps_tls_verify_error(MBEDTLS_X509_BADCERT_EXPIRED | MBEDTLS_X509_BADCERT_NOT_TRUSTED, past), KAPS_NET_CLOCK);
  expect_int("a name mismatch wins over expiry", kaps_tls_verify_error(MBEDTLS_X509_BADCERT_CN_MISMATCH | MBEDTLS_X509_BADCERT_EXPIRED, now),
             KAPS_NET_CERT_HOSTNAME);
  expect_int("other failures are untrusted", kaps_tls_verify_error(MBEDTLS_X509_BADCERT_BAD_KEY, now), KAPS_NET_CERT_UNTRUSTED);

  expect_int("protocol_version means the server wants another TLS version", kaps_tls_alert_error(70, 0), KAPS_NET_TLS_VERSION);
  expect_int("certificate_required without a client cert", kaps_tls_alert_error(116, 0), KAPS_NET_CLIENT_CERT_REQUIRED);
  expect_int("handshake_failure without a client cert means one is required", kaps_tls_alert_error(40, 0),
             KAPS_NET_CLIENT_CERT_REQUIRED);
  expect_int("handshake_failure with a client cert is a plain handshake failure", kaps_tls_alert_error(40, 1),
             KAPS_NET_HANDSHAKE);
  expect_int("bad_certificate after sending ours is a plain handshake failure", kaps_tls_alert_error(42, 1), KAPS_NET_HANDSHAKE);
  expect_int("unknown_ca after sending ours is a plain handshake failure", kaps_tls_alert_error(48, 1), KAPS_NET_HANDSHAKE);

  time_t bundle = (time_t)1796256000; /* 2026-12-03 */
  expect_int("a bundle under a year old is fresh", kaps_tls_ca_bundle_stale(bundle, bundle + 300 * 86400), 0);
  expect_int("a bundle over a year old is stale", kaps_tls_ca_bundle_stale(bundle, bundle + 400 * 86400), 1);
  return check_done();
}
