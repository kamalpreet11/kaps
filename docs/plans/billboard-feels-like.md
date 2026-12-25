---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: feat/billboard-feels-like
tests: affected
---

# City wallpaper: the billboard shows feels-like

## Goal

Asked for by the owner on 2026-12-25: the temperature billboard in the City wallpaper shows what it feels like outside instead of the current temperature.

## Acceptance criteria

- [x] The billboard's number is the feels-like temperature, in the units chosen in Settings.
- [x] The billboard's colour follows the feels-like temperature too, so number and colour agree.
- [x] Without a feels-like reading the billboard shows nothing.
- [x] The Mac preview follows the same rule.
- [x] The app compiles for the iPod.

## Test list

- Unit: `city_scene_test` proves the billboard's reading is feels-like, and is missing when feels-like is missing.
- Unit: `city-sim.test.mjs` proves the same for the preview.

## Wiki

- update `docs/architecture/city-wallpaper.md`: the billboard's number and colour come from feels-like.
- update `docs/wiki/using-kaps.md`: what the billboard's number is.

## Out of scope

- A setting to choose between the current temperature and feels-like. The current temperature stays on the forecast card and in System → Weather.
