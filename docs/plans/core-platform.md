---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: feat/core-platform
docs: affected
tests: affected
---

# Core platform: modern TLS, HTTPS, JSON and core services

## Goal

Everything Kaps will talk to — Open-Meteo, n8n at `hooks.<domain>`, and the MQTT broker at `mqtt.<domain>`, which demands a client certificate — needs TLS 1.2 or newer. The iPod only has OpenSSL 0.9.8 (TLS 1.0), and both Open-Meteo and the platform refuse it (checked 2026-12-20). This plan builds the layer the whole iPod stack stands on: modern TLS with client certificates, an HTTPS client, JSON, a place for device secrets, and the core-services framework that weather, MQTT and n8n will plug into.

Steps marked *(owner)* need the owner's eyes or hands on the iPod.

## Design in brief

- **TLS:** Mbed TLS 4.1 LTS with TF-PSA-Crypto 1.1 (supported to March 2029), pinned and built from source for armv6 and for the Mac, like cctools-port ([ADR 0007](../adr/0007-modern-tls-with-mbed-tls.md)). TLS 1.2 and 1.3 only, server certificates always verified, SNI always sent, client certificates when a connection asks for one.
- **Trust:** the Mozilla CA bundle, pinned by checksum, ships in the app bundle. iOS 4's own roots are out of date and are not used.
- **HTTPS client** in `lib/kaps/`: URL parsing, HTTP/1.1 `GET` and `POST` with headers and a body, `Content-Length` and chunked replies, a time limit, and a clear error for each way it can fail (DNS, connect, handshake, certificate, clock, timeout, bad reply). It runs on a background thread; an Objective-C wrapper hands results back on the main thread.
- **JSON** in `lib/kaps/`: a parser (`NSJSONSerialization` arrived in iOS 5) and a small writer for request bodies.
- **Device secrets and config:** `/var/mobile/Library/Kaps/` on the iPod holds what must never be in the repo: the MQTT client certificate and key, passwords, webhook secrets and the platform's host names. The owner copies them over SSH; Kaps reads them, never writes them to logs.
- **Core services framework:** a registry of services, each started and stopped with the app (nothing runs while the iPod is locked), each with its own state folder for cached data, and a change notification that wallpapers and apps listen to. This plan ships the framework with no real service; weather is the first ([weather-service](weather-service.md), next plan).
- **Connection check:** System → Settings → Network runs an HTTPS request to each configured endpoint and shows, per endpoint, OK with the TLS version and time taken, or the error in plain words. This is how the owner sees the platform working on the iPod.

## Acceptance criteria

Tick each box once it is met. The plan can only be marked implemented when every box is ticked.

**TLS and HTTPS**
- [x] `make build` fetches Mbed TLS and TF-PSA-Crypto at pinned versions, checks them, and links them into Kaps for armv6; `make test` builds the same sources for the Mac.
- [x] A TLS connection refuses anything below TLS 1.2, refuses a certificate that doesn't chain to the bundled roots or doesn't match the host name, and sends SNI.
- [x] A connection configured with a client certificate and key presents it when the server asks, and one without them fails cleanly against a server that requires one.
- [x] When the iPod's clock is far off, a certificate failure says the clock is wrong rather than "bad certificate".
- [x] The HTTPS client reads `Content-Length` and chunked replies, gives up after its time limit, and reports each failure kind separately.
- [x] Network work never blocks the main thread: swipes and the clock keep working during a slow request *(owner)*.

**On the iPod**
- [x] Settings → Network shows OK with TLS 1.2 or 1.3 for `https://api.open-meteo.com` *(owner)*.
- [x] It shows OK for the n8n hooks host (any HTTP status counts, the handshake is the test) *(owner)*.
- [x] It shows OK for the MQTT host using the `kaps-ipod` client certificate from the platform CA, and an error naming the missing certificate when the files aren't there *(owner)*.
- [x] A handshake on the iPod takes under 3 seconds; the measured time is recorded in the architecture page *(owner)*.

