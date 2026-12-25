#include "tls.h"

#include <errno.h>
#include <stdio.h>
#include <fcntl.h>
#include <netdb.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <mbedtls/net_sockets.h>
#include <mbedtls/pk.h>
#include <mbedtls/platform_time.h>
#include <mbedtls/ssl.h>
#include <mbedtls/x509_crt.h>
#include <psa/crypto.h>

#include "https.h"

#define DEFAULT_TIMEOUT_MS 15000

/* Watches the server's records until encryption starts, to see whether it sent
 * a TLS 1.2 CertificateRequest. A server that rejects a missing client
 * certificate can reset the connection before its alert reaches us; this is
 * how we can still name the cause. */
typedef struct {
  int stopped;
  unsigned char record[5];
  int record_got;
  size_t record_left;
  unsigned char record_type;
  unsigned char message[4];
  int message_got;
  size_t message_left;
  int saw_cert_request;
} record_watch;

static void watch_bytes(record_watch *w, const unsigned char *p, size_t n) {
  while (n > 0 && !w->stopped) {
    if (w->record_left == 0) {
      w->record[w->record_got++] = *p++;
      n--;
      if (w->record_got == 5) {
        w->record_got = 0;
        w->record_type = w->record[0];
        w->record_left = ((size_t)w->record[3] << 8) | w->record[4];
        /* change_cipher_spec or application_data: what follows is encrypted. */
        if (w->record_type == 20 || w->record_type == 23) w->stopped = 1;
      }
      continue;
    }
    size_t take = n < w->record_left ? n : w->record_left;
    if (w->record_type == 22) {
      for (size_t i = 0; i < take; i++) {
        if (w->message_left > 0) {
          w->message_left--;
          continue;
        }
        w->message[w->message_got++] = p[i];
        if (w->message_got == 4) {
          w->message_got = 0;
          if (w->message[0] == MBEDTLS_SSL_HS_CERTIFICATE_REQUEST) w->saw_cert_request = 1;
          w->message_left = ((size_t)w->message[1] << 16) | ((size_t)w->message[2] << 8) | w->message[3];
        }
      }
    }
    w->record_left -= take;
    p += take;
    n -= take;
  }
}

struct kaps_tls {
  mbedtls_net_context net;
  mbedtls_ssl_context ssl;
  mbedtls_ssl_config conf;
  mbedtls_x509_crt own_cert;
  mbedtls_pk_context own_key;
  int sent_client_cert;
  record_watch watch;
};

static int watched_recv(void *ctx, unsigned char *buf, size_t len, uint32_t timeout) {
  kaps_tls *tls = ctx;
  int ret = mbedtls_net_recv_timeout(&tls->net, buf, len, timeout);
  if (ret > 0) watch_bytes(&tls->watch, buf, (size_t)ret);
  return ret;
}

static int watched_send(void *ctx, const unsigned char *buf, size_t len) {
  return mbedtls_net_send(&((kaps_tls *)ctx)->net, buf, len);
}

/* iOS 4 has no clock_gettime (MBEDTLS_PLATFORM_MS_TIME_ALT). */
mbedtls_ms_time_t mbedtls_ms_time(void) { return (mbedtls_ms_time_t)kaps_monotonic_ms(); }

/* --- Rules ------------------------------------------------------------- */

kaps_net_error kaps_tls_verify_error(uint32_t flags, time_t now) {
  int dated = (flags & (MBEDTLS_X509_BADCERT_EXPIRED | MBEDTLS_X509_BADCERT_FUTURE)) != 0;
  if (dated && now < KAPS_TLS_EARLIEST_SANE_TIME) return KAPS_NET_CLOCK;
  if (flags & MBEDTLS_X509_BADCERT_CN_MISMATCH) return KAPS_NET_CERT_HOSTNAME;
  if (flags & MBEDTLS_X509_BADCERT_NOT_TRUSTED) return KAPS_NET_CERT_UNTRUSTED;
  if (dated) return KAPS_NET_CERT_EXPIRED;
  return KAPS_NET_CERT_UNTRUSTED;
}

kaps_net_error kaps_tls_alert_error(int alert, int sent_client_cert) {
  if (alert == MBEDTLS_SSL_ALERT_MSG_PROTOCOL_VERSION) return KAPS_NET_TLS_VERSION;
  if (!sent_client_cert && (alert == MBEDTLS_SSL_ALERT_MSG_CERT_REQUIRED || alert == MBEDTLS_SSL_ALERT_MSG_HANDSHAKE_FAILURE ||
                            alert == MBEDTLS_SSL_ALERT_MSG_BAD_CERT)) {
    return KAPS_NET_CLIENT_CERT_REQUIRED;
  }
  return KAPS_NET_HANDSHAKE;
}

