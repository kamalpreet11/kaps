---
# The code this design describes. When it changes, gourd verify asks for this page too.
covers:
  - lib/kaps/power.*
  - lib/kaps/brightness.*
  - app/KapsPower.*
  - app/KapsLightSensor.*
---

# Power and brightness

The iPod sits on a desk as an always-on screen, so on the charger Kaps keeps the screen on and sets its brightness from the room's light. On battery it behaves like a phone and leaves Auto-Lock to iOS. `KapsPower` applies two C rules: `lib/kaps/power.c` decides whether the screen stays on and whether the timers run, and `lib/kaps/brightness.c` turns a light reading into a brightness and fades towards it.

```mermaid
flowchart LR
  BAT[Battery state] --> P[power.c]
  SW["Stay awake on charger"] --> P
  LOCK[Locked or in front] --> P
  P --> IDLE[Idle timer on or off]
  SENSOR[KapsLightSensor: lux] --> B[brightness.c]
  B --> FADE[Fade at 30 frames a second] --> BL[Backlight]
```

## Pieces

| Piece | Responsibility | Code |
| --- | --- | --- |
| Power rule | On the charger (charging or full) with Stay awake on, turn the idle timer off. Run the clock tick and light polling only while unlocked and in front | `lib/kaps/power.c` |
| Brightness rule | The target for a light reading, the dead band, the fade step, and the night hours | `lib/kaps/brightness.c` |
| Power controller | Watches the battery, applies both rules, owns the timers, sets the backlight, and saves the three Power settings | `app/KapsPower.m` |
| Light sensor | Reads the ambient light sensor through IOKit's private HID event system | `app/KapsLightSensor.m` |

How it behaves:

- On the charger, with "Stay awake on charger" on, the idle timer is off so the screen stays on. On battery, iOS Auto-Lock applies.
- When the iPod locks or Kaps leaves the front, the clock tick and the light timer stop, and the backlight goes back to iOS's own brightness setting. On unlock both restart, and the clock redraws at once. When Kaps quits, it puts iOS's brightness back too.
- With "Dim in the dark" on, Kaps reads the sensor twice a second and maps the reading to a target brightness: at 5 lux or below it's the Lowest level set in Power, at 300 and above it's full, and in between it follows the logarithm of the reading. The iOS brightness slider plays no part while the sensor gives readings. A new target is taken only when it differs from the current one by 0.05 or more, so sensor noise doesn't flicker the screen. The backlight then fades to the target at 30 frames a second, in under two seconds.
- When the sensor can't be opened, or before its first reading, Kaps uses the Lowest level between 22:00 and 07:00 and iOS's own brightness setting the rest of the day.

The IOKit and backlight calls are private, so Kaps looks them up at runtime. If one is missing, that feature turns off and Kaps still launches.

## Data

Three settings, in Kaps's `NSUserDefaults`: Stay awake on charger (default on), Dim in the dark (default on), and Lowest (default 0.1; the Power screen's slider runs from 0.02 to 0.6).

## Decisions

No ADR; the design follows from the iPod's use as a desk screen ([ADR 0004](../adr/0004-native-app-on-jailbroken-ios.md)).
