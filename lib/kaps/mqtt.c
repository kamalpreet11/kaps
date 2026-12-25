#include "mqtt.h"

#include <string.h>

#define MAX_FIELD 65535
#define MAX_REMAINING 268435455 /* four length bytes */

static int put_u16(kaps_buf *out, size_t n) {
  kaps_buf_putc(out, (char)(n >> 8));
  return kaps_buf_putc(out, (char)n);
}

static int put_field(kaps_buf *out, const char *text) {
  size_t len = strlen(text);
  put_u16(out, len);
  return kaps_buf_append(out, text, len);
}

/* The first byte and the length of everything after it, 7 bits a byte. */
static void put_header(kaps_buf *out, int first, size_t remaining) {
  kaps_buf_putc(out, (char)first);
  do {
    int byte = remaining & 0x7f;
    remaining >>= 7;
    kaps_buf_putc(out, (char)(remaining ? byte | 0x80 : byte));
  } while (remaining);
}

static int done(const kaps_buf *out) { return out->failed ? -1 : 0; }

int kaps_mqtt_connect(kaps_buf *out, const kaps_mqtt_login *login) {
  const char *fields[5] = {login->client_id, login->will_topic, login->will_topic ? login->will_payload : NULL, login->user, login->password};
  size_t remaining = 10;
  for (int i = 0; i < 5; i++) {
    if (fields[i] == NULL) continue;
    if (strlen(fields[i]) > MAX_FIELD) return -1;
    remaining += 2 + strlen(fields[i]);
  }
  int flags = 0x02; /* clean session */
  if (login->will_topic) flags |= 0x04 | 0x08 | 0x20; /* a will, QoS 1, retained */
  if (login->user) flags |= 0x80;
  if (login->password) flags |= 0x40;
  put_header(out, 0x10, remaining);
  put_field(out, "MQTT");
  kaps_buf_putc(out, 4); /* 3.1.1 */
  kaps_buf_putc(out, (char)flags);
  put_u16(out, login->keep_alive);
  for (int i = 0; i < 5; i++) {
    if (fields[i]) put_field(out, fields[i]);
  }
  return done(out);
}

int kaps_mqtt_subscribe(kaps_buf *out, unsigned short id, const char *const *topics, size_t count) {
  size_t remaining = 2;
  for (size_t i = 0; i < count; i++) {
    if (strlen(topics[i]) > MAX_FIELD) return -1;
    remaining += 3 + strlen(topics[i]);
  }
  put_header(out, 0x82, remaining);
  put_u16(out, id);
  for (size_t i = 0; i < count; i++) {
    put_field(out, topics[i]);
    kaps_buf_putc(out, 1);
  }
  return done(out);
}

int kaps_mqtt_publish(kaps_buf *out, unsigned short id, const char *topic, const void *payload, size_t len, int retain) {
  size_t topic_len = strlen(topic);
  if (topic_len > MAX_FIELD || len > MAX_REMAINING - topic_len - 4) return -1;
  put_header(out, 0x32 | (retain ? 1 : 0), topic_len + 4 + len);
  put_field(out, topic);
  put_u16(out, id);
  if (len) kaps_buf_append(out, payload, len);
  return done(out);
}

int kaps_mqtt_puback(kaps_buf *out, unsigned short id) {
  put_header(out, 0x40, 2);
  return put_u16(out, id);
}

int kaps_mqtt_ping(kaps_buf *out) {
  put_header(out, 0xc0, 0);
  return done(out);
}

int kaps_mqtt_disconnect(kaps_buf *out) {
  put_header(out, 0xe0, 0);
  return done(out);
}

long kaps_mqtt_read(const char *data, size_t len, kaps_mqtt_packet *packet) {
  const unsigned char *p = (const unsigned char *)data;
  memset(packet, 0, sizeof *packet);
  size_t remaining = 0, at = 1;
  for (int shift = 0;; shift += 7) {
    if (shift > 21) return -1;
    if (at >= len) return 0;
    remaining |= (size_t)(p[at] & 0x7f) << shift;
    if (!(p[at++] & 0x80)) break;
  }
  if (remaining > KAPS_MQTT_MAX_PACKET) return -1;
  if (len - at < remaining) return 0;

  const unsigned char *body = p + at;
  packet->type = p[0] >> 4;
  switch (packet->type) {
    case KAPS_MQTT_CONNACK:
      if (remaining != 2) return -1;
      packet->code = body[1];
      break;
    case KAPS_MQTT_PUBACK:
      if (remaining != 2) return -1;
      packet->id = (unsigned short)(body[0] << 8 | body[1]);
      break;
    case KAPS_MQTT_SUBACK:
      if (remaining < 3) return -1;
      packet->id = (unsigned short)(body[0] << 8 | body[1]);
      packet->code = 1;
      for (size_t i = 2; i < remaining; i++) {
        if (body[i] & 0x80) packet->code = 0;
      }
      break;
    case KAPS_MQTT_PUBLISH: {
      if (remaining < 2) return -1;
      size_t topic_len = (size_t)(body[0] << 8 | body[1]), used = 2 + topic_len;
      if (used > remaining || topic_len >= sizeof packet->topic) return -1;
      memcpy(packet->topic, body + 2, topic_len);
      if (p[0] & 0x06) {
        if (remaining - used < 2) return -1;
        packet->id = (unsigned short)(body[used] << 8 | body[used + 1]);
        used += 2;
      }
      packet->retained = p[0] & 1;
      packet->payload = (const char *)body + used;
      packet->payload_len = remaining - used;
      break;
    }
    default: break; /* a ping's answer, or something Kaps has no use for */
  }
  return (long)(at + remaining);
}
