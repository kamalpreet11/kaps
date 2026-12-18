# Architecture overview

Kaps will be a personal AI assistant running on an old iPod touch 2nd generation (armv6, iOS 4.2.1, jailbroken). It is a native UIKit app plus a small SpringBoard tweak that makes the iPod open Kaps after boot, after unlock and when Home is pressed ([ADR 0004](../adr/0004-native-app-on-jailbroken-ios.md), [ADR 0006](../adr/0006-uikit-for-the-shell.md)). A toolchain on the Mac builds both and installs them over SSH ([ADR 0005](../adr/0005-armv6-toolchain.md)).

## Code layout

| Path | What it is |
| --- | --- |
| `app/` | The UIKit app, in Objective-C with manual reference counting: the page shell, Home, the placeholder pages, the System, Settings and Power screens, the power and light sensor code, and the `Info.plist` template and wallpaper |
| `lib/kaps/` | The shared C library: the redirect rule, page navigation, app slots, clock text, power rules and brightness curve. It builds for the iPod, linked into the app and the tweak, and for the Mac, where `lib/kaps/tests/` tests it |
| `tweak/` | `KapsTweak.m`, the SpringBoard tweak, and `KapsTweak.plist`, the filter that loads it into SpringBoard only |
| `tools/kaps-notify/` | A small command-line tool that posts a Darwin notification on the iPod, used by `make screenshot` |
| `build/`, `build/dev/` | Build output. `make DEV=1` builds into `build/dev/` with developer aids such as the screenshot listener; everyday builds go to `build/` without them |
| `Makefile` | `doctor`, `sdk`, `toolchain`, `build`, `test`, `install`, `uninstall`, `screenshot` and `clean` |
| `tools/toolchain/` | Node tests for the build output and the Makefile |
| `tools/privacy-scan/` | The privacy scan |
| `tools/sdk/`, `tools/Legacy-iOS-Kit*/` | Apple's SDK, the built linker and the jailbreak tool. They stay on the owner's machine: git ignores them and the privacy scan refuses to let them be committed |

## How Kaps takes over the iPod

MobileSubstrate loads `KapsTweak.dylib` into SpringBoard. The tweak replaces three SpringBoard methods through the Objective-C runtime and runs the rule in `lib/kaps/redirect.c` on each:

| SpringBoard event | Method | What the tweak does |
| --- | --- | --- |
| SpringBoard finished launching | `-[SpringBoard applicationDidFinishLaunching:]` | Opens Kaps a second later, unless the iPod is locked |
| The lock screen was unlocked | `-[SBAwayController _unlockWithSound:isAutoUnlock:]` | Opens Kaps half a second later, unless Kaps is already in front |
| A single Home click | `-[SBUIController clickedMenuButton]` | Opens Kaps over another app or the iOS home screen. With Kaps in front, keeps it open and tells it to show its Home page |

If one of these methods is missing, the tweak leaves it alone and SpringBoard behaves as stock. The tweak never reopens Kaps after it crashes, so a crash lands on the iOS home screen.

Kaps and the tweak talk through Darwin notifications, named in `lib/kaps/redirect.h`:

```mermaid
flowchart LR
  K[Kaps] -- "dev.kaps.exit-to-ios" --> T[KapsTweak in SpringBoard]
  K -- "dev.kaps.opened" --> T
  T -- "dev.kaps.show-home" --> K
  N[kaps-notify over SSH] -- "dev.kaps.screenshot, DEV=1 builds only" --> K
```

System → Settings → Exit to iOS posts `dev.kaps.exit-to-ios` and quits. The tweak then stops redirecting until Kaps posts `dev.kaps.opened`, which it does every time it comes to the front. A respring or reboot also clears exit mode.

## The page shell

`KapsShellController` holds Home and builds the other pages the first time they're needed. The rules for which swipe opens which page live in `lib/kaps/nav.c`:

| Swipe from Home | Page | Slides in from |
| --- | --- | --- |
| Up | Input, a reserved placeholder | Bottom |
| Down | System | Top |
| Left | Right app slot | Right |
| Right | Left app slot | Left |

The opposite swipe, or the Home button, slides the page back out. A side page never leads straight to another side page.

