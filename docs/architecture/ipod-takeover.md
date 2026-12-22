---
# The code this design describes. When it changes, gourd verify asks for this page too.
covers:
  - tweak/**
  - lib/kaps/redirect.*
---

# How Kaps takes over the iPod

Kaps is a normal iOS app, so on its own the Home button would always lead back to the iOS home screen. A small SpringBoard tweak makes Kaps the home screen instead: it opens Kaps after boot and after unlock, and turns a Home click into "go to Kaps". One C rule, `kaps_redirect` in `lib/kaps/redirect.c`, decides what each event does, so the decision is tested on the Mac.

```mermaid
flowchart LR
  K[Kaps] -- "dev.kaps.exit-to-ios" --> T[KapsTweak in SpringBoard]
  K -- "dev.kaps.opened" --> T
  T -- "dev.kaps.show-home" --> K
  N[kaps-notify over SSH] -- "dev.kaps.screenshot, DEV=1 builds only" --> K
  N -- "dev.kaps.open, DEV=1 builds only" --> T
```

## Pieces

| Piece | Responsibility | Code |
| --- | --- | --- |
| The tweak | Loaded into SpringBoard only, by MobileSubstrate. Replaces three SpringBoard methods through the Objective-C runtime and runs the rule on each | `tweak/KapsTweak.m`, `tweak/KapsTweak.plist` (filter: `com.apple.springboard`) |
| The rule | Takes an event and the state (Kaps installed, Kaps in front, exit mode on) and returns an action: nothing, open Kaps, or show Kaps's Home page | `lib/kaps/redirect.c` |
| Notification names | The Darwin notifications between Kaps and the tweak, and Kaps's bundle id `dev.kaps.app` | `lib/kaps/redirect.h` |

The tweak links only `redirect.c` from the shared library.

| SpringBoard event | Method | What the tweak does |
| --- | --- | --- |
| SpringBoard finished launching | `-[SpringBoard applicationDidFinishLaunching:]` | One second later, opens Kaps unless the iPod is locked |
| The lock screen was unlocked | `-[SBAwayController _unlockWithSound:isAutoUnlock:]` | Half a second later, opens Kaps unless the iPod is locked again or Kaps is already in front |
| A single Home click | `-[SBUIController clickedMenuButton]` | While unlocked: opens Kaps over another app or the iOS home screen, or, with Kaps in front, keeps it open and posts `dev.kaps.show-home`. While locked, SpringBoard handles the click as stock |

The rule returns "nothing" whenever Kaps isn't installed or exit mode is on, and SpringBoard then behaves as stock. If one of the three methods is missing, the tweak leaves it alone. The tweak never reopens Kaps after a crash, so a crash lands on the iOS home screen until the next Home click or unlock.

A `DEV=1` tweak also listens for `dev.kaps.open` and opens Kaps when it arrives. `make reload` posts it after swapping the app, so a developer can try a change without restarting SpringBoard. Everyday builds leave it out.

## Data

Exit mode is the tweak's only state, and it lives in memory. System → Settings → Exit to iOS posts `dev.kaps.exit-to-ios` and quits Kaps, which turns exit mode on. Kaps posts `dev.kaps.opened` every time it becomes active, from its icon or otherwise, and that turns exit mode off. A respring or reboot also clears it.

The tweak logs `KapsTweak loaded` when SpringBoard starts.

## Decisions

- [ADR 0004](../adr/0004-native-app-on-jailbroken-ios.md): a native app on a jailbroken iPod.
