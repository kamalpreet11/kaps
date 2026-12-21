#include "neterr.h"

static const struct {
  const char *code;
  const char *text;
} errors[KAPS_NET_ERROR_COUNT] = {
    [KAPS_NET_OK] = {"ok", "Connected."},
    [KAPS_NET_BAD_URL] = {"bad-url", "The address isn't a valid https:// URL."},
    [KAPS_NET_DNS] = {"dns", "The server's name couldn't be looked up. Check Wi-Fi."},
    [KAPS_NET_CONNECT] = {"connect", "The server couldn't be reached."},
    [KAPS_NET_TIMEOUT] = {"timeout", "The server took too long to answer."},
    [KAPS_NET_TLS_VERSION] = {"tls-version", "The server and Kaps have no TLS version in common."},
    [KAPS_NET_HANDSHAKE] = {"handshake", "The secure connection couldn't be set up."},
    [KAPS_NET_CERT_UNTRUSTED] = {"cert-untrusted", "The server's certificate isn't trusted."},
    [KAPS_NET_CERT_HOSTNAME] = {"cert-hostname", "The server's certificate is for a different name."},
    [KAPS_NET_CERT_EXPIRED] = {"cert-expired", "The server's certificate has expired or isn't valid yet."},
    [KAPS_NET_CLOCK] = {"clock", "The iPod's clock is wrong, so certificates can't be checked. Set the date and time."},
    [KAPS_NET_CLIENT_CERT_REQUIRED] = {"client-cert-required", "The server wants a client certificate, and none was set."},
    [KAPS_NET_CLIENT_CERT_FILES] = {"client-cert-files", "The client certificate or its key is missing or unreadable."},
    [KAPS_NET_CA_FILE] = {"ca-file", "The list of trusted certificates is missing from Kaps."},
    [KAPS_NET_IO] = {"io", "The connection broke."},
    [KAPS_NET_BAD_REPLY] = {"bad-reply", "The server's reply couldn't be read."},
    [KAPS_NET_TOO_LARGE] = {"too-large", "The server's reply was too large."},
    [KAPS_NET_NO_MEMORY] = {"no-memory", "Kaps ran out of memory."},
};

const char *kaps_net_error_code(kaps_net_error e) {
  return (unsigned)e < KAPS_NET_ERROR_COUNT && errors[e].code ? errors[e].code : "unknown";
}

const char *kaps_net_error_text(kaps_net_error e) {
  return (unsigned)e < KAPS_NET_ERROR_COUNT && errors[e].text ? errors[e].text : "Something went wrong.";
}
