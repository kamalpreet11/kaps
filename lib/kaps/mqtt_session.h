/* One connection to an MQTT broker over a WebSocket and TLS. Everything
 * blocks, so it belongs on a thread of its own, and only that thread may use it. */
#ifndef KAPS_MQTT_SESSION_H
#define KAPS_MQTT_SESSION_H

#include "mqtt.h"
#include "neterr.h"
#include "tls.h"

typedef struct {
  const char *url; /* https://, as kaps_config_broker gives it */
  kaps_tls_options tls;
  kaps_mqtt_login login;
  const char *const *topics; /* subscribed to on connecting */
  size_t topic_count;
} kaps_mqtt_options;

typedef struct kaps_mqtt_session kaps_mqtt_session;

/* Hears each PUBLISH, already acknowledged, and each PUBACK. The packet is
 * valid only during the call. */
typedef void (*kaps_mqtt_heard)(void *context, const kaps_mqtt_packet *packet);

/* Connects, logs in and subscribes. Returns NULL with `error` set on failure;
 * `refused` is the broker's code when it turned the login away, or 0. */
kaps_mqtt_session *kaps_mqtt_open(const kaps_mqtt_options *options, kaps_mqtt_heard heard, void *context, kaps_net_error *error,
                                  int *refused);

/* Publishes at QoS 1. The broker's PUBACK with the same id comes in a later poll. */
kaps_net_error kaps_mqtt_send(kaps_mqtt_session *s, unsigned short id, const char *topic, const void *payload, size_t len, int retain);

/* Handles what arrives, for up to `wait_ms`, and pings when it is time. Returns
 * early once something arrived or `wake_fd` can be read. An error means the
 * connection is gone: close the session and open another. */
kaps_net_error kaps_mqtt_poll(kaps_mqtt_session *s, int wake_fd, int wait_ms);

/* `politely` says goodbye first, so the broker doesn't publish the will. */
void kaps_mqtt_close(kaps_mqtt_session *s, int politely);

#endif
