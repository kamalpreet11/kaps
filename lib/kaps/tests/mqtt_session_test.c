/* What a session refuses before it reaches the network. The connection itself
 * is tested against a broker in tools/net/mqtt.test.mjs. */
#include "check.h"
#include "mqtt_session.h"

static void heard(void *context, const kaps_mqtt_packet *packet) { (void)packet; ++*(int *)context; }

int main(void) {
  kaps_mqtt_options options;
  memset(&options, 0, sizeof options);
  kaps_net_error error = KAPS_NET_OK;
  int refused = 9, calls = 0;
  options.url = "http://mqtt.example.com/";
  expect_true("an address that isn't encrypted opens nothing", kaps_mqtt_open(&options, heard, &calls, &error, &refused) == NULL);
  expect_int("and is a bad address", error, KAPS_NET_BAD_URL);
  expect_int("not a refused login", refused, 0);
  options.url = "https://mqtt.example.com/";
  options.tls.ca_file = "/no/such/file";
  expect_true("without the CA bundle nothing opens", kaps_mqtt_open(&options, heard, &calls, &error, &refused) == NULL);
  expect_int("and that is the reason given", error, KAPS_NET_CA_FILE);
  expect_int("nothing was heard", calls, 0);
  kaps_mqtt_close(NULL, 1); /* closing nothing is fine */
  return check_done();
}