int kaps_tls_ca_bundle_stale(time_t bundle_date, time_t now) { return now - bundle_date > 365 * 86400; }

/* --- Shared state ------------------------------------------------------ */

static pthread_once_t psa_once = PTHREAD_ONCE_INIT;
static int psa_status;
static void psa_init(void) { psa_status = psa_crypto_init(); }

/* Parsed CA bundles, kept for the life of the process: parsing the full
 * bundle is slow on the iPod, and certificates are only read once loaded. */
typedef struct ca_entry {
  struct ca_entry *next;
  char *path;
  mbedtls_x509_crt chain;
} ca_entry;
static ca_entry *ca_list;
static pthread_mutex_t ca_lock = PTHREAD_MUTEX_INITIALIZER;

static mbedtls_x509_crt *ca_chain(const char *path) {
  pthread_mutex_lock(&ca_lock);
  ca_entry *e;
  for (e = ca_list; e; e = e->next) {
    if (strcmp(e->path, path) == 0) break;
  }
  if (e == NULL) {
    e = calloc(1, sizeof *e);
    if (e) {
      mbedtls_x509_crt_init(&e->chain);
      /* A positive result counts certificates that didn't parse; the rest loaded. */
      int ret = mbedtls_x509_crt_parse_file(&e->chain, path);
      if (ret < 0 || e->chain.version == 0 || (e->path = strdup(path)) == NULL) {
        mbedtls_x509_crt_free(&e->chain);
        free(e);
        e = NULL;
      } else {
        e->next = ca_list;
        ca_list = e;
      }
    }
  }
  pthread_mutex_unlock(&ca_lock);
  return e ? &e->chain : NULL;
}

/* --- Connecting -------------------------------------------------------- */

void kaps_tls_prefer_ipv4(struct addrinfo **list) {
  struct addrinfo *v4 = NULL, **v4_tail = &v4, *other = NULL, **other_tail = &other;
  for (struct addrinfo *a = *list, *next; a; a = next) {
    next = a->ai_next;
    a->ai_next = NULL;
    if (a->ai_family == AF_INET) {
      *v4_tail = a;
      v4_tail = &a->ai_next;
    } else {
      *other_tail = a;
      other_tail = &a->ai_next;
    }
  }
  *v4_tail = other;
  *list = v4;
}

int kaps_tls_attempt_timeout(int timeout_ms, int addresses_left) {
  return addresses_left > 0 && timeout_ms > KAPS_TLS_ATTEMPT_MS ? KAPS_TLS_ATTEMPT_MS : timeout_ms;
}

static kaps_net_error tcp_connect(const char *host, unsigned short port, int timeout_ms, int *out_fd) {
  char service[8];
  snprintf(service, sizeof service, "%u", port);
  struct addrinfo hints, *list = NULL;
  memset(&hints, 0, sizeof hints);
  hints.ai_family = AF_UNSPEC;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_protocol = IPPROTO_TCP;
  if (getaddrinfo(host, service, &hints, &list) != 0 || list == NULL) return KAPS_NET_DNS;
  /* freeaddrinfo walks ai_next, so the reordered list is freed from its new head. */
  kaps_tls_prefer_ipv4(&list);

  kaps_net_error error = KAPS_NET_CONNECT;
  for (struct addrinfo *a = list; a; a = a->ai_next) {
    int fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
    if (fd < 0) continue;
    int one = 1;
#ifdef SO_NOSIGPIPE
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
    (void)one;
    int flags = fcntl(fd, F_GETFL, 0);
    fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    int ret = connect(fd, a->ai_addr, a->ai_addrlen);
    if (ret != 0 && errno == EINPROGRESS) {
      fd_set w;
      FD_ZERO(&w);
      FD_SET(fd, &w);
      int wait_ms = kaps_tls_attempt_timeout(timeout_ms, a->ai_next != NULL);
      struct timeval tv = {wait_ms / 1000, (wait_ms % 1000) * 1000};
      ret = select(fd + 1, NULL, &w, NULL, &tv);
      if (ret == 0) {
        error = KAPS_NET_TIMEOUT;
        ret = -1;
      } else if (ret > 0) {
        int so_error = 0;
        socklen_t len = sizeof so_error;
        getsockopt(fd, SOL_SOCKET, SO_ERROR, &so_error, &len);
        ret = so_error == 0 ? 0 : -1;
      }
    }
    if (ret == 0) {
      fcntl(fd, F_SETFL, flags);
      struct timeval send_tv = {timeout_ms / 1000, (timeout_ms % 1000) * 1000};
      setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &send_tv, sizeof send_tv);
      *out_fd = fd;
      freeaddrinfo(list);
      return KAPS_NET_OK;
    }
    close(fd);
  }
  freeaddrinfo(list);
  return error;
}

