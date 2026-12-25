---
# The code this design describes. When it changes, gourd verify asks for this page too.
covers:
  - lib/kaps/buf.*
  - lib/kaps/url.*
  - lib/kaps/http.*
  - lib/kaps/tls.*
  - lib/kaps/https.*
  - lib/kaps/neterr.*
  - lib/kaps/json.*
  - app/KapsHTTPS.*
  - lib/mbedtls-config/**
  - tools/kaps-fetch/**
---

# Network and TLS

Every server Kaps talks to needs TLS 1.2 or newer, and the platform's MQTT host also wants a client certificate from the platform's CA. iOS 4.2.1 and the iPod's OpenSSL 0.9.8 stop at TLS 1.0, so Kaps carries its own HTTPS stack in C, built on Mbed TLS. The same code runs on the iPod and in the Mac tests.

```mermaid
flowchart TB
  OBJC["KapsHTTPS (app/), on the dev.kaps.network queue"] --> HTTPS[https.c: one request]
  FETCH["kaps-fetch (tools/)"] --> HTTPS
  HTTPS --> URL[url.c]
  HTTPS --> HTTP[http.c: request text, reply parser]
  HTTPS --> TLS[tls.c: connect, verify, client certificate]
  TLS --> MBED[Mbed TLS 4.1.2 with TF-PSA-Crypto]
  TLS --> CA[cacert.pem in Kaps.app]
```

## Pieces

| Piece | Responsibility | Code |
| --- | --- | --- |
| One request | Parses the URL, connects, sends the request, reads the reply, and returns the status, TLS version, cipher, time taken, content type and body, or an error | `lib/kaps/https.c` |
| TLS | Connects with a time limit, verifies the server, presents a client certificate | `lib/kaps/tls.c` |
| HTTP | Writes HTTP/1.1 requests and parses replies | `lib/kaps/http.c`, `lib/kaps/url.c`, `lib/kaps/buf.c` |
| Errors | One code and one plain sentence per failure | `lib/kaps/neterr.c` |
| JSON | The reader and writer the services and `kaps-fetch` use | `lib/kaps/json.c` |
| Objective-C wrapper | Runs requests one at a time on the `dev.kaps.network` GCD queue and hands each result back on the main thread, so swipes and the clock never wait on the network. `+fetchAlongside:` runs a request beside that queue instead, for the chat, whose answers can take two minutes | `app/KapsHTTPS.m` |
| Mbed TLS config | Kaps's changes to Mbed TLS's configuration | `lib/mbedtls-config/` |
| `kaps-fetch` | One request from the command line, printed as JSON; built for the iPod and the Mac | `tools/kaps-fetch/kaps-fetch.c` |

How the parts behave:

- **Connecting.** `tls.c` tries IPv4 addresses before IPv6 ones and gives each attempt at most 3 seconds while another address is left. The iPod has no IPv6 route, so without this a host with an IPv6 address would take about 16 seconds while the iPod waits out the timeout. The whole connection has a limit of 15 seconds unless the caller sets one; the app's services use 20, and the chat 120.
- **Verifying.** It sends SNI, allows only TLS 1.2 and 1.3, and always verifies the server's certificate against the Mozilla CA bundle shipped in the app. The parsed bundle is kept for the life of the process, behind a lock, since a chat request and another can need it at once. A client certificate and key are presented when the caller gives them.
- **Errors.** A failed request reports one of the codes in `neterr.c`. A certificate that looks expired or not yet valid while the iPod's clock reads before December 2026 is reported as `clock`, a wrong clock. A server that asks for a client certificate and gets none is reported as `client-cert-required`, even when it resets the connection before its alert arrives: for TLS 1.2, `tls.c` watches the server's unencrypted handshake records for a CertificateRequest.
- **HTTP.** `http.c` writes HTTP/1.1 requests with `Connection: close` and `User-Agent: Kaps/<version>`, and reads replies with `Content-Length`, chunked or close-delimited bodies, up to 1 MB by default.
- **Staying connected.** `kaps_tls_wait` waits until a connection has something to read, another file descriptor can be read, or the time is up. It looks at what Mbed TLS has already taken off the socket first. The MQTT session ([Summon](summon.md)) uses it; HTTPS requests don't.
- **Mbed TLS** is built with a client-only configuration, threading on, and Kaps's own `mbedtls_ms_time`, since iOS 4 has no `clock_gettime`. armv6 has no divide instruction, so the app links `libgcc_s.1` from the iPod's shared cache for `__udivsi3` and the rest.

Measured on the iPod over Wi-Fi, a fresh connection and request take 1.3 to 1.9 seconds, loading the CA bundle included. Open-Meteo, the n8n hooks host and the MQTT host all negotiate TLS 1.3.

## Data

The CA bundle is `cacert.pem` inside `Kaps.app`, copied in by the build from the pinned bundle in `tools/vendor/`. At launch the app logs a line if the bundle is missing, and another if it's over a year old (`kaps_tls_ca_bundle_stale`), which means it's time to move `CA_BUNDLE_DATE` in the `Makefile`. Nothing else is stored.

`kaps-fetch` takes `--ca FILE`, `--cert FILE --key FILE`, `--timeout MS`, `--method`, `--body` and up to 16 `--header 'Name: value'` options, then a URL. Its CA bundle defaults to `/var/kaps/Kaps.app/cacert.pem`. It prints one JSON object with `error`, `message`, `status`, `tls`, `cipher`, `ms`, `contentType` and `body`, and exits with 0 when the request worked, 1 when it failed, and 2 on bad usage. [Connecting Kaps to the platform](../wiki/connecting-to-the-platform.md) lists every error code and what to do about it.

## Decisions

- [ADR 0007](../adr/0007-modern-tls-with-mbed-tls.md): modern TLS with Mbed TLS.
