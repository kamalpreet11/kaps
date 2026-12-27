---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: feat/app-icon
tests: affected
---

# The Kaps logo as the app icon

## Goal

Kaps has a logo the owner chose: an amber K with a spark on a small gadget's screen. It becomes the icon of the iPod app and of the Android app, and it opens the README. The picture is used as he supplied it, without the word "Kaps" under it.

## Acceptance criteria

- [x] `assets/logo.png` holds the logo as a square picture with no wordmark, and the README's copy and both icons come from the same cut.
- [x] The iPod app carries a 57-pixel `Icon.png`, and its `Info.plist` names it and asks iOS not to add its own gloss.
- [x] The Android app's launcher icon is the logo, kept inside the safe zone so no launcher shape cuts into it.
- [x] The README opens with the logo.

## Test list

- Unit: `the logo is a square picture and the README opens with it` in `tools/logo/logo.test.mjs` proves the master and the README.
- Unit: `the iPod icon is a 57-pixel picture that Info.plist names` in `tools/logo/logo.test.mjs` proves the source icon and the plist keys.
- Unit: `the Android launcher icon is the logo picture on its own ground colour` in `tools/logo/logo.test.mjs` proves the launcher icon.
- Integration: `the app bundle carries the home screen icon` in `tools/toolchain/build.test.mjs` proves `make build` copies the icon into the app.

## Wiki

- update `docs/architecture/build-and-install.md`: the bundle now carries `Icon.png`.
- update `docs/wiki/running-tests.md`: the build tests check the icon, and the logo has its own tests.
- keep `docs/wiki/building-and-installing.md`: `make build` and `make install` work as the page says; it doesn't list the bundle's pictures.
- keep `docs/architecture/city-wallpaper.md`: it covers `assets/` for the wallpaper's reference pictures, and the logo isn't one of them.
- keep `docs/architecture/summon.md`: the phone app's launcher icon isn't part of the Summon design.
- keep `docs/wiki/summoning.md`: nothing about summoning changes.

## Out of scope

- Redrawing or simplifying the logo for small sizes: it is scaled down as it is.
- A launch picture for the iPod app.
- Using the logo inside the apps' own screens.
