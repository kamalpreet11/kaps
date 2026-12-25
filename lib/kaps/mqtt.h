/* MQTT 3.1.1 packets, written into a kaps_buf and read from bytes. No I/O:
 * lib/kaps/mqtt_session.c moves them. Everything is published at QoS 1. */
#ifndef KAPS_MQTT_H
#define KAPS_MQTT_H

#include <stddef.h>

#include "buf.h"

/* The largest packet Kaps reads: a 64 KB picture with room to spare. */
#define KAPS_MQTT_MAX_PACKET (80 * 1024)

typedef enum {
  KAPS_MQTT_CONNACK = 2,
  KAPS_MQTT_PUBLISH = 3,
  KAPS_MQTT_PUBACK = 4,
  KAPS_MQTT_SUBACK = 9,
  KAPS_MQTT_PINGRESP = 13,
} kaps_mqtt_type;

typedef struct {
  int type;          /* a kaps_mqtt_type */
  int code;          /* CONNACK: 0 when let in. SUBACK: 1 when every topic was granted */
  unsigned short id; /* PUBLISH (0 at QoS 0), PUBACK and SUBACK */
  int retained;
  char topic[128];
  const char *payload; /* PUBLISH: points into the bytes that were read */
  size_t payload_len;
} kaps_mqtt_packet;

typedef struct {
  const char *client_id;
  const char *user;
  const char *password;
  unsigned short keep_alive; /* seconds */
  const char *will_topic;    /* retained, QoS 1; NULL for none */
  const char *will_payload;
} kaps_mqtt_login;

/* Each returns 0, or -1 when something doesn't fit or memory ran out. */
int kaps_mqtt_connect(kaps_buf *out, const kaps_mqtt_login *login); /* a clean session */
int kaps_mqtt_subscribe(kaps_buf *out, unsigned short id, const char *const *topics, size_t count);
int kaps_mqtt_publish(kaps_buf *out, unsigned short id, const char *topic, const void *payload, size_t len, int retain);
int kaps_mqtt_puback(kaps_buf *out, unsigned short id);
int kaps_mqtt_ping(kaps_buf *out);
int kaps_mqtt_disconnect(kaps_buf *out);

/* Reads one packet from the front of `data`. Returns the bytes it took, 0 when
 * the packet isn't all there yet, or -1 when it is malformed or too long. */
long kaps_mqtt_read(const char *data, size_t len, kaps_mqtt_packet *packet);

#endif
