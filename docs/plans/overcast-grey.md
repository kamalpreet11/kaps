---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: feat/overcast-grey
tests: affected
---

# City wallpaper: overcast days are grey

## Goal

On an overcast day the City wallpaper shows a blue sky with separate cream clouds, so it reads as partly cloudy with the sun missing. The owner asked on 2026-12-25 for it to be grey: a closed pale grey sky, with the sun a faint glow behind the clouds.

## Acceptance criteria

Tick each box once it is met. The plan can only be marked implemented when every box is ticked.

- [x] On an overcast day the sky is grey, with no blue showing between the clouds, and the clouds are close enough to its colour to read as one layer.
- [x] The sun shows as a faint, pale glow through the overcast, with no disc.
- [x] Partly cloudy, clear, fog, rain, storm and snow look as they did.
- [x] The grey fades out as the sun sets, with no jump, and an overcast night looks as it did.
- [x] The Mac preview and the iPod follow the same rules.
- [x] On the iPod, screenshots show overcast and partly cloudy days clearly apart, the clock still reads against the grey, and the scene still runs at 30 frames a second.

## Test list

- Unit: `city_scene_test` (C) and `city-sim.test.mjs` (preview), the same cases: an overcast noon is fully grey and other weather not at all; the sky's colours are near neutral; clouds stay close to the sky's colour at every depth; the grey falls evenly to nothing after sunset; the sun's glow is faint, and gone at night and in other weather; no colour passes 1.
- On the iPod: screenshots of a developer build at an overcast and a partly cloudy afternoon, an overcast dusk and an overcast night, and its measured speed.

## Wiki

- update `docs/architecture/city-wallpaper.md`: how an overcast day is drawn and how the sun shows through it.

## Out of scope

- The sky in rain, storm and snow.
- New cloud pictures.
