---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: feat/summon
tests: affected
---

# Summon, and the Kaps phone app

## Goal

Someone near the iPod swipes right, to the page left of the wallpaper, and holds the owner's picture, and the owner's Android phone alerts them. The iPod shows "<name> has been summoned" until the owner clears it on the phone. A new Kaps phone app does this and sets the picture and name on the iPod. The knob joins that app later.

Steps marked *(owner)* need the owner's hands on the phone or the iPod.

## Acceptance criteria

On the iPod:

- [x] Swiping right from Home opens Summon, which sits to the left of the wallpaper: the picture in a circle, or the name's first letter without one, and "Press and hold".
- [x] Holding for one second summons. Letting go sooner cancels. A ring shows the progress.
- [x] The page says "Calling <name>" until the broker confirms, then "<name> has been summoned".
- [x] With no confirmation in 10 seconds it says "Couldn't reach <name>. Try again." and nothing is sent later.
- [x] While summoned, a banner stays on every Kaps page. System, Chat and the right slot start below it.
- [x] The banner goes when the phone clears the summon. An older clear never removes a newer summon.
- [x] A relaunch, a lock or lost Wi-Fi keeps the summon, and a clear sent meanwhile arrives on reconnecting.
- [x] Without the `mqtt.*` lines in `kaps.conf` the page says Summon isn't set up.

On the phone:

- [x] A summon alerts once per id, with the app closed and after the phone restarts. *(owner; the restart was checked on an emulator)*
- [x] Clear works from the notification and from the app. If it can't be sent, the summon stays and the app says so.
- [x] Changing the picture (pick, move, zoom) and the name updates the iPod.
- [x] The app shows whether the iPod is online.

On the platform:

- [x] `kaps-ipod` and `kaps-phone` can use only the topics below, and `bin/smoke` passes.

## Decisions the code follows

Topics, all retained, QoS 1, one writer each. Active means there is a summon and its id differs from the cleared id.

| Topic | Writer | Payload |
| --- | --- | --- |
| `kaps/ipod/summon` | iPod | `{"id":"<32 hex>","at":<unix seconds>}` |
| `kaps/ipod/clear` | phone | `{"id":"<32 hex>"}` |
| `kaps/ipod/config` | phone | `{"owner":"<name>"}`, 1 to 24 characters |
| `kaps/ipod/avatar` | phone | 320 pixel square baseline JPEG, at most 64 KB; empty for none |
| `kaps/ipod/status` | iPod | `online` or `offline`, `offline` as last will |

| Part | Files | Does |
| --- | --- | --- |
| Packets | `lib/kaps/mqtt.c` | Writes and reads MQTT 3.1.1 packets; no I/O |
| Frames | `lib/kaps/websocket.c` | The upgrade request and answer, masked frames out, frames in; no I/O |
| Session | `lib/kaps/mqtt_session.c` | One connection over `kaps_tls`: open, publish, poll with a wake-up pipe, ping, close |
| Rule | `lib/kaps/summon.c` | Idle, sending, summoned, failed; reads and writes the payloads |
| Service | `app/KapsSummonService.m` | The background thread, reconnects after 2 to 60 seconds, saved picture, name and ids |
| Page, banner | `app/KapsSummonView.m`, `app/KapsShellController.m` | What people see |
| Phone app | `companion/` | Kotlin and Compose, `dev.kaps.companion`, Android 11 or newer |

## Test list

- Unit, `mqtt_test.c`: known packets byte for byte; a packet split at every byte; two joined; malformed lengths; a payload over the limit.
- Unit, `websocket_test.c`: the RFC 6455 example key; refused upgrades; 7, 16 and 64-bit lengths; split and joined frames; a fragmented message with a ping inside it.
- Unit, `summon_test.c`: every state change, a late confirmation, an old clear, a clear before its summon, bad payloads, long and non-Latin names.
- Unit, `mqtt_session_test.c`: what a session refuses before the network.
- Unit, `config_test.c`, `slots_test.c`, `services_test.c`: the `mqtt.*` lines, and Summon in the left slot and the registry.
- Integration, `tools/net/mqtt.test.mjs`: the session against a TLS WebSocket broker in Node: login, last will, publish and confirm, retained messages, a refused login, a dropped connection.
- Unit (phone, JVM): payloads match the iPod's, the summon rule, one alert per id, the picture's size limit, a failed clear.
- End to end *(owner)*: iPod to phone and back, with Wi-Fi off, the iPod locked, the app closed and the phone restarted.

## Wiki

- create `docs/wiki/summoning.md`: using Summon, and setting up the phone app.
- create `docs/architecture/summon.md`: the topics, the rule, the MQTT client and the phone app.
- update `docs/architecture/page-shell.md`: Summon in the left slot, and the banner.
- update `docs/architecture/core-services.md`: the summon service and the `mqtt.*` lines.
- update `docs/architecture/network-and-tls.md`: waiting on a connection.
- keep `docs/architecture/agent-chat.md`: the chat only lays itself out again when the banner takes its top; its design is the same.
- keep `docs/wiki/chatting-with-the-agent.md`: nothing about using the chat changes.
- keep `docs/architecture/build-and-install.md`: the iPod build is the same, with more source files.
- keep `docs/wiki/building-and-installing.md`: the iPod build and install steps are the same; the phone app's are in `summoning.md`.
- update `docs/wiki/building-on-kaps.md`: Summon in the left slot, and the view method's new name.
- update `docs/wiki/how-kaps-works.md`: the summon service.
- update `docs/wiki/getting-started.md`: Summon exists.
- update `docs/wiki/README.md`: links the new page.
- update `docs/architecture/overview.md`: the phone app and the new modules.
- update `docs/wiki/connecting-to-the-platform.md`: the broker login.
- update `docs/wiki/using-kaps.md`: swipe right.
- update `docs/wiki/running-tests.md`: the phone app's tests.

## Out of scope

- The knob, replies, history, who is calling, a second iPod or owner, clearing from the iPod, the lock screen, and Summon with the iPod turned sideways.
