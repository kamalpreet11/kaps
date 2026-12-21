---
status: accepted
date: 2026-12-20
supersedes:
---

# 0007. Modern TLS with Mbed TLS, trusting the Mozilla CA bundle

## Context

Everything Kaps needs to reach speaks only TLS 1.2 or newer: Open-Meteo for weather, n8n behind the platform's Caddy, and the platform's MQTT broker, where Caddy also demands a client certificate from the platform's own CA before the handshake can finish. The iPod runs iOS 4.2.1, whose networking stops at TLS 1.0, and the only other TLS on it is Cydia's OpenSSL 0.9.8zg, also TLS 1.0. On 2026-12-20 both Open-Meteo and the platform's hooks host refused a handshake from the iPod with "protocol version".

ADR 0004 expected this: HTTPS needs a TLS library bundled with Kaps. The library has to build for armv6 with the toolchain from ADR 0005, run in 128 MB of RAM on a 412 MHz CPU, support client certificates, and still get security fixes.

iOS 4's root certificates are also out of date, so the library must bring its own trust store.

## Options

1. **Mbed TLS 4.1 LTS with TF-PSA-Crypto 1.1.** Plain C99, made for small devices, TLS 1.2 and 1.3, client certificates, Apache-2.0. 4.1 is a long-term support release with fixes until March 2029. Builds with CMake, but its sources also compile with a plain compiler call, which suits our Makefile.
2. **A newer OpenSSL (3.x) built for armv6.** Complete and familiar, but large, slower to build, and heavier in memory and binary size than this iPod wants.
3. **wolfSSL.** Small and current, but GPL or a paid licence, which doesn't fit a repository that may be published.
4. **BearSSL.** Tiny and allocation-free, but TLS 1.2 only and with no release since 2018.
5. **Mbed TLS 3.6 LTS.** The older API, with more examples around, but its support ends in March 2027.

For trust:

1. **The Mozilla CA bundle** (as curl publishes it), pinned by checksum and shipped in the app bundle.
2. **Only the roots we use** (Let's Encrypt's and Open-Meteo's). Smaller, but any certificate change on their side breaks Kaps.

## Decision

Kaps uses Mbed TLS 4.1 LTS with TF-PSA-Crypto 1.1, fetched at a pinned version, checked against a recorded checksum, and compiled by the Makefile for armv6 and for the Mac. It trusts the Mozilla CA bundle, pinned and shipped with the app. Only TLS 1.2 and 1.3 are allowed.

## Consequences

- Kaps can reach any modern HTTPS server and the platform's broker, with the same code on the iPod and in the Mac tests.
- The libraries aren't committed; like cctools-port and the SDK they're fetched on the owner's machine. Updating means changing the pinned version and checksum and re-running the tests.
- Security fixes for 4.1 have to be picked up by hand. The CA bundle has to be refreshed now and then, and Kaps logs when it's more than a year old.
- Certificate checks depend on the iPod's clock being right, so a wrong clock gets its own error message.
- The handshake costs CPU on this iPod; the measured time goes in the architecture page, and connections are reused where a protocol allows it (MQTT keeps one open).