**JSON, secrets and services**
- [x] The JSON parser reads every value type, nesting, escapes and `\u` sequences, and rejects truncated or malformed input without reading past the buffer; the writer escapes strings so the parser reads them back unchanged.
- [x] Kaps reads endpoints and secrets from `/var/mobile/Library/Kaps/`, keeps working when the folder or a file is missing, and never logs a secret's value.
- [x] Services register in one table, start when Kaps comes to the front, stop when it locks or leaves, and each has its own state folder.

**Docs and decisions**
- [x] ADR 0007 records Mbed TLS for TLS and the Mozilla bundle for trust, and the owner has accepted it.
- [x] The architecture overview describes the network stack, secrets, and the core-services framework; the wiki explains putting the certificate and config on the iPod and reading Settings → Network.

## Test list

Logic lives in plain C under `lib/kaps/` and runs on the Mac with `make test`.

- Unit: `url_test` proves parsing of scheme, host, port, path and query, the default port for `https`, percent-encoding, and rejection of anything that isn't `https`.
- Unit: `http_test` proves the request text (method, path, `Host`, headers, body length) and parsing of replies: status line, headers, `Content-Length`, chunked bodies, replies split across many reads, and truncated or oversized replies.
- Unit: `json_test` proves the parser and writer as in the criteria, including a round trip.
- Unit: `buf_test` proves the growable buffer that the HTTP, URL and JSON code write into.
- Unit: `neterr_test` proves every failure has a code and a sentence.
- Unit: `tls_test` proves the rules behind TLS errors: verify flags to untrusted, wrong host or expired; a clock before 2026-12-01 to "clock wrong"; server alerts to TLS version or client certificate required; and the CA bundle's one-year age check.
- Unit: `https_test` proves a non-https URL and a missing CA bundle fail before any connection, and the monotonic clock.
- Unit: `config_test` proves reading the config file (endpoints and secret paths), missing files and keys, and that the masked form of a secret hides its value.
- Unit: `services_test` proves the registry and the lifecycle rules: start on front, stop on lock or leave, nothing while locked, state folder per service id.
- Integration: `tools/net/tls.test.mjs` runs the host build of `kaps-fetch` against local Node TLS servers using certificates made fresh by the test, and proves: a good server succeeds over TLS 1.2 and 1.3; an untrusted CA, a wrong host name, an expired certificate and a TLS 1.1-only server are each refused with the right error; a server requiring a client certificate accepts the right one and reports a missing one as such over TLS 1.2 and 1.3; unreadable certificate files are reported; a full `GET` and a JSON `POST` with a chunked reply work; and a server that never answers times out.
- Integration: `build.test.mjs` proves Mbed TLS and the CA bundle are pinned by version and checksum, the app links Mbed TLS for armv6, the CA bundle is in the app bundle, `kaps-fetch` is a signed armv6 tool, every `lib/kaps` module has a host test, and `make install` copies `kaps-fetch`.
- Owner, on the iPod: Settings → Network against Open-Meteo, the hooks host and the MQTT host with and without the client certificate; a swipe during a request.

## Docs affected

- `docs/architecture/overview.md`: the network stack, the trust store, device secrets and config, the core-services framework, and the measured handshake time.
- `docs/wiki/using-kaps.md`: Settings → Network.
- `docs/wiki/building-and-installing.md`: the Mbed TLS fetch and build, and `kaps-fetch`.
- `docs/wiki/connecting-to-the-platform.md` (new): putting the client certificate and config on the iPod, and checking them.
- `docs/adr/0007-modern-tls-with-mbed-tls.md` (new).

## Out of scope

- The MQTT client and n8n workflows themselves; this plan proves their hosts can be reached with the right TLS. MQTT gets its own plan after weather.
- The weather service, the wallpaper gallery and any wallpaper ([weather-service](weather-service.md)).
- Moving the iPod's system OpenSSL or other apps to modern TLS; only Kaps uses the new stack.
- Certificate revocation checks and pinning.
- HTTP/2, WebSocket (comes with MQTT), redirects and cookies.
