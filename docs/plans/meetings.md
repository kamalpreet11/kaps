---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: feat/meetings
tests: affected
---

# Meetings: a badge on the owner's tile and the meeting screen

## Goal

The Kaps phone app reads the owner's calendar and tells the iPod when meetings start and end. The owner's tile on the Glance page counts down to the next one and changes colour as it nears, and while a meeting is on an amber screen covers Kaps, with Summon still in reach on it. This is the second round after `glance-grid`.

Steps marked *(owner)* need the owner's hands on the phone or the iPod.

## Acceptance criteria

On the iPod:

- [x] With a meeting ahead, the owner's tile shows a badge, "Next meeting in 2h 42m", and "at 2:00 PM" under it, with the day when it isn't today ("at Mon 9:30 AM"). The time left shows only the parts it has: "2h 42m", "42m".
- [x] With no meeting in the list the tile shows today's date, as it does without the phone.
- [x] The tile is dark while the meeting is an hour or more away, warms toward amber inside the hour, is amber at 15 minutes and red from 5 minutes. The colour moves a little each minute, and the text, badge and ring stay readable on it.
- [x] When the list is more than an hour old, the line under the badge says "not updated".
- [x] While a meeting is on, an amber screen covers every page: the time with seconds, "In Meeting", "Back at" and when the block ends. Meetings that touch or overlap count as one block.
- [x] On the amber screen, swipes and the Home button do nothing. When the block ends, the page underneath is where it was.
- [x] The amber screen carries the owner's picture, with the Summon page's curved words round it and the name on a plate. Holding it for a second summons.
- [x] The list is kept, so after a relaunch without Wi-Fi the badge and the amber screen are still right.
- [x] A payload that can't be read, or with a version other than 1, changes nothing.

Pages that change by themselves, and Glance on its side (added to this plan at the owner's word, 2026-12-27):

- [x] Left alone, Kaps shows the wallpaper for 2 minutes, then Glance for 1 minute, and round again.
- [x] Any touch starts the wait again.
- [x] Summon and System go back to the wallpaper after 2 minutes without a touch. The chat stays where it is.
- [x] Nothing changes by itself during a meeting, or while a city search or a keyboard is open.
- [x] With the iPod on its side, Glance turns with it: the dial on the left, the owner's tile and the two clocks on the right. The city search stays upright.

The Summon page and the meeting screen's hold (added to this plan at the owner's word, 2026-12-27):

- [x] On the Summon page the picture sits in the middle of the screen, with "PRESS AND HOLD TO SUMMON" curved round its top and the owner's name on a plate at its lower edge.
- [x] The hold answers on the picture, the ring, the curved words and the name, so nobody has to guess what to press.
- [x] After a hold the curved words read "CALLING <NAME>", then "<NAME> HAS BEEN SUMMONED" with "Waiting for an answer" at the bottom of the page. When the phone can't be reached they read "COULDN'T REACH <NAME>" with "Try again." at the bottom.
- [x] The lower part of the meeting screen has the same curved words and name plate in the amber screen's dark ink, without the line at the bottom.

On the phone:

- [x] The iPod screen has a "Meetings on the iPod" switch. Turning it on asks for calendar access. Every calendar counts until the owner chooses some in a picker with All, None, Cancel and Done, and the screen says when the list was last sent.
- [x] What counts as a meeting: in a chosen calendar, not all-day, not declined, not cancelled, not marked free, ending after now and starting within 24 hours, as on the knob (the owner's choice once he saw 7 days on the iPod). At most 32, sorted by start.
- [x] The app publishes the list when the calendar changes, when it connects, and at least every 30 minutes. Turning the switch off publishes an empty list.
- [x] The iPod shows the phone's next meeting. *(owner)*

On the platform:

- [x] `kaps-phone` can write `kaps/ipod/meetings`, and `bin/smoke` passes.

## Decisions the code follows

The design is `docs/superpowers/specs/2026-12-26-glance-grid-design.md` (local only), with the badge and the tile's colours agreed after it.

One new topic, retained, QoS 1, written by the phone:

| Topic | Payload |
| --- | --- |
| `kaps/ipod/meetings` | `{"v":1,"updated":<unix seconds>,"events":[{"start":<unix seconds>,"end":<unix seconds>}]}` |

No titles, attendees or places leave the phone. The iPod works out the countdown and the amber screen from the list and its own clock, so it stays right while the phone sleeps.

| Part | Files | Does |
| --- | --- | --- |
| Rules | `lib/kaps/meetings.c` | Reads the payload; the next meeting; whether one is on and when the block ends; the countdown and "at" texts; the tile's colours for the minutes left |
| Broker | `app/KapsSummonLink.m`, `app/KapsSummonService.m` | The one connection also subscribes to the meetings topic, and the summon service passes on what isn't its own |
| Service | `app/KapsGlanceService.m` | Keeps the list in `services/glance/meetings.json` |
| Tile | `app/KapsGlanceView.m` | The badge and the gradient |
| Meeting screen | `app/KapsMeetingView.m`, `app/KapsShellController.m` | The amber screen over every page, and the lock on swipes and Home |
| Summon on it | `app/KapsSummonView.m`, `lib/kaps/summon.c` | The same hold, smaller, with its own idle line |
| Phone | `companion/` | Calendar access, the filter, the switch and calendar list, publishing |
| Broker rules | `kamal-app-platform/mqtt/config/acl` | `topic write kaps/ipod/meetings` for `kaps-phone`, under that repo's own plan |

## Test list

- Unit, `meetings_test.c`: a good payload; unknown version, bad JSON, an event that ends before it starts, more than 32 events; the next meeting skips one in progress; a meeting is on from its start to just before its end; a block chains through touching and overlapping events; countdown texts for days, hours, minutes and under a minute; "at" texts for today and another day in both clock styles; stale after an hour; the tile's colours at 90, 60, 38, 15, 10, 5 and 0 minutes and with no meeting.
- Unit, `summon_test.c`: the words round the picture and the line at the bottom of the page in each summon state.
- Unit, `nav_test.c`: how long each page stays and where Kaps goes after it, with and without Glance in the right slot.
- Unit (phone, JVM): the filter's rule with a 24 hour window; the payload matches the iPod's; an empty list when off.
- End to end *(owner)*: a calendar event a few minutes ahead shows on the tile, turns the screen amber when it starts and lets it go when it ends.

## Wiki

- update `docs/architecture/glance.md`: meetings on the page, the tile's colours, the meeting screen.
- update `docs/architecture/summon.md`: the meetings topic on the shared connection, the hold on the meeting screen, and the phone's calendar side.
- update `docs/architecture/page-shell.md`: the meeting screen above every page.
- update `docs/architecture/core-services.md`: the glance service's meeting list.
- update `docs/wiki/using-kaps.md`: the badge, the colours and the meeting screen.
- update `docs/wiki/summoning.md`: turning meetings on in the phone app.
- update `docs/wiki/how-kaps-works.md`: what the glance service keeps.
- keep `docs/architecture/build-and-install.md`: the build is the same, with more source files.
- keep `docs/wiki/building-and-installing.md`: the build and install steps are the same.

## Out of scope

- Swipes that follow the iPod when it is on its side: they stay as they are when it is upright.
- Meeting titles, a list of later meetings, and dismissing the amber screen on the iPod.
- The knob and Glance's app.
