---
status: accepted
date: 2026-12-25
supersedes:
---

# 0010. Summon uses an MQTT client on the iPod

## Context

Someone at the iPod calls the owner's phone, and the iPod has to notice when the owner answers. The platform runs a shared MQTT broker that wants a client certificate and is reached over WebSocket and TLS. The iPod has its own TLS stack, but no MQTT client, and no MQTT library supports armv6 and iOS 4 with Mbed TLS 4.

## Options

1. **An n8n webhook, with the iPod asking again and again.** It uses the HTTPS client Kaps has. Each question is a new connection that takes 1.3 to 1.9 seconds, and an answer shows only at the next one.
2. **An MQTT library.** It covers more of MQTT than Kaps needs and would have to be ported to the iPod's TLS and threads.
3. **A small MQTT client in `lib/kaps/`.** MQTT 3.1.1 at QoS 1 over one WebSocket. The code is ours to test and maintain.

## Decision

Option 3. Every Summon topic is retained and has one writer. A summon is active while its id differs from the last cleared id.

## Consequences

- A summon or a clear arrives at once while both sides are connected, and on reconnecting otherwise.
- The packet and frame code has no I/O, so the Mac tests cover it byte by byte.
- The iPod keeps one more connection open while Kaps is in front.
- Other features can use the client. It has no QoS 2, no session kept by the broker, and no unsubscribe.
- ADR 0009 stays: the chat still uses its webhook.
