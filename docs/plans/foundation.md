---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: feat/foundation
docs: affected
tests: affected
---

# Foundation: boot into Kaps, the page shell, the clock, and power

## Goal

The iPod boots into Kaps, and Home always brings you back to it. Kaps shows a wallpaper with a text clock, four swipes lead to their pages, and the System page has working Settings and Power. On the charger the screen stays on, on battery it locks like a phone, and it dims in the dark. Weather is not part of this milestone; the owner will tackle it separately.

Steps marked *(owner)* need the owner's eyes or hands on the iPod.

## Acceptance criteria

Tick each box once it is met. The plan can only be marked implemented when every box is ticked.

**Boot into Kaps**
- [x] After a reboot with no computer attached, the iPod ends up in Kaps without anyone tapping its icon *(owner)*.
- [x] Pressing Home while another app is open goes to Kaps instead of the iOS home screen *(owner)*.
- [x] Pressing Home while Kaps shows a side page brings back the Kaps Home page *(owner)*.
- [x] System → Settings → "Exit to iOS" shows the stock iOS home screen, and Home keeps going there until Kaps is opened again (or the next reboot or respring) *(owner)*.
- [x] Substrate safe mode, started the way `docs/wiki/recovery.md` describes, boots to the stock home screen with the Kaps tweak off. The way to start it is confirmed on this iPod *(owner)*.
- [x] `make install` installs the tweak in `/Library/MobileSubstrate/DynamicLibraries/` with a filter that loads it only into SpringBoard, and the system partition still has free space afterwards.

**The page shell**
- [x] From Home, swiping up shows the Input page, left and right show the two app slots, and down shows the System page. Each slides in from its edge *(owner)*.
- [x] The opposite swipe returns to Home. A side page never leads straight to another side page.
- [x] The Input page says it is reserved. Each app slot shows the "no app assigned" placeholder, which is the only registered app.

**Home**
- [x] Home shows a still wallpaper from the app bundle, with the time in large plain text and the date below it *(owner)*.
- [x] The clock follows the iPod's 12- or 24-hour setting and changes within a second of each new minute.

**System page**
- [x] The System page lists Apps, Gallery, Wallpapers, Settings and Power. Apps, Gallery and Wallpapers say "coming later".
- [x] Settings shows Exit to iOS and the Kaps version.
- [x] Power shows the battery level and charging state, the "stay awake on the charger" switch, and the dimming controls.

**Power and dimming**
- [x] On the charger, with the switch on, the screen stays on past the Auto-Lock time *(owner)*. On battery, iOS Auto-Lock applies *(owner)*.
- [x] While the iPod is locked, Kaps runs no timers. On unlock the clock is correct at once.
- [x] With "dim in the dark" on, covering the light sensor (or a dark room) lowers the brightness without flicker, and light brings it back, never below the minimum set in Power *(owner)*. If Kaps can't read the sensor, the plan records why, and Kaps dims during night hours set in Power instead.

**Docs and decisions**
- [x] ADR 0006 records UIKit for the shell, and the user has accepted it.
- [x] The wiki explains the escape hatches, and the architecture overview shows the app, the tweak and how they talk.

## Test list

Logic lives in plain C under `lib/kaps/` so it builds and runs on the Mac with `make test`. Device behaviour is checked by hand against the *(owner)* criteria.

- Unit: `redirect_test` proves the tweak's rule: go to Kaps after boot, after unlock and on Home, except when Kaps is already in front, Kaps isn't installed, or Exit to iOS is on; and that opening Kaps again ends Exit to iOS.
- Unit: `nav_test` proves the page rules: each swipe from Home opens its page, the opposite swipe and Home return to Home, and side-to-side moves are refused.
- Unit: `slots_test` proves the registry: the left and right slots hold "empty" by default, and looking up an unknown id falls back to "empty".
- Unit: `clock_test` proves the 12- and 24-hour time text, the date text, and the seconds until the next minute.
- Unit: `power_test` proves the rules table: charger with the switch on keeps the screen awake, battery or the switch off doesn't, and locked means no timers.
- Unit: `brightness_test` proves the curve from lux to brightness, the smoothing that stops flicker, the minimum level, and the night-hours fallback (including hours that cross midnight).
- Integration: `build.test.mjs` proves the tweak dylib is a signed armv6 library using the Objective-C runtime, ships with a SpringBoard-only filter plist, and that the app bundle carries the wallpaper image.
- Integration: `build.test.mjs` proves the `kaps-notify` helper is a signed armv6 tool and that `make screenshot` asks Kaps for a screenshot and copies it to `build/`.
- Integration: `build.test.mjs` proves `make -n install` copies the tweak and its filter to the Substrate folder and restarts SpringBoard.

## Docs affected

- `docs/architecture/overview.md`: the app's pages, the tweak, and how Exit to iOS reaches SpringBoard.
- `docs/wiki/recovery.md`: Substrate safe mode and Exit to iOS as the ways out of Kaps.
- `docs/wiki/building-and-installing.md`: the tweak in the install step, and removing it by hand over SSH.
- `docs/wiki/using-kaps.md` (new): the swipes, the System page, and what Power does.
- `docs/adr/0006-uikit-for-the-shell.md` (new).

## Out of scope

- Weather in any form: the widget, the Open-Meteo client, JSON parsing, location and units settings, and sunset-based dimming.
- Live or animated wallpapers, and choosing a wallpaper.
- The Input page's text and audio, the agent, MQTT, n8n and TLS.
- Real apps for the slots, and real Apps, Gallery and Wallpapers pages.
- Styling the clock beyond plain text.
- SSH over Wi-Fi to `kaps-ipod`.
