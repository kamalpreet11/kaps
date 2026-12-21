/* The rules behind TLS error reports. Real handshakes are tested in tools/net/tls.test.mjs. */
#include <mbedtls/x509.h>

#include "check.h"
#include "tls.h"

int main(void) {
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
