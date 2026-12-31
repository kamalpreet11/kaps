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
| `kaps/ipod/meetings` | phone | When the owner's meetings start and end ([The Glance page](glance.md)) |

**A summon is active while its id differs from the last cleared id.** `lib/kaps/summon.c` and `Ipod.kt` apply the same rule. A clear names the summon it answers, so an old one never removes a new summon, and the two may arrive in either order. A payload that isn't right is ignored.

## On the iPod

| Piece | Responsibility | Code |
| --- | --- | --- |
| Rule | Idle, sending, active or failed; reads and writes the payloads; the words on the page | `lib/kaps/summon.c` |
| Packets, frames | MQTT 3.1.1 packets and WebSocket frames as bytes, with no I/O | `lib/kaps/mqtt.c`, `lib/kaps/websocket.c` |
| Session | One connection: upgrade, login, subscribe, publish, ping, close | `lib/kaps/mqtt_session.c` |
| Link | A thread that connects, reconnects and sends | `app/KapsSummonLink.m` |
| Service | The state, name and picture, kept in `services/summon/` | `app/KapsSummonService.m` |
| Page | The picture, the ring, the words curved round it, the name plate and the one-second hold. The meeting screen uses the same view in a small form | `app/KapsSummonView.m` |

- **The page.** The picture is 200 points across in the middle of the page, with a ring just outside it. `kaps_summon_title` gives the words that curve round its top, which the view draws in capitals, letter by letter: "Press and hold to summon" at rest, then "Calling", "has been summoned" or "Couldn't reach" with the owner's name. Words too long for the curve close up and then get smaller. The owner's name sits on a plate on the ring's lower edge and stays put in every state. `kaps_summon_detail` gives the quiet line at the bottom, which is empty at rest. The button reaches 35 points past the picture, so a hold on the ring, the words or the name counts as one on the picture. The plate paints its own corners, as Glance's tiles do ([Glance](glance.md)). In a developer build, `kaps-notify dev.kaps.summon.look 1` shows the words for a summon on its way without sending one (`2` summoned, `3` failed, `0` the real state).
- **Sending.** The page says "Calling" until the broker confirms the summon. If the connection drops first, the link sends the same id again on the next one. After 10 seconds without a confirmation the service gives up, and the link sends nothing later. If the broker did get it, its retained copy makes the summon active on the next connection.
- **Waiting.** The thread sleeps in `select` on the socket and a pipe. A hold writes to the pipe, so the summon leaves at once, and a link that was waiting to reconnect tries straight away.
- **Reconnecting.** After 2 seconds, doubling to 60.
- **Keep-alive.** 30 seconds. The session pings after 20 seconds without sending and gives up after 45 without hearing anything.
- **Online.** The link publishes `online` on connecting and `offline` before it leaves, and `offline` is its last will. It listens to its own status and repeats `online` when an older connection's goodbye lands late.
- **One connection.** The link subscribes to every `kaps/ipod/` topic Kaps reads, the meetings topic included. The service keeps its own five and posts `KapsBrokerMessageNotification`, with the topic and payload, for any other, so the glance service gets the meeting list without a second connection.
- **Locking.** The service runs like every other: only with Kaps in front and unlocked. On unlock it reads `kaps.conf` again and catches up.

The banner belongs to the shell ([The page shell](page-shell.md)).

## On the phone

The app is in `companion/`, as `dev.kaps.companion`, for Android 11 and newer. Its screens are Devices, the iPod and Settings.

| Piece | Responsibility | Code |
| --- | --- | --- |
| Topics and rule | The payloads, and what the broker has said about the iPod | `Ipod.kt` |
| Alerts | When a summon rings, comes back quietly or goes | `Alerts.kt` |
| Broker | The connection, and when to stop trying | `Broker.kt` |
| Service | Runs in the foreground from boot and shows the notifications | `KapsService.kt` |
| Picture | Framing, and a JPEG small enough for the iPod | `Picture.kt` |
| Meetings | Which calendar rows count, and the list to send | `Meetings.kt` |
| Calendar | Reads the phone's calendars and the next 24 hours of events | `Calendars.kt` |
| Setup | The imported login and certificate, stored encrypted | `Setup.kt`, `ClientCert.kt` |
| Screens | Everything the owner sees | `ui/` |

- **Ringing.** A summon rings once per id. The app remembers the last id that rang, so after a restart an unanswered summon comes back without sound.
- **Clearing.** The notification and the summon stay until the broker has the clear. If that fails, both say so.
- **Meetings.** With "Meetings on the iPod" on and calendar access given, the app sends the list when the switch changes, on every new connection, two seconds after the calendar last changed, and from the nine-minute alarm when the list changed or the last one is 15 minutes old. The owner chooses the calendars in a picker that saves on Done; the choice is kept as the set of chosen calendars, or as nothing at all when every one is ticked, so a calendar added later counts only in that case. A meeting is in a chosen calendar, not all-day, not declined, not cancelled, not marked free, ends after now and starts within 24 hours; at most 32 go, soonest first. Turning the switch off sends an empty list, on the next connection if the phone is offline.
- **Connecting.** The app makes one attempt when it starts. If that fails, or a working connection drops while the phone's network stays the same, it stops there: neither the alarm nor a new network starts another attempt. A "Kaps can't reach the broker" notification opens Devices, where **Reconnect** makes one more. Importing a setup file or restarting the app also makes one.
- **Changing networks.** A phone without internet waits without a notification and makes one attempt when Android has checked that a network works. A connection lost because the phone moved to another network gets one attempt on the new one. After a drop the app waits 3 seconds before deciding which it was, since Android can report the change late.
- **Sleeping.** A sleeping phone can't ping every few seconds, so its keep-alive is 20 minutes. An alarm wakes the phone about every 9 minutes, the most Android allows then, and asks the broker something. A connection that doesn't answer within 8 seconds is dropped, and the rules above decide what follows. A change of network checks it too.

## Data

| Where | What |
| --- | --- |
| iPod, `services/summon/state.plist` | The last summon, the last cleared one, the name |
| iPod, `services/summon/picture.jpg` | The picture |
| iPod, `kaps.conf` | The five `mqtt.*` lines ([Core services](core-services.md)) |
| Phone, encrypted preferences | The setup file, the last summon that rang, the meetings switch and the calendars chosen |
| Broker | The last message on each topic |

## Decisions

- [ADR 0010](../adr/0010-mqtt-on-the-ipod.md): the MQTT client on the iPod.
- [ADR 0011](../adr/0011-kaps-phone-app.md): the phone app in this repository.
