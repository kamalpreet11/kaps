---
# The code this design describes. When it changes, gourd verify asks for this page too.
covers:
  - app/KapsGlanceView.*
  - app/KapsGlanceService.*
  - app/KapsSolarDialView.*
  - app/KapsCityPicker.*
  - app/glance/**
  - lib/kaps/solar_dial.*
  - lib/kaps/world_clock.*
---

# The Glance page

Glance is the page to the right of Home. It shows the owner's picture and name, a sun and moon dial for the weather city, and two world clocks whose cities are chosen on the iPod. The dial is the one on the Glance knob, redrawn here at two thirds of its size. The page fetches almost nothing itself: the picture and name come from the summon service and the dial from the weather service's forecast. Only a world clock's UTC offset is new, and the glance service keeps it.

```mermaid
flowchart LR
  SUM[summon service] -- "picture, name" --> PAGE[KapsGlanceView]
  WX[weather service] -- "sunrise, sunset, moon phase" --> PAGE
  GL[glance service] -- "two cities, offsets" --> PAGE
  PAGE --> DIAL[KapsSolarDialView]
  PAGE -- "tap a clock" --> PICK[KapsCityPicker]
  PICK -- "city search" --> WX
  PICK -- "chosen city" --> GL
  GL -- "zone request" --> OM[Open-Meteo]
```

## Pieces

| Piece | Responsibility | Code |
| --- | --- | --- |
| Page | Lays out the three rows of tiles, reads the three services, and redraws just after each minute starts while it is on screen | `app/KapsGlanceView.m` |
| Dial | Draws the ring, the moon, the hand and the words with Core Graphics | `app/KapsSolarDialView.m` |
| Dial rules | The angle of a time, the sky's colour at an angle, the phase's name and lit share, the ring's words and where each sits | `lib/kaps/solar_dial.c` |
| City search | A title bar with Cancel, a search bar and the matches, over the whole page | `app/KapsCityPicker.m` |
| glance service | The two cities and their offsets, and when to ask for an offset again | `app/KapsGlanceService.m` |
| Clock rules | A city's time, its day against the iPod's, its difference, and when its offset is due | `lib/kaps/world_clock.c` |
| Moon | The full moon, cropped to its disc at 250 pixels, from `assets/moon-full.webp` | `app/glance/moon.png` |

### Layout

The page is 320 points wide with 8 points between tiles. The owner's tile is 100 points high, the dial's tile 244 with a 236 point dial in it, and the two clocks share what is left. When a summon banner takes 32 points from the top, the owner's tile drops to 84 and the clocks take the rest.

The owner's tile shows the picture in a circle, or the name's first letter when the phone hasn't sent one, with the name and today's date beside it.

### The dial

Angles run clockwise from the top, so midnight is up, 06:00 right, noon down and 18:00 left, all on the weather city's own clock. `kaps_dial_angle` turns a time and the forecast's UTC offset into that angle. The dial uses the forecast day the city is in now, and the first day when the forecast is older than that.

- **The sky.** `kaps_dial_sky` gives the band's colour at an angle. It is night (`#0E1220`) until an hour before sunrise, blue hour (`#1E2F6E`) half an hour before, golden (`#F4A24A`) from 10 minutes before to 10 after, and daylight (`#58AEFF`) from an hour after, with straight blends between. Sunset is the same ramp run backwards. A day with no sunrise or sunset draws as night. The view paints the band once for each pair of times, pixel by pixel, and keeps the picture.
- **The moon.** The phase is a share of the synodic month: 0 is new and 0.5 full. The lit share is `(1 − cos 2π·phase) / 2`. The view draws the full-moon picture and shades the unlit part: the shadow lies on the left while the moon waxes and on the right while it wanes, and its inner edge is half an ellipse that reaches the dark limb at full and the lit limb at new. The name is one of eight, picked by `round(phase × 8) mod 8`.
- **The words.** The phase and its lit share ("WANING GIBBOUS 90%") are centred on midnight. "SUNRISE 07:50" begins 6 degrees after sunrise and "SUNSET 16:49" ends 6 degrees before sunset, so both lie on the lit part. `kaps_dial_span_*` works out the stretch of ring a label takes. A label whose middle is on the lower half is flipped: its letters stand on the inside of the ring, so it still reads left to right. Times on the dial are always in 24 hour style.
- **The rest.** 24 ticks, the hours 00, 06, 12 and 18 with the one within 30 degrees of the hand hidden, a red hand, a pill with the current time beside it, and the city's name on a chip over the moon's lower third.

With no weather city the tile says "Set a city in Settings → Weather" in the dial's place, and "Waiting for the weather" until the first forecast arrives.

### World clocks

A clock with no city says "Tap to choose a city". Tapping either clock opens the city search, which uses the weather service's own search. Choosing a match stores its name and coordinates and asks for its offset at once.

A clock shows the city, its time in the iPod's 12 or 24 hour style, "Today", "Tomorrow" or "Yesterday" against the iPod's date, and the difference from the iPod's time, such as "+10:30", "-5:00" or "Same time". Until the first offset arrives it shows "--:--".

The offset comes from Open-Meteo, because iOS 4.2.1 carries time zone rules from 2010 and several countries have changed theirs since. The request is the forecast address with coordinates, `timezone=auto` and `forecast_days=1` and no weather fields; the reply's `utc_offset_seconds` is all that is read. Once a minute while Kaps runs, the service asks again for any city whose offset is 30 minutes old, and 5 minutes after a failed try (`kaps_world_clock_offset_due`). A daylight-saving change therefore shows within half an hour. A reply that arrives after the city changed is dropped.

### Developer builds

`kaps-notify dev.kaps.page 4` opens the page. `kaps-notify dev.kaps.clock 0` (or `1`) opens that clock's city search, looks up a fixed city and takes the first match six seconds after the matches show, which stands in for the typing and the tap.

## Data

| Where | What |
| --- | --- |
| `services/glance/clocks.plist` | The two clocks: each city's name, latitude and longitude, its last offset and when that was fetched |

The cities and offsets are read at launch, so the clocks are right without Wi-Fi. Everything else on the page is another service's data.

## Decisions

- [ADR 0006](../adr/0006-uikit-for-the-shell.md): UIKit for the shell.
