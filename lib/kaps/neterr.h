/* The ways a network request can fail, each with a stable code for logs and
 * tests and a sentence for people. */
#ifndef KAPS_NETERR_H
#define KAPS_NETERR_H

typedef enum {
  KAPS_NET_OK,
  KAPS_NET_BAD_URL,
  KAPS_NET_DNS,
  KAPS_NET_CONNECT,
  KAPS_NET_TIMEOUT,
  KAPS_NET_TLS_VERSION,
  KAPS_NET_HANDSHAKE,
  KAPS_NET_CERT_UNTRUSTED,
  KAPS_NET_CERT_HOSTNAME,
  KAPS_NET_CERT_EXPIRED,
  KAPS_NET_CLOCK,
  KAPS_NET_CLIENT_CERT_REQUIRED,
  KAPS_NET_CLIENT_CERT_FILES,
  KAPS_NET_CA_FILE,
  KAPS_NET_IO,
  KAPS_NET_BAD_REPLY,
  KAPS_NET_TOO_LARGE,
  KAPS_NET_NO_MEMORY,
  KAPS_NET_ERROR_COUNT
} kaps_net_error;

/* "cert-untrusted", "timeout", ... */
const char *kaps_net_error_code(kaps_net_error error);
/* "The server's certificate isn't trusted." */
const char *kaps_net_error_text(kaps_net_error error);

#endif
