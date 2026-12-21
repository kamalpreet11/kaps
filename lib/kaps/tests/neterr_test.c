/* Error codes and messages. */
#include "check.h"
#include "neterr.h"

int main(void) {
  expect_str("ok has a code", kaps_net_error_code(KAPS_NET_OK), "ok");
  expect_str("an untrusted certificate has a code", kaps_net_error_code(KAPS_NET_CERT_UNTRUSTED), "cert-untrusted");
  expect_str("a wrong clock says so in plain words", kaps_net_error_text(KAPS_NET_CLOCK),
             "The iPod's clock is wrong, so certificates can't be checked. Set the date and time.");
  int all = 1;
  for (int e = 0; e < KAPS_NET_ERROR_COUNT; e++) {
    if (strcmp(kaps_net_error_code((kaps_net_error)e), "unknown") == 0 || kaps_net_error_text((kaps_net_error)e)[0] == 0) all = 0;
  }
  expect_true("every error has a code and a message", all);
  expect_str("an out-of-range value is unknown", kaps_net_error_code(KAPS_NET_ERROR_COUNT), "unknown");
  return check_done();
}