/* Turns an Mbed TLS error from the handshake or a read into ours. */
static kaps_net_error map_error(kaps_tls *tls, int ret) {
  switch (ret) {
    case MBEDTLS_ERR_X509_CERT_VERIFY_FAILED:
      return kaps_tls_verify_error(mbedtls_ssl_get_verify_result(&tls->ssl), time(NULL));
    case MBEDTLS_ERR_SSL_FATAL_ALERT_MESSAGE:
      return kaps_tls_alert_error(mbedtls_ssl_get_fatal_alert(&tls->ssl), tls->sent_client_cert);
    case MBEDTLS_ERR_SSL_BAD_PROTOCOL_VERSION:
      return KAPS_NET_TLS_VERSION;
    case MBEDTLS_ERR_SSL_TIMEOUT:
      return KAPS_NET_TIMEOUT;
    case MBEDTLS_ERR_NET_CONN_RESET:
    case MBEDTLS_ERR_NET_RECV_FAILED:
    case MBEDTLS_ERR_NET_SEND_FAILED:
      if (!tls->sent_client_cert && tls->watch.saw_cert_request && !mbedtls_ssl_is_handshake_over(&tls->ssl)) {
        return KAPS_NET_CLIENT_CERT_REQUIRED;
      }
      return KAPS_NET_IO;
    case PSA_ERROR_INSUFFICIENT_MEMORY:
      return KAPS_NET_NO_MEMORY;
  }
  return KAPS_NET_HANDSHAKE;
}

kaps_net_error kaps_tls_connect(const char *host, unsigned short port, const kaps_tls_options *options, kaps_tls **out) {
  *out = NULL;
  int timeout = options->timeout_ms > 0 ? options->timeout_ms : DEFAULT_TIMEOUT_MS;
  pthread_once(&psa_once, psa_init);
  if (psa_status != PSA_SUCCESS) return KAPS_NET_HANDSHAKE;

  mbedtls_x509_crt *ca = options->ca_file ? ca_chain(options->ca_file) : NULL;
  if (ca == NULL) return KAPS_NET_CA_FILE;

  kaps_tls *tls = calloc(1, sizeof *tls);
  if (tls == NULL) return KAPS_NET_NO_MEMORY;
  mbedtls_net_init(&tls->net);
  mbedtls_ssl_init(&tls->ssl);
  mbedtls_ssl_config_init(&tls->conf);
  mbedtls_x509_crt_init(&tls->own_cert);
  mbedtls_pk_init(&tls->own_key);

  kaps_net_error error = KAPS_NET_OK;
  int has_cert = options->cert_file && options->cert_file[0];
  int has_key = options->key_file && options->key_file[0];
  if (has_cert || has_key) {
    if (!has_cert || !has_key || mbedtls_x509_crt_parse_file(&tls->own_cert, options->cert_file) != 0 ||
        mbedtls_pk_parse_keyfile(&tls->own_key, options->key_file, NULL) != 0) {
      error = KAPS_NET_CLIENT_CERT_FILES;
      goto fail;
    }
  }

  if (mbedtls_ssl_config_defaults(&tls->conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM,
                                  MBEDTLS_SSL_PRESET_DEFAULT) != 0) {
    error = KAPS_NET_HANDSHAKE;
    goto fail;
  }
  mbedtls_ssl_conf_min_tls_version(&tls->conf, MBEDTLS_SSL_VERSION_TLS1_2);
  mbedtls_ssl_conf_authmode(&tls->conf, MBEDTLS_SSL_VERIFY_REQUIRED);
  mbedtls_ssl_conf_ca_chain(&tls->conf, ca, NULL);
  mbedtls_ssl_conf_read_timeout(&tls->conf, (uint32_t)timeout);
  if (has_cert && mbedtls_ssl_conf_own_cert(&tls->conf, &tls->own_cert, &tls->own_key) != 0) {
    error = KAPS_NET_CLIENT_CERT_FILES;
    goto fail;
  }
  tls->sent_client_cert = has_cert;
  if (mbedtls_ssl_setup(&tls->ssl, &tls->conf) != 0 || mbedtls_ssl_set_hostname(&tls->ssl, host) != 0) {
    error = KAPS_NET_NO_MEMORY;
    goto fail;
  }

  error = tcp_connect(host, port, timeout, &tls->net.fd);
  if (error != KAPS_NET_OK) goto fail;
  mbedtls_ssl_set_bio(&tls->ssl, tls, watched_send, NULL, watched_recv);

  int ret;
  while ((ret = mbedtls_ssl_handshake(&tls->ssl)) != 0) {
    if (ret != MBEDTLS_ERR_SSL_WANT_READ && ret != MBEDTLS_ERR_SSL_WANT_WRITE) {
      error = map_error(tls, ret);
      goto fail;
    }
  }
  *out = tls;
  return KAPS_NET_OK;

fail:
  kaps_tls_close(tls);
  return error;
}

