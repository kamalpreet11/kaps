/* kaps-mqtt: one broker connection from the command line, for mqtt.test.mjs.
 *
 *   kaps-mqtt CA USER PASSWORD KEEPALIVE URL
 *
 * It subscribes to in/#, with a will of "gone" on out/will. Each line on stdin
 * is "topic payload" to publish; the end of stdin closes the connection. Prints
 * a line for everything that happens. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "mqtt_session.h"

static void heard(void *context, const kaps_mqtt_packet *p) {
  (void)context;
  if (p->type == KAPS_MQTT_PUBACK) printf("confirmed %u\n", p->id);
  else if (p->payload_len > 100) printf("heard %s %zu bytes\n", p->topic, p->payload_len);
  else printf("heard %s %.*s%s\n", p->topic, (int)p->payload_len, p->payload, p->retained ? " (retained)" : "");
}

int main(int argc, char **argv) {
  if (argc != 6) return 2;
  setvbuf(stdout, NULL, _IOLBF, 0);
  const char *topics[] = {"in/#"};
  kaps_mqtt_options o;
  memset(&o, 0, sizeof o);
  o.url = argv[5];
  o.tls.ca_file = argv[1];
  o.tls.timeout_ms = 3000;
  o.login = (kaps_mqtt_login){"test", argv[2], argv[3], (unsigned short)atoi(argv[4]), "out/will", "gone"};
  o.topics = topics;
  o.topic_count = 1;
  kaps_net_error error;
  int refused;
  kaps_mqtt_session *s = kaps_mqtt_open(&o, heard, NULL, &error, &refused);
  if (s == NULL) {
    printf("failed %s %d\n", kaps_net_error_code(error), refused);
    return 1;
  }
  printf("open\n");
  unsigned short id = 10;
  char line[512];
  size_t len = 0;
  while ((error = kaps_mqtt_poll(s, STDIN_FILENO, 100)) == KAPS_NET_OK) {
    fd_set set;
    FD_ZERO(&set);
    FD_SET(STDIN_FILENO, &set);
    struct timeval now = {0, 0};
    if (select(STDIN_FILENO + 1, &set, NULL, NULL, &now) <= 0) continue;
    long n = read(STDIN_FILENO, line + len, sizeof line - 1 - len);
    if (n <= 0) {
      kaps_mqtt_close(s, 1);
      printf("closed\n");
      return 0;
    }
    len += (size_t)n;
    line[len] = '\0';
    for (char *nl; (nl = strchr(line, '\n')) != NULL;) {
      *nl = '\0';
      char *space = strchr(line, ' ');
      if (space) {
        *space = '\0';
        kaps_mqtt_send(s, id++, line, space + 1, strlen(space + 1), 1);
      }
      len -= (size_t)(nl + 1 - line);
      memmove(line, nl + 1, len + 1);
    }
  }
  printf("lost %s\n", kaps_net_error_code(error));
  kaps_mqtt_close(s, 0);
  return 1;
}
