---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: feat/glance-grid
tests: affected
---

# The Glance page: the owner's tile, the sun and moon dial, two world clocks

## Goal

Swiping left from Home opens a page of tiles to the right of the wallpaper, borrowed from the knob: the owner's picture and name, the knob's sun and moon dial for the weather city, and two world clocks whose cities are changed on the iPod. This is the first of two rounds; meetings and the amber meeting screen come in the second.

Steps marked *(owner)* need the owner's eyes on the iPod.

## Acceptance criteria

- [x] Swiping left from Home opens Glance, to the right of the wallpaper. Swiping right still opens Summon.
- [x] The top tile shows the owner's picture in a circle, or the name's first letter without one, with the name and today's date beside it. A new picture or name from the phone shows without a restart.
- [x] The dial is a 24 hour ring with midnight at the top, coloured night, blue hour, golden and daylight around the weather city's sunrise and sunset, with a red hand and a time pill at the city's current time.
- [x] The dial carries the knob's labels: "SUNRISE 07:50" and "SUNSET 16:49" along the lit part, the phase and its lit share ("WANING GIBBOUS 90%") along the dark part at midnight, the hours 00, 06, 12 and 18 with the one nearest the hand hidden, and the city's name on a chip.
- [x] The moon in the middle is the owner's full-moon picture with its unlit side shaded for today's phase: on the left while it waxes, on the right while it wanes.
- [x] With no weather city the dial's tile says "Set a city in Settings → Weather".
- [x] An empty world clock says "Tap to choose a city". Tapping a clock opens a city search; choosing a result shows that city on the tile.
- [x] A world clock shows the city, its time in the iPod's 12 or 24 hour style, "Today", "Tomorrow" or "Yesterday" against the iPod's date, and its difference from the iPod's time ("+10:30", "-5:00", "Same time").
- [x] A clock's offset comes from Open-Meteo, is fetched again every 30 minutes while Kaps is open, and is kept, so the clocks are right after a relaunch without Wi-Fi.
- [x] The hand, the pill and the clocks move on the minute.
- [x] The page looks right on the iPod. *(owner)*

## Decisions the code follows

The design is `docs/superpowers/specs/2026-12-26-glance-grid-design.md` (local only). The dial's geometry is the knob's, in Glance's `docs/specs/solar-dial.html`, scaled from 360 pixels to the tile. The forecast already carries each day's sunrise, sunset, moonrise, moonset and moon phase, so the dial adds no request.

| Part | Files | Does |
| --- | --- | --- |
| Dial rules | `lib/kaps/solar_dial.c` | The angle of a time, the sky's colour at an angle, the phase's name and lit share, which side is dark, the three ring labels and where they start, which hour number hides |
| Clock rules | `lib/kaps/world_clock.c` | A city's time text, its day against the iPod's, its difference, and when its offset is due again |
| Zone reply | `lib/kaps/openmeteo.c` | The URL that asks only for a place's zone, and reading `utc_offset_seconds` from the reply |
| Service | `app/KapsGlanceService.m` | The two clock cities and their offsets, kept in `services/glance/` |
| Page | `app/KapsGlanceView.m`, `app/KapsSolarDialView.m`, `app/KapsCityPicker.m` | The tiles, the dial drawn with Core Graphics, and the city search |
| Registry | `lib/kaps/slots.c`, `lib/kaps/services.c`, `app/KapsAppPages.m`, `app/KapsServices.m` | `glance` as an app, the right slot's default, and a core service |
| Moon | `app/glance/moon.png`, from `assets/moon-full.webp` | The full moon, cropped to its disc |

## Test list

- Unit, `solar_dial_test.c`: midnight is 0° and noon 180° in the city's own time; the sky is night an hour before sunrise, golden at sunrise, daylight an hour after, and mirrored at sunset; the eight phase names; the lit share at new, quarter and full; dark side left when waxing and right when waning; the label texts; the hour number within 30° of the hand hides; a day with no sunrise draws as night.
- Unit, `world_clock_test.c`: time text in both styles; Today, Tomorrow and Yesterday across midnight; differences with half and quarter hours, behind and ahead, and "Same time"; an offset is due after 30 minutes and at once when there is none.
- Unit, `openmeteo_test.c`: the zone URL, a recorded zone reply, and an error reply.
- Unit, `slots_test.c`, `services_test.c`: Glance in the right slot and both registries.
- End to end *(owner)*: `make install DEV=1`, swipe left, choose two cities, `make screenshot`.

## Wiki

- create `docs/architecture/glance.md`: the page, the dial, the clocks and the glance service.
- update `docs/architecture/page-shell.md`: Glance in the right slot.
- update `docs/architecture/core-services.md`: the glance service, its saved data and the zone request.
- update `docs/architecture/overview.md`: the new page and modules.
- update `docs/wiki/using-kaps.md`: swipe left, and what the page shows.
- update `docs/wiki/how-kaps-works.md`: the Glance page and service.
- update `docs/wiki/building-on-kaps.md`: the right slot holds Glance, and the zone request.
- keep `docs/architecture/build-and-install.md`: the build is the same, with more source files and one more folder of pictures.
- keep `docs/wiki/building-and-installing.md`: the build and install steps are the same.
- keep `docs/architecture/summon.md`: the summon service only lets other pages read the owner's name it already kept.
- keep `docs/architecture/city-wallpaper.md`: the new picture in `assets/` is the Glance page's moon, not the wallpaper's.

## Out of scope

- Meetings, the countdown beside the picture and the amber meeting screen: the second round, `feat/meetings`.
- Summoning from the picture on this page, more than two clocks, choosing or moving tiles, landscape.
- The knob and Glance's app.
