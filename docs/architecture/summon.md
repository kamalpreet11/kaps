---
# The code this design describes. When it changes, gourd verify asks for this page too.
covers:
  - app/KapsSummon*
  - lib/kaps/summon.*
  - lib/kaps/mqtt.*
  - lib/kaps/mqtt_session.*
  - lib/kaps/websocket.*
  - companion/**
---

# Summon

Someone holds the owner's picture on the iPod, the owner's phone rings, and the iPod shows a banner until the owner clears it. The iPod and the phone never talk to each other directly. Both keep a connection to the platform's MQTT broker, which holds the last message on every topic, so either side can be away and catch up.

```mermaid
flowchart LR
  VIEW[KapsSummonView] -- hold --> SVC[KapsSummonService]
  SVC --> RULE[summon.c]
  SVC --> LINK[KapsSummonLink thread]
  LINK --> SES[mqtt_session.c]
  SES -- "WebSocket, TLS, certificate" --> BROKER[(MQTT broker)]
  BROKER <--> PHONE[Broker.kt on the phone]
  PHONE --> NOTE[Notification]
  SVC -- "KapsServiceDidChangeNotification" --> BANNER[Banner in the shell]
```

## Topics

All are retained and sent at QoS 1. Each has one writer, which the broker's access rules enforce.

| Topic | Writer | Payload |
| --- | --- | --- |
| `kaps/ipod/summon` | iPod | `{"id":"<32 hex characters>","at":<unix seconds>}` |
| `kaps/ipod/clear` | phone | `{"id":"<the summon's id>"}` |
| `kaps/ipod/config` | phone | `{"owner":"<name>"}`, 1 to 24 characters |
| `kaps/ipod/avatar` | phone | A square 320 pixel JPEG of at most 64 KB, or nothing for no picture |
| `kaps/ipod/status` | iPod | `online` or `offline` |

**A summon is active while its id differs from the last cleared id.** `lib/kaps/summon.c` and `Ipod.kt` apply the same rule. A clear names the summon it answers, so an old one never removes a new summon, and the two may arrive in either order. A payload that isn't right is ignored.

## On the iPod

| Piece | Responsibility | Code |
| --- | --- | --- |
| Rule | Idle, sending, active or failed; reads and writes the payloads; the words on the page | `lib/kaps/summon.c` |
| Packets, frames | MQTT 3.1.1 packets and WebSocket frames as bytes, with no I/O | `lib/kaps/mqtt.c`, `lib/kaps/websocket.c` |
| Session | One connection: upgrade, login, subscribe, publish, ping, close | `lib/kaps/mqtt_session.c` |
| Link | A thread that connects, reconnects and sends | `app/KapsSummonLink.m` |
| Service | The state, name and picture, kept in `services/summon/` | `app/KapsSummonService.m` |
| Page | The picture, the ring and the one-second hold | `app/KapsSummonView.m` |

- **Sending.** The page says "Calling" until the broker confirms the summon. If the connection drops first, the link sends the same id again on the next one. After 10 seconds without a confirmation the service gives up, and the link sends nothing later. If the broker did get it, its retained copy makes the summon active on the next connection.
- **Waiting.** The thread sleeps in `select` on the socket and a pipe. A hold writes to the pipe, so the summon leaves at once, and a link that was waiting to reconnect tries straight away.
- **Reconnecting.** After 2 seconds, doubling to 60.
- **Keep-alive.** 30 seconds. The session pings after 20 seconds without sending and gives up after 45 without hearing anything.
- **Online.** The link publishes `online` on connecting and `offline` before it leaves, and `offline` is its last will. It listens to its own status and repeats `online` when an older connection's goodbye lands late.
- **Locking.** The service runs like every other: only with Kaps in front and unlocked. On unlock it reads `kaps.conf` again and catches up.

The banner belongs to the shell ([The page shell](page-shell.md)).

## On the phone

The app is in `companion/`, as `dev.kaps.companion`, for Android 11 and newer. Its screens are Devices, the iPod and Settings.

| Piece | Responsibility | Code |
| --- | --- | --- |
| Topics and rule | The payloads, and what the broker has said about the iPod | `Ipod.kt` |
| Alerts | When a summon rings, comes back quietly or goes | `Alerts.kt` |
| Broker | The connection, held while the service runs | `Broker.kt` |
| Service | Runs in the foreground from boot and shows the notifications | `KapsService.kt` |
| Picture | Framing, and a JPEG small enough for the iPod | `Picture.kt` |
| Setup | The imported login and certificate, stored encrypted | `Setup.kt`, `ClientCert.kt` |
| Screens | Everything the owner sees | `ui/` |

- **Ringing.** A summon rings once per id. The app remembers the last id that rang, so after a restart an unanswered summon comes back without sound.
- **Clearing.** The notification and the summon stay until the broker has the clear. If that fails, both say so.
- **Sleeping.** A sleeping phone can't ping every few seconds, so its keep-alive is 20 minutes. An alarm wakes the phone about every 9 minutes, the most Android allows then, and asks the broker something. A connection that doesn't answer within 8 seconds is made again. A change of network checks it too.

## Data

| Where | What |
| --- | --- |
| iPod, `services/summon/state.plist` | The last summon, the last cleared one, the name |
| iPod, `services/summon/picture.jpg` | The picture |
| iPod, `kaps.conf` | The five `mqtt.*` lines ([Core services](core-services.md)) |
| Phone, encrypted preferences | The setup file, and the last summon that rang |
| Broker | The last message on each topic |

## Decisions

- [ADR 0010](../adr/0010-mqtt-on-the-ipod.md): the MQTT client on the iPod.
- [ADR 0011](../adr/0011-kaps-phone-app.md): the phone app in this repository.
