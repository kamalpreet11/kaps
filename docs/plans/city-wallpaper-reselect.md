---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: fix/city-wallpaper-reselect
tests: affected
---

# Wallpapers: City comes back when chosen again, and Weather (text) goes

## Goal

Two things asked for by the owner on 2026-12-22:

1. A bug: after changing the wallpaper from City to Still or Weather (text), choosing City again shows no scene until Kaps is quit and opened again. Choosing City again must show the scene at once.
2. The Weather (text) wallpaper is no longer needed now that City shows the weather. Remove it.

## Cause of the bug

The City view keeps what it has loaded (each view's description, textures and chosen pet) in state that outlives the view, marked `loaded`. The textures live in the view's own OpenGL ES context. Changing the wallpaper throws the view and its context away, and the textures go with it, but the mark stays. The next City view makes a new context, sees `loaded`, loads nothing and draws with texture names that mean nothing in its context.

Seen on the iPod on 2026-12-22 with a developer build: City, Still, City again gave a white screen with only the card's handle, which is drawn fresh for each view.

## Acceptance criteria

Tick each box once it is met. The plan can only be marked implemented when every box is ticked.

- [x] A new City view forgets what an earlier view loaded and loads its pictures again in its own drawing context.
- [x] A new City view shows the view for the way the iPod is held, as it does after Kaps is opened.
- [x] On the iPod, City, then Still, then City again shows the scene with its pet, clock and forecast handle without quitting Kaps, upright and on its side (screenshots from a developer build).
- [x] The gallery lists Still and City only, and Still is still the default.
- [x] A saved choice of Weather (text) falls back to Still.
- [x] The Weather (text) view and the lines only it showed are gone from the app and the library; the City wallpaper's conditions line and day words stay.
- [x] The developer build compiles for the iPod and the host tests pass.

## Test list

- Unit: `wallpapers_test` proves the gallery lists Still and City, Still is the default, and a saved `weather-text` falls back to Still.
- Unit: `forecast_text_test` keeps proving the conditions line and a day's words; its cases for the removed lines go with them.
- The bug has no host test: the fault is in how long an OpenGL ES context and its textures live on the iPod, and the host tests can't make a context. It is shown on the iPod instead, with screenshots of the same switches before and after the fix.

## Wiki

- update `docs/architecture/city-wallpaper.md`: the view on the iPod loads its pictures each time City is chosen and lets them go when another wallpaper takes its place.
- update `docs/architecture/page-shell.md`: two wallpapers ship; the Weather (text) entry and its lines go.
- update `docs/architecture/overview.md`: what `forecast_text` holds now.
- update `docs/wiki/using-kaps.md`: the Wallpapers list without Weather (text).
- update `docs/wiki/getting-started.md`: the wallpapers that ship, and choosing City after picking a city.
- update `docs/wiki/how-kaps-works.md`: City as the wallpaper that reads the weather service.
- update `docs/wiki/running-tests.md`: what the C library's tests cover.
- update `docs/wiki/building-on-kaps.md`: the examples a new wallpaper follows.

## Out of scope

- Keeping the City pictures in memory while another wallpaper shows, to make choosing City again faster.
- Moving the scene's state into the view itself.
- Changing what City shows when no weather city is set.
