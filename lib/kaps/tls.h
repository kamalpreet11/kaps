/* TLS 1.2 and 1.3 client connections over Mbed TLS (docs/adr/0007-modern-tls-with-mbed-tls.md). */
#ifndef KAPS_TLS_H
#define KAPS_TLS_H

#include <stddef.h>
#include <stdint.h>
#include <time.h>

#include "neterr.h"

typedef struct {
  const char *ca_file;   /* PEM bundle of trusted roots; required */
  const char *cert_file; /* client certificate, or NULL */
  const char *key_file;  /* its private key, or NULL */
  int timeout_ms;        /* for connecting and for each read; 0 means 15 seconds */
} kaps_tls_options;

typedef struct kaps_tls kaps_tls;

/* Connects, sends SNI, and completes a verified handshake. */
kaps_net_error kaps_tls_connect(const char *host, unsigned short port, const kaps_tls_options *options, kaps_tls **out);
kaps_net_error kaps_tls_write_all(kaps_tls *tls, const void *data, size_t len);
/* Bytes read (> 0), 0 when the server closed the connection, or -1 with `error` set. */
long kaps_tls_read(kaps_tls *tls, void *buf, size_t size, kaps_net_error *error);
/* Waits until there is something to read, `wake_fd` (-1 for none) can be read,
 * or `wait_ms` passes. For connections that stay open. */
typedef enum { KAPS_TLS_NOTHING, KAPS_TLS_READABLE, KAPS_TLS_WOKEN } kaps_tls_event;
kaps_tls_event kaps_tls_wait(kaps_tls *tls, int wake_fd, int wait_ms);
const char *kaps_tls_version(const kaps_tls *tls); /* "TLSv1.3" */
const char *kaps_tls_cipher(const kaps_tls *tls);
void kaps_tls_close(kaps_tls *tls);

/* The rules behind the error a failed handshake reports. */

/* Before this time (2026-12-01 UTC) the iPod's clock can't be right. */
#define KAPS_TLS_EARLIEST_SANE_TIME ((time_t)1796083200)

/* From Mbed TLS's certificate verification flags, and the time on the iPod. */
kaps_net_error kaps_tls_verify_error(uint32_t flags, time_t now);
/* From a fatal alert the server sent during the handshake (RFC 8446 numbers). */
kaps_net_error kaps_tls_alert_error(int alert, int sent_client_cert);
/* Whether a CA bundle dated `bundle_date` is more than a year old at `now`. */
int kaps_tls_ca_bundle_stale(time_t bundle_date, time_t now);

/* Connecting tries IPv4 addresses before IPv6 ones (order kept within each),
 * since on a network without IPv6 an IPv6 attempt only ends at its timeout. */
struct addrinfo;
void kaps_tls_prefer_ipv4(struct addrinfo **list);

/* The time one connect attempt gets: at most 3 s while other addresses are
 * left to try, the whole timeout for the last. */
#define KAPS_TLS_ATTEMPT_MS 3000
int kaps_tls_attempt_timeout(int timeout_ms, int addresses_left);

#endif