kaps_net_error kaps_tls_write_all(kaps_tls *tls, const void *data, size_t len) {
  const unsigned char *p = data;
  while (len > 0) {
    int ret = mbedtls_ssl_write(&tls->ssl, p, len);
    if (ret == MBEDTLS_ERR_SSL_WANT_READ || ret == MBEDTLS_ERR_SSL_WANT_WRITE) continue;
    if (ret < 0) return map_error(tls, ret) == KAPS_NET_HANDSHAKE ? KAPS_NET_IO : map_error(tls, ret);
    p += ret;
    len -= (size_t)ret;
  }
  return KAPS_NET_OK;
}

long kaps_tls_read(kaps_tls *tls, void *buf, size_t size, kaps_net_error *error) {
  for (;;) {
    int ret = mbedtls_ssl_read(&tls->ssl, buf, size);
    if (ret > 0) return ret;
    if (ret == 0 || ret == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) return 0;
    if (ret == MBEDTLS_ERR_SSL_WANT_READ || ret == MBEDTLS_ERR_SSL_WANT_WRITE ||
        ret == MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET) {
      continue;
    }
    *error = map_error(tls, ret);
    if (*error == KAPS_NET_HANDSHAKE && ret != MBEDTLS_ERR_SSL_FATAL_ALERT_MESSAGE) *error = KAPS_NET_IO;
    return -1;
  }
}

kaps_tls_event kaps_tls_wait(kaps_tls *tls, int wake_fd, int wait_ms) {
  /* Bytes Mbed TLS has already taken off the socket would never wake select. */
  if (mbedtls_ssl_get_bytes_avail(&tls->ssl) > 0 || mbedtls_ssl_check_pending(&tls->ssl)) return KAPS_TLS_READABLE;
  fd_set set;
  FD_ZERO(&set);
  FD_SET(tls->net.fd, &set);
  if (wake_fd >= 0) FD_SET(wake_fd, &set);
  struct timeval tv = {wait_ms / 1000, (wait_ms % 1000) * 1000};
  int top = wake_fd > tls->net.fd ? wake_fd : tls->net.fd;
  if (select(top + 1, &set, NULL, NULL, &tv) <= 0) return KAPS_TLS_NOTHING;
  return wake_fd >= 0 && FD_ISSET(wake_fd, &set) ? KAPS_TLS_WOKEN : KAPS_TLS_READABLE;
}

const char *kaps_tls_version(const kaps_tls *tls) { return mbedtls_ssl_get_version(&tls->ssl); }

const char *kaps_tls_cipher(const kaps_tls *tls) { return mbedtls_ssl_get_ciphersuite(&tls->ssl); }

void kaps_tls_close(kaps_tls *tls) {
  if (tls == NULL) return;
  if (tls->net.fd >= 0 && mbedtls_ssl_is_handshake_over(&tls->ssl)) mbedtls_ssl_close_notify(&tls->ssl);
  mbedtls_net_free(&tls->net);
  mbedtls_ssl_free(&tls->ssl);
  mbedtls_ssl_config_free(&tls->conf);
  mbedtls_x509_crt_free(&tls->own_cert);
  mbedtls_pk_free(&tls->own_key);
  free(tls);
}
