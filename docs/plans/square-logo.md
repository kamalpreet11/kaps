---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: fix/square-logo
tests: affected
---

# The square Kaps logo

## Goal

The first logo was a tall gadget and looked wrong at the top of the README and in the project's assets. The owner supplied a square one. It replaces the old logo everywhere, without the black background it came on.

## Acceptance criteria

- [x] `assets/logo.png` and `docs/logo.png` are the new gadget alone on a transparent background, filling the picture, with a clean outline on a white page and on a dark one.
- [x] The iPod's `Icon.png` is the new gadget filling the icon, with no black around it.
- [x] The Android launcher icon is the new gadget inside the safe zone, on the ground colour the launcher needs.

## Test list

- Unit: `the logo is a square picture and the README opens with it` in `tools/logo/logo.test.mjs` also proves that both logo pictures have a transparent background.
- Unit: `the iPod icon is a 57-pixel picture that Info.plist names` in `tools/logo/logo.test.mjs` still proves the icon's size and also that it has no transparent pixels for iOS to fill with black.
- Unit: `the Android launcher icon is the logo picture on its own ground colour` in `tools/logo/logo.test.mjs` also proves that the gadget carries no background of its own.
- How each picture looks is checked by eye.

## Wiki

- update `docs/wiki/running-tests.md`: the logo tests also check the transparent background.
- keep `docs/architecture/build-and-install.md`: the bundle still carries the logo as `Icon.png` at 57 pixels.
- keep `docs/architecture/city-wallpaper.md`: it covers `assets/` for the wallpaper's reference pictures, and the logo isn't one of them.
- keep `docs/architecture/summon.md`: the phone app's launcher icon isn't part of the Summon design.
- keep `docs/wiki/summoning.md`: nothing about summoning changes.
- keep `docs/wiki/building-and-installing.md`: `make build` and `make install` work as the page says.

## Out of scope

- Redrawing the logo: it is cut out and scaled as supplied.
