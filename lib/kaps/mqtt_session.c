#include "mqtt_session.h"

#include <psa/crypto.h>
#include <stdlib.h>
#include <string.h>

#include "https.h"
#include "websocket.h"

struct kaps_mqtt_session {
  kaps_tls *tls;
  kaps_mqtt_heard heard;
  void *context;
  kaps_buf raw;    /* bytes from the server not yet read as frames */
  kaps_buf stream; /* MQTT bytes out of the frames: packets may span them */
  int connack;     /* -1 until it comes */
  int suback;
  long long keep_alive_ms;
  long long sent_at, heard_at;
};

static void drop_front(kaps_buf *buf, size_t n) {
  if (n == 0) return;
  memmove(buf->data, buf->data + n, buf->len - n);
  buf->len -= n;
}

static kaps_net_error send_frame(kaps_mqtt_session *s, kaps_ws_opcode opcode, const void *data, size_t len) {
  unsigned char mask[4];
  if (psa_generate_random(mask, sizeof mask) != PSA_SUCCESS) return KAPS_NET_IO;
  kaps_buf frame;
  kaps_buf_init(&frame);
  kaps_net_error error = kaps_ws_write(&frame, opcode, data, len, mask) == 0 ? kaps_tls_write_all(s->tls, frame.data, frame.len) : KAPS_NET_NO_MEMORY;
  kaps_buf_free(&frame);
  s->sent_at = kaps_monotonic_ms();
  return error;
}

/* Sends the packet in `packet` and frees it. */
static kaps_net_error send_packet(kaps_mqtt_session *s, kaps_buf *packet, int written) {
  kaps_net_error error = written == 0 ? send_frame(s, KAPS_WS_BINARY, packet->data, packet->len) : KAPS_NET_NO_MEMORY;
  kaps_buf_free(packet);
  return error;
}

static kaps_net_error handle_packets(kaps_mqtt_session *s) {
  size_t used = 0;
  kaps_net_error error = KAPS_NET_OK;
  while (error == KAPS_NET_OK) {
    kaps_mqtt_packet packet;
    long n = kaps_mqtt_read(s->stream.data + used, s->stream.len - used, &packet);
    if (n < 0) return KAPS_NET_BAD_REPLY;
    if (n == 0) break;
    used += (size_t)n;
    if (packet.type == KAPS_MQTT_CONNACK) s->connack = packet.code;
    if (packet.type == KAPS_MQTT_SUBACK) s->suback = packet.code;
    if (packet.type == KAPS_MQTT_PUBLISH && packet.id) {
      kaps_buf ack;
      kaps_buf_init(&ack);
      error = send_packet(s, &ack, kaps_mqtt_puback(&ack, packet.id));
    }
    if (packet.type == KAPS_MQTT_PUBLISH || packet.type == KAPS_MQTT_PUBACK) s->heard(s->context, &packet);
  }
  drop_front(&s->stream, used);
  return error;
}

static kaps_net_error handle_frames(kaps_mqtt_session *s) {
  size_t used = 0;
  kaps_net_error error = KAPS_NET_OK;
  while (error == KAPS_NET_OK) {
    kaps_ws_frame frame;
    long n = kaps_ws_read(s->raw.data + used, s->raw.len - used, KAPS_MQTT_MAX_PACKET + 8, &frame);
    if (n < 0) return KAPS_NET_BAD_REPLY;
    if (n == 0) break;
    used += (size_t)n;
    switch (frame.opcode) {
      case KAPS_WS_BINARY:
      case KAPS_WS_CONTINUE:
        if (kaps_buf_append(&s->stream, frame.data, frame.len) != 0) error = KAPS_NET_NO_MEMORY;
        else error = handle_packets(s);
        break;
      case KAPS_WS_PING: error = send_frame(s, KAPS_WS_PONG, frame.data, frame.len); break;
      case KAPS_WS_PONG: break;
      default: error = KAPS_NET_IO; break; /* a close, or text */
    }
  }
  drop_front(&s->raw, used);
  return error;
}

/* Takes what the connection has. `raw` grows by at most one read. */
static kaps_net_error receive(kaps_mqtt_session *s) {
  char chunk[4096];
  kaps_net_error error = KAPS_NET_OK;
  long n = kaps_tls_read(s->tls, chunk, sizeof chunk, &error);
  if (n < 0) return error;
  if (n == 0) return KAPS_NET_IO;
  s->heard_at = kaps_monotonic_ms();
  return kaps_buf_append(&s->raw, chunk, (size_t)n) == 0 ? KAPS_NET_OK : KAPS_NET_NO_MEMORY;
}

static kaps_net_error upgrade(kaps_mqtt_session *s, const kaps_url *url) {
  unsigned char random[16];
  char key[KAPS_WS_KEY_SIZE];
  if (psa_generate_random(random, sizeof random) != PSA_SUCCESS) return KAPS_NET_IO;
  kaps_ws_make_key(random, key);
  kaps_buf request;
  kaps_buf_init(&request);
  kaps_net_error error = kaps_ws_request(&request, url, key) == 0 ? kaps_tls_write_all(s->tls, request.data, request.len) : KAPS_NET_NO_MEMORY;
  kaps_buf_free(&request);
  while (error == KAPS_NET_OK) {
    long n = kaps_ws_read_answer(kaps_buf_cstr(&s->raw), s->raw.len, key);
    if (n < 0) return KAPS_NET_BAD_REPLY;
    if (n > 0) {
      drop_front(&s->raw, (size_t)n);
      return KAPS_NET_OK;
    }
    error = receive(s);
  }
  return error;
}