Each app slot holds an app id. `lib/kaps/slots.c` lists the registered apps, and `app/KapsAppPages.m` builds each app's view. The only app is `empty`, which shows "No app assigned", and an unknown id falls back to it.

Home is a `UIImageView` showing `Wallpaper.png` with the clock on top. The clock follows the iPod's 12- or 24-hour setting and redraws just after each minute starts.

## Power and brightness

`KapsPower` applies the rules in `lib/kaps/power.c` and `lib/kaps/brightness.c`:

- On the charger, with Power's "Stay awake on charger" switch on, Kaps turns the idle timer off so the screen stays on. On battery, iOS Auto-Lock applies.
- When the iPod locks or Kaps leaves the front, the clock tick and the light timer stop, and the backlight goes back to iOS's own brightness setting. On unlock both restart, and the clock redraws at once.
- With "Dim in the dark" on, `KapsLightSensor` reads the ambient light sensor through IOKit's private HID event system, as SpringBoard does. Twice a second Kaps maps the reading to a target brightness: at 5 or below it's the lowest level set in Power, at 300 and above it's full, and in between it follows the logarithm of the reading. A new target is taken only when it differs from the current one by 0.05 or more, so sensor noise doesn't flicker the screen. The backlight then fades to the target at 30 frames a second, in under two seconds.
- If the sensor can't be opened, Kaps dims to the lowest level between 22:00 and 07:00 instead.

The IOKit, backlight and screenshot calls are private, so Kaps looks them up at runtime. If one is missing, that feature turns off and Kaps still launches.

## Build and install

```mermaid
flowchart LR
  SRC["app/, lib/kaps/, tweak/, tools/kaps-notify/"] --> CC[xcrun clang, armv6, iOS 4.2]
  SDK[tools/sdk/iPhoneOS5.1.sdk] --> CC
  CC --> LD[cctools-port ld64]
  SDK --> LD
  LD --> SIGN[ldid -S]
  SIGN --> OUT["build/Kaps.app, build/KapsTweak.dylib, build/kaps-notify"]
  OUT -- "scp -O over the USB tunnel" --> VAR["/var/kaps/ on the iPod"]
  VAR --> LINK["links in /Applications and /Library/MobileSubstrate/DynamicLibraries, uicache, sbreload"]
```

Everything lives on the data partition under `/var/kaps/`, because the system partition is full. `/Applications/Kaps.app` and the two files in Substrate's folder are links to it.

The same `lib/kaps/` sources also build with the Mac's own compiler for `make test`, so logic that doesn't need UIKit is tested on the Mac.

## Privacy scan

`tools/privacy-scan/scan.mjs` keeps personal data and secrets out of the public repository ([ADR 0003](../adr/0003-privacy-scan.md)). It is plain Node with no dependencies, and its tests use `node --test`. It runs as part of `commands.test`, so `gourd verify` and the pre-push hook stop a push that would leak.

```mermaid
flowchart LR
  WT[Working tree: tracked and unignored files] --> S[scan.mjs]
  H[History: blobs reachable from HEAD] --> S
  C[Commits: messages, author and committer emails] --> S
  G[git config user.email] --> S
  T[.privacy/local-terms.txt, git-ignored] --> S
  A[.privacy/allow.txt] --> S
  L[.privacy/local-only.txt] --> S
  S --> R{Findings?}
  R -- none --> P[exit 0]
  R -- some --> F[masked report, exit 1]
```

Each text is checked line by line against pattern rules (emails, private keys, API key formats, home paths, Tailscale hostnames, IPv4 and MAC addresses, Apple UDIDs, serial numbers and ECIDs, phone numbers) and against the contributor's local terms. Documentation values such as `example.com`, noreply addresses and the RFC 5737 address ranges pass. Identities must be noreply or documentation addresses, except for commits listed in `.privacy/allow.txt`. Reports show a masked preview, never the matched value.

`.privacy/local-only.txt` lists paths that hold third-party tools or device data: the Legacy iOS Kit folder, restore images (`*.ipsw`) and SHSH blobs (`*.shsh`, `*.shsh2`). They are also in `.gitignore`. Any file git would commit that matches one of them is a finding, including a file forced past `.gitignore` with `git add -f`, and its contents are not scanned.
