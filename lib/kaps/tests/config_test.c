/* The iPod's config file. */
#include "check.h"
#include "config.h"

int main(void) {
  const char *text =
      "# Endpoints for Settings > Network\n"
      "check.hooks.url = https://hooks.example.com/\n"
      "\n"
      "  check.mqtt.url=https://mqtt.example.com/   \r\n"
      "check.mqtt.cert = mqtt/client.pem\n"
      "check.mqtt.key = /abs/client.key\n"
      "not a setting\n"
      "check.hooks.url = https://hooks2.example.com/\n"
      "secret.token = abcdefghij\n";
  kaps_config c;
  kaps_config_parse(text, strlen(text), &c);
  expect_str("a value is read", kaps_config_get(&c, "check.mqtt.cert"), "mqtt/client.pem");
  expect_str("spaces and CRLF around keys and values are trimmed", kaps_config_get(&c, "check.mqtt.url"),
             "https://mqtt.example.com/");
  expect_str("a later line replaces an earlier one", kaps_config_get(&c, "check.hooks.url"), "https://hooks2.example.com/");
  expect_true("a missing key is NULL", kaps_config_get(&c, "nope") == NULL);
  expect_true("comments and lines without = are skipped", kaps_config_get(&c, "not a setting") == NULL);

  kaps_check checks[8];
  size_t n = kaps_config_checks(&c, "/var/mobile/Library/Kaps", checks, 8);
  expect_int("Open-Meteo plus the two configured checks", (long)n, 3);
  expect_str("Open-Meteo is built in and first", checks[0].name, "Open-Meteo");
  expect_true("Open-Meteo's check is https", strncmp(checks[0].url, "https://api.open-meteo.com/", 27) == 0);
  expect_str("configured checks follow in file order", checks[1].name, "hooks");
  expect_str("the second configured check", checks[2].name, "mqtt");
  expect_str("a check without a certificate has none", checks[1].cert, "");
  expect_str("a relative certificate path is resolved against the folder", checks[2].cert,
             "/var/mobile/Library/Kaps/mqtt/client.pem");
  expect_str("an absolute key path is kept", checks[2].key, "/abs/client.key");
  expect_int("max limits how many are written", (long)kaps_config_checks(&c, "/d", checks, 2), 2);

  kaps_config empty;
  kaps_config_parse("", 0, &empty);
  expect_int("with no config, only Open-Meteo is checked", (long)kaps_config_checks(&empty, "/d", checks, 8), 1);

  const char *with_agent =
      "agent.url = https://agent.example.com/webhook/kaps\nagent.secret = s3cret\n"
      "agent.cert = mqtt/client.pem\nagent.key = /abs/client.key\n";
  kaps_config a;
  kaps_agent agent;
  kaps_config_parse(with_agent, strlen(with_agent), &a);
  expect_int("the agent is set up when all four lines are there", kaps_config_agent(&a, "/d", &agent), 1);
  expect_str("its address", agent.url, "https://agent.example.com/webhook/kaps");
  expect_str("its secret", agent.secret, "s3cret");
  expect_str("its certificate, from the folder", agent.cert, "/d/mqtt/client.pem");
  expect_str("its key", agent.key, "/abs/client.key");
  kaps_config_parse(with_agent, strlen(with_agent) - 30, &a);
  expect_int("the agent isn't set up with a line missing", kaps_config_agent(&a, "/d", &agent), 0);
  expect_int("nor with no lines", kaps_config_agent(&empty, "/d", &agent), 0);

  const char *with_broker =
      "mqtt.url = wss://mqtt.example.com/\nmqtt.user = kaps-ipod\nmqtt.password = ab=/+==\n"
      "mqtt.cert = mqtt/client.pem\nmqtt.key = mqtt/client.key\n";
  kaps_broker broker;
  kaps_config_parse(with_broker, strlen(with_broker), &a);
  expect_int("the broker is set up when all five lines are there", kaps_config_broker(&a, "/d", &broker), 1);
  expect_str("a wss address is reached over https", broker.url, "https://mqtt.example.com/");
  expect_str("a password keeps its equals signs", broker.password, "ab=/+==");
  expect_str("the broker's certificate, from the folder", broker.cert, "/d/mqtt/client.pem");
  kaps_config_parse(with_broker, strlen(with_broker) - 27, &a);
  expect_int("the broker isn't set up with a line missing", kaps_config_broker(&a, "/d", &broker), 0);
  expect_int("nor is it with no lines", kaps_config_broker(&empty, "/d", &broker), 0);

  char masked[64];
  kaps_config_mask(kaps_config_get(&c, "secret.token"), masked, sizeof masked);
  expect_str("a secret is shown only as its length", masked, "set, 10 characters");
  expect_true("the mask never contains the secret", strstr(masked, "abc") == NULL);
  kaps_config_mask(NULL, masked, sizeof masked);
  expect_str("a missing secret is not set", masked, "not set");
  kaps_config_mask("", masked, sizeof masked);
  expect_str("an empty secret is not set", masked, "not set");

  char many[8000] = "";
  for (int i = 0; i < 80; i++) {
    char line[64];
    snprintf(line, sizeof line, "k%d = v\n", i);
    strcat(many, line);
  }
  kaps_config_parse(many, strlen(many), &c);
  expect_int("entries past the limit are dropped", (long)c.count, KAPS_CONFIG_MAX);
  return check_done();
}
