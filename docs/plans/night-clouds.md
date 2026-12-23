---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: feat/night-clouds
tests: affected
---

# City wallpaper: clouds lit by the city at night, and a moon behind them

## Goal

At night the clouds are nearly the colour of the sky behind them, so they blend into it, and an overcast sky all but hides the moon. The owner asked on 2026-12-22 for decent light on the night clouds. They catch the city's light, and the moon shows softly through them.

## Acceptance criteria

Tick each box once it is met. The plan can only be marked implemented when every box is ticked.

- [x] At night the clouds are clearly lighter than the sky behind them, in every kind of weather that has clouds.
- [x] The light comes from the city: far clouds, low over the skyline, are the brightest and warmest; near, high ones are cooler.
- [x] Rain clouds stay darker than dry ones, and clouds by day look as they did.
- [x] Behind an overcast sky the moon shows at 45% of its strength instead of 15%, and faintly through a cloud that crosses it. On a clear night it is unchanged.
- [x] The Mac preview and the iPod follow the same rules.
- [x] On the iPod the overcast and rainy night show it in screenshots, and the scene still runs at 30 frames a second.

## Test list

- Unit: `city_scene_test` (C) and `city-sim.test.mjs` (preview), the same cases: night clouds stand out from the sky at every depth, far ones are brighter and warmer, rain is darker than overcast, daylight adds no glow, and no colour passes 1.
- Unit: the same two files prove the moon's strength behind and through clouds: clear, overcast, rain and by day.
- On the iPod: screenshots of a developer build at an overcast, a rainy and a clear night, and its measured speed.

## Wiki

- update `docs/architecture/city-wallpaper.md`: how clouds are lit at night and how the moon shows through them.

## Out of scope

- New cloud or moon pictures.
- Moonlight falling on the city or the clouds.
