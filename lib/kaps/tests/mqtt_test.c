/* MQTT packets, byte for byte. */
#include <stdlib.h>

#include "check.h"
#include "mqtt.h"

static void expect_bytes(const char *name, const kaps_buf *got, const char *want, size_t len) {
  expect_true(name, !got->failed && got->len == len && memcmp(got->data, want, len) == 0);
}

int main(void) {
  kaps_buf b;
  kaps_buf_init(&b);
  kaps_mqtt_login login = {"id", "u", "pw", 30, "w", "off"};
  expect_int("connect is written", kaps_mqtt_connect(&b, &login), 0);
  static const char connect[] = "\x10\x1d\x00\x04MQTT\x04\xee\x00\x1e\x00\x02id\x00\x01w\x00\x03off\x00\x01u\x00\x02pw";
  expect_bytes("connect: clean session, retained will at QoS 1, login", &b, connect, sizeof connect - 1);
  kaps_buf_reset(&b);
  login.will_topic = NULL;
  kaps_mqtt_connect(&b, &login);
  static const char no_will[] = "\x10\x15\x00\x04MQTT\x04\xc2\x00\x1e\x00\x02id\x00\x01u\x00\x02pw";
  expect_bytes("connect without a will", &b, no_will, sizeof no_will - 1);

  kaps_buf_reset(&b);
  const char *topics[] = {"a/b", "c"};
  kaps_mqtt_subscribe(&b, 7, topics, 2);
  expect_bytes("subscribe asks for QoS 1", &b, "\x82\x0c\x00\x07\x00\x03" "a/b\x01\x00\x01" "c\x01", 14);
  kaps_buf_reset(&b);
  kaps_mqtt_publish(&b, 9, "t", "hi", 2, 1);
  expect_bytes("publish is retained at QoS 1", &b, "\x33\x07\x00\x01t\x00\x09hi", 9);
  kaps_buf_reset(&b);
  kaps_mqtt_puback(&b, 0x0102);
  kaps_mqtt_ping(&b);
  kaps_mqtt_disconnect(&b);
  expect_bytes("puback, ping and disconnect", &b, "\x40\x02\x01\x02\xc0\x00\xe0\x00", 8);

  char *big = calloc(1, 70000);
  kaps_buf_reset(&b);
  expect_int("a large publish is written", kaps_mqtt_publish(&b, 1, "t", big, 200, 0), 0);
  expect_bytes("its length takes two bytes", &(kaps_buf){b.data, 3, 0, 0}, "\x32\xcd\x01", 3);
  char *long_topic = malloc(70001);
  memset(long_topic, 'x', 70000);
  long_topic[70000] = '\0';
  expect_int("a topic over 65535 bytes is refused", kaps_mqtt_publish(&b, 1, long_topic, "", 0, 0), -1);

  kaps_mqtt_packet p;
  expect_int("a connack is read", kaps_mqtt_read("\x20\x02\x00\x05", 4, &p), 4);
  expect_int("with its code", p.type == KAPS_MQTT_CONNACK ? p.code : -1, 5);
  expect_int("a puback is read", kaps_mqtt_read("\x40\x02\x01\x02", 4, &p), 4);
  expect_int("with its id", p.id, 0x0102);
  kaps_mqtt_read("\x90\x04\x00\x07\x01\x00", 6, &p);
  expect_int("a suback that granted everything", p.type == KAPS_MQTT_SUBACK ? p.code : -1, 1);
  kaps_mqtt_read("\x90\x04\x00\x07\x01\x80", 6, &p);
  expect_int("a suback that refused a topic", p.code, 0);
  expect_int("a ping's answer is read", kaps_mqtt_read("\xd0\x00", 2, &p), 2);

  static const char two[] = "\x33\x07\x00\x01t\x00\x09hi\x30\x04\x00\x01u!";
  size_t first = 9, all = sizeof two - 1;
  int early = 0;
  for (size_t n = 0; n < first; n++) early += kaps_mqtt_read(two, n, &p) != 0;
  expect_int("a publish split at any byte waits for the rest", early, 0);
  expect_int("then it is read", kaps_mqtt_read(two, all, &p), 9);
  expect_str("its topic", p.topic, "t");
  expect_true("its payload, id and retained flag", p.payload_len == 2 && memcmp(p.payload, "hi", 2) == 0 && p.id == 9 && p.retained);
  expect_int("and the next one after it, at QoS 0", kaps_mqtt_read(two + 9, all - 9, &p), 6);
  expect_true("without an id", p.id == 0 && p.payload_len == 1 && !p.retained);
  expect_int("an empty payload is allowed", kaps_mqtt_read("\x31\x03\x00\x01t", 5, &p), 5);
  expect_int("and has no length", (long)p.payload_len, 0);

  expect_int("a length over four bytes is malformed", kaps_mqtt_read("\x30\xff\xff\xff\xff\x01", 6, &p), -1);
  expect_int("a packet over the limit is refused before it arrives", kaps_mqtt_read("\x30\xff\xff\x7f", 4, &p), -1);
  expect_int("a topic longer than its packet is malformed", kaps_mqtt_read("\x30\x03\x00\x09t", 5, &p), -1);
  expect_int("a publish with no room for its id is malformed", kaps_mqtt_read("\x32\x03\x00\x01t", 5, &p), -1);
  expect_int("a short connack is malformed", kaps_mqtt_read("\x20\x01\x00", 3, &p), -1);
  char odd[140] = "\x30\x7f\x00\x7d";
  odd[1] = (char)0x84; odd[2] = 1; odd[3] = 0; odd[4] = (char)0x82;
  expect_int("a topic too long to keep is malformed", kaps_mqtt_read(odd, 135, &p), -1);
  free(big);
  free(long_topic);
  kaps_buf_free(&b);
  return check_done();
}
