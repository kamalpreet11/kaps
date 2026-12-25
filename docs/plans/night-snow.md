---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: fix/night-snow
tests: affected
---

# City wallpaper: snow lies on the city at night

## Goal

On a snowy night flakes fall but the city is bare: the owner saw on 2026-12-25 that lying snow shows only by day. The snowy picture is multiplied by the hour's tint, which is 0 at night, and the night picture added on top is of the dry city. Snow should lie on the roofs, trees, tracks and balcony at night too.

## Acceptance criteria

Tick each box once it is met. The plan can only be marked implemented when every box is ticked.

- [x] On a snowy night, snow shows on the city in both views, dimmer and bluer than by day, and lit windows stay lit.
- [x] Snow arrives and leaves at night as gradually as by day, with no jump in the city's lights.
- [x] Snowy days, and nights in any other weather, look as they did.
- [x] The Mac preview and the iPod's code follow the same rules.

## Test list

- Unit: `city look: the preview mix…` runs the mixer's self-test, which checks that night snow is brighter than the dry night, dimmer and bluer than day snow, and leaves lamps and bare places alone.
- Integration: `city plates: layers and previews…` checks that a view with a snow plate gets a snowy night layer.
- Unit: `city_scene_test` (C) and `city-sim.test.mjs` (preview), the same cases: the dry and snowy night pictures always add up to the lights, dry with no snow, snowy when it has settled.
- Integration: the toolchain's bundle test finds the snowy night layer in both views.

## Wiki

- update `docs/architecture/city-wallpaper.md`: the snowy night layer, and how it is mixed.

## Out of scope

- A wet-looking city on rainy nights, which is lost the same way.