/* Waits for `*answer` to be set, within the connection's time limit. */
static kaps_net_error wait_for(kaps_mqtt_session *s, const int *answer, int timeout_ms) {
  long long end = kaps_monotonic_ms() + timeout_ms;
  kaps_net_error error = handle_frames(s); /* it may have come with the upgrade */
  while (error == KAPS_NET_OK && *answer < 0) {
    long long left = end - kaps_monotonic_ms();
    if (left <= 0) return KAPS_NET_TIMEOUT;
    error = kaps_mqtt_poll(s, -1, (int)left);
  }
  return error;
}

kaps_mqtt_session *kaps_mqtt_open(const kaps_mqtt_options *options, kaps_mqtt_heard heard, void *context, kaps_net_error *error,
                                  int *refused) {
  *refused = 0;
  int timeout = options->tls.timeout_ms > 0 ? options->tls.timeout_ms : 15000;
  kaps_url url;
  if (kaps_url_parse(options->url, &url) != 0) {
    *error = KAPS_NET_BAD_URL;
    return NULL;
  }
  kaps_mqtt_session *s = calloc(1, sizeof *s);
  if (s == NULL) {
    *error = KAPS_NET_NO_MEMORY;
    return NULL;
  }
  s->heard = heard;
  s->context = context;
  s->connack = s->suback = -1;
  s->keep_alive_ms = options->login.keep_alive * 1000LL;
  s->sent_at = s->heard_at = kaps_monotonic_ms();
  kaps_buf_init(&s->raw);
  kaps_buf_init(&s->stream);

  *error = kaps_tls_connect(url.host, url.port, &options->tls, &s->tls);
  if (*error == KAPS_NET_OK) *error = upgrade(s, &url);
  if (*error == KAPS_NET_OK) {
    kaps_buf packet;
    kaps_buf_init(&packet);
    *error = send_packet(s, &packet, kaps_mqtt_connect(&packet, &options->login));
  }
  if (*error == KAPS_NET_OK) {
    *error = wait_for(s, &s->connack, timeout);
    if (s->connack > 0) { /* the broker may hang up right after */
      *refused = s->connack;
      *error = KAPS_NET_BAD_REPLY;
    }
  }
  if (*error == KAPS_NET_OK && options->topic_count > 0) {
    kaps_buf packet;
    kaps_buf_init(&packet);
    *error = send_packet(s, &packet, kaps_mqtt_subscribe(&packet, 1, options->topics, options->topic_count));
    if (*error == KAPS_NET_OK) *error = wait_for(s, &s->suback, timeout);
    if (*error == KAPS_NET_OK && s->suback == 0) *error = KAPS_NET_BAD_REPLY;
  }
  if (*error == KAPS_NET_OK) return s;
  kaps_mqtt_close(s, 0);
  return NULL;
}

kaps_net_error kaps_mqtt_send(kaps_mqtt_session *s, unsigned short id, const char *topic, const void *payload, size_t len, int retain) {
  kaps_buf packet;
  kaps_buf_init(&packet);
  return send_packet(s, &packet, kaps_mqtt_publish(&packet, id, topic, payload, len, retain));
}

kaps_net_error kaps_mqtt_poll(kaps_mqtt_session *s, int wake_fd, int wait_ms) {
  long long end = kaps_monotonic_ms() + wait_ms;
  for (;;) {
    long long now = kaps_monotonic_ms(), wait = end - now;
    if (s->keep_alive_ms > 0) {
      /* Two thirds of the keep-alive without sending: ping. One and a half
       * without hearing anything: the connection is dead. */
      if (now - s->heard_at > s->keep_alive_ms * 3 / 2) return KAPS_NET_TIMEOUT;
      long long ping_in = s->sent_at + s->keep_alive_ms * 2 / 3 - now;
      if (ping_in <= 0) {
        kaps_buf packet;
        kaps_buf_init(&packet);
        kaps_net_error error = send_packet(s, &packet, kaps_mqtt_ping(&packet));
        if (error != KAPS_NET_OK) return error;
        continue;
      }
      if (ping_in < wait) wait = ping_in;
    }
    switch (kaps_tls_wait(s->tls, wake_fd, wait > 0 ? (int)wait : 0)) {
      case KAPS_TLS_WOKEN: return KAPS_NET_OK;
      case KAPS_TLS_READABLE: {
        kaps_net_error error = receive(s);
        return error == KAPS_NET_OK ? handle_frames(s) : error;
      }
      case KAPS_TLS_NOTHING:
        if (kaps_monotonic_ms() >= end) return KAPS_NET_OK;
        break;
    }
  }
}

void kaps_mqtt_close(kaps_mqtt_session *s, int politely) {
  if (s == NULL) return;
  if (politely && s->tls) {
    kaps_buf packet;
    kaps_buf_init(&packet);
    if (send_packet(s, &packet, kaps_mqtt_disconnect(&packet)) == KAPS_NET_OK) send_frame(s, KAPS_WS_CLOSE, "\x03\xe8", 2);
  }
  kaps_tls_close(s->tls);
  kaps_buf_free(&s->raw);
  kaps_buf_free(&s->stream);
  free(s);
}
