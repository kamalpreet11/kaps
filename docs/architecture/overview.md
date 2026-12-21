# Architecture overview

Kaps will be a personal AI assistant running on an old iPod touch 2nd generation (armv6, iOS 4.2.1, jailbroken). It is a native UIKit app plus a small SpringBoard tweak that makes the iPod open Kaps after boot, after unlock and when Home is pressed ([ADR 0004](../adr/0004-native-app-on-jailbroken-ios.md), [ADR 0006](../adr/0006-uikit-for-the-shell.md)). A toolchain on the Mac builds both and installs them over SSH ([ADR 0005](../adr/0005-armv6-toolchain.md)). Kaps brings its own TLS 1.2 and 1.3, because iOS 4 stops at TLS 1.0 ([ADR 0007](../adr/0007-modern-tls-with-mbed-tls.md)), and its core services build on it.

## Code layout

| Path | What it is |
| --- | --- |
| `app/` | The UIKit app, in Objective-C with manual reference counting: the page shell, Home and its wallpapers, the placeholder pages, the System, Settings, Network, Weather, Wallpapers and Power screens, the power and light sensor code, the core services and the HTTPS wrapper, and the `Info.plist` template and wallpaper |
| `lib/kaps/` | The shared C library: the redirect rule, page navigation, app slots, clock text, power rules and brightness curve; the network stack (`buf`, `url`, `http`, `tls`, `https`, `neterr`), JSON, the iPod's config file, the core-services registry, Open-Meteo requests and replies (`openmeteo`), the weather rules (`weather`, `weather_codes`), the weather wallpaper's text (`forecast_text`) and the wallpaper registry (`wallpapers`). It builds for the iPod, linked into the app and the tweak, and for the Mac, where `lib/kaps/tests/` tests it |
| `lib/kaps/tests/fixtures/` | Recorded Open-Meteo replies for the tests, for well-known places |
| `lib/mbedtls-config/` | Kaps's changes to Mbed TLS's configuration |
| `config/kaps.conf.example` | The shape of the iPod's own config file, with placeholders |
| `tweak/` | `KapsTweak.m`, the SpringBoard tweak, and `KapsTweak.plist`, the filter that loads it into SpringBoard only |
| `tools/kaps-notify/` | A small command-line tool that posts a Darwin notification on the iPod, used by `make screenshot` |
| `tools/kaps-fetch/` | A command-line tool that makes one HTTPS request through Kaps's TLS stack and prints the result as JSON. Built for the iPod and for the Mac |
| `tools/net/` | Node tests that run the Mac's `kaps-fetch` against local TLS servers |
| `build/`, `build/dev/` | Build output. `make DEV=1` builds into `build/dev/` with developer aids such as the screenshot listener; everyday builds go to `build/` without them |
| `Makefile` | `doctor`, `sdk`, `toolchain`, `build`, `test`, `install`, `uninstall`, `screenshot` and `clean` |
| `tools/toolchain/` | Node tests for the build output and the Makefile |
| `tools/privacy-scan/` | The privacy scan |
| `tools/sdk/`, `tools/Legacy-iOS-Kit*/` | Apple's SDK, the built linker and the jailbreak tool. They stay on the owner's machine: git ignores them and the privacy scan refuses to let them be committed |
| `tools/vendor/` | Mbed TLS and the CA bundle, fetched by `make vendor` at pinned versions and checksums. Ignored and refused like `tools/sdk/` |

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

Home has two layers: the chosen wallpaper at the back and the clock on top. The clock follows the iPod's 12- or 24-hour setting and redraws just after each minute starts.

A wallpaper is a small app that fills Home behind the clock and may read core services. `lib/kaps/wallpapers.c` lists them with the services each one reads, and `app/KapsWallpapers.m` builds the view for each id. A wallpaper view runs only while the clock does, so it stops when the iPod locks. The choice is saved in Kaps's preferences; an unknown or missing id falls back to the first, Still. Two ship:

- **Still** shows `Wallpaper.png`.
- **Weather (text)** shows the weather service's data as plain lines below the clock, over a darkened Still image: the city and its local time, the current temperature and condition, and a line per day. It redraws on each service change and each minute. The lines come from `lib/kaps/forecast_text.c`. It stands in until the real weather design.

## Network and TLS

Every server Kaps talks to needs TLS 1.2 or newer, and the platform's MQTT host also wants a client certificate from the platform's CA. iOS 4.2.1 and the iPod's OpenSSL 0.9.8 stop at TLS 1.0, so Kaps carries its own stack, in C, the same code on the iPod and in the Mac tests:

```mermaid
flowchart TB
  OBJC["KapsHTTPS (app/), on the dev.kaps.network queue"] --> HTTPS[https.c: one request]
  HTTPS --> URL[url.c]
  HTTPS --> HTTP[http.c: request text, reply parser]
  HTTPS --> TLS[tls.c: connect, verify, client certificate]
  TLS --> MBED[Mbed TLS 4.1 and TF-PSA-Crypto 1.1]
  TLS --> CA[cacert.pem in Kaps.app]
```

- `tls.c` connects with a time limit, trying IPv4 addresses before IPv6 ones and giving each attempt at most 3 seconds while another address is left. Without that, a host with an IPv6 address took 16 seconds from the iPod, which has no IPv6 route and waits out the timeout. It sends SNI, allows only TLS 1.2 and 1.3, and always verifies the server's certificate against the Mozilla CA bundle shipped in the app. The parsed bundle is kept for the life of the process. A client certificate and key are presented when the caller gives them.
- A failed connection reports one of the errors in `neterr.h`, each with a code and a sentence. A certificate that looks expired or not yet valid while the iPod's clock reads before December 2026 is reported as a wrong clock. A server that asks for a client certificate and gets none is reported as such, even when it resets the connection before its alert arrives: for TLS 1.2, `tls.c` watches the server's unencrypted handshake records for a CertificateRequest.
- `http.c` writes HTTP/1.1 requests with `Connection: close` and reads replies with `Content-Length`, chunked or close-delimited bodies, up to a size limit.
- `KapsHTTPS` runs requests one at a time on a background GCD queue and hands each result back on the main thread, so swipes and the clock never wait on the network.
- Mbed TLS is built with a client-only configuration, threading on, and Kaps's own `mbedtls_ms_time`, since iOS 4 has no `clock_gettime`. armv6 has no divide instruction, so the app links `libgcc_s.1` from the iPod's shared cache for `__udivsi3` and the rest.

Measured on the iPod over Wi-Fi, a fresh connection and request take 1.3 to 1.9 seconds, loading the CA bundle included. Open-Meteo, the n8n hooks host and the MQTT host all negotiate TLS 1.3.

## The iPod's config and secrets

What must never be in the repository lives in `/var/mobile/Library/Kaps/` on the iPod, owned by `mobile` with mode 700: `kaps.conf`, and the MQTT client certificate and key under `mqtt/`. `lib/kaps/config.c` reads `kaps.conf` (`key = value` lines). Each `check.<name>.url` adds a server to Settings → Network, with optional `.cert` and `.key` paths. Open-Meteo is always checked first. Kaps shows or logs a secret only as "set, N characters".

## Core services

Core services are system-level providers that wallpapers and apps read from. `lib/kaps/services.c` lists them, and `app/KapsServices.m` picks the Objective-C class for each id. `KapsCoreServices` creates one instance of each at launch and gives it a state folder, `/var/mobile/Library/Kaps/services/<id>/`. It starts every service when Kaps comes to the front unlocked and stops them when the iPod locks or Kaps leaves the front, so nothing runs while locked. A service announces new data with `KapsServiceDidChangeNotification`, posted on the main thread with the service as its object.

There are two services today. **network** It checks each configured server through `KapsHTTPS`, one after another, when Settings → Network opens or Check now is tapped, and saves the outcome (never paths, secrets or replies) to `last-check.plist` in its state folder so the screen shows the last result after a relaunch. A stopped service starts no new checks; one already under way finishes.

**weather** keeps one city's forecast from Open-Meteo, for anything in Kaps to read with `[services serviceWithId:@"weather"]`. It knows nothing about its readers. Its state folder holds `settings.plist` (the city and units), `forecast.json` (the last good reply, parsed again at launch so the forecast is there offline) and `status.plist` (when it last fetched, and the last error).

- **One request** to `api.open-meteo.com/v1/forecast`, about 4 KB, always metric, with `timezone=auto` and `timeformat=unixtime`. It asks for current conditions (temperature, feels-like, humidity, day or night, precipitation, weather code, cloud cover, wind speed and direction), the next 48 hours (temperature, weather code, chance of precipitation, day or night) and 7 days (weather code, highs and lows, feels-like highs and lows, sunrise, sunset, daylight and sunshine time, moonrise, moonset, moon phase, UV index, precipitation and snowfall totals, chance of precipitation, wind speed, gusts and direction). City search uses `geocoding-api.open-meteo.com/v1/search`.
- **City time.** With `timezone=auto`, days start at the city's midnight and "today" is the city's today. The reply carries the zone name and its UTC offset; readers get the city's clock as the iPod's time plus that offset (`kaps_weather_city_time`). The offset comes with every fetch, so a daylight-saving change is picked up within 30 minutes. "Current" is the latest 15-minute reading.
- **Units.** Metric or US is a display setting: values stay metric and `lib/kaps/weather.c` converts them, so a change needs no new download.
- **Refresh** (`kaps_weather_next_refresh`): 30 minutes after the last success while running, at once on unlock if the data is that old, at once for a new city, 5 minutes after a failure, never while stopped or with no city. Data over 3 hours old is stale. A bad or failed reply keeps the last good forecast and records the error in plain words.
- `lib/kaps/openmeteo.c` reads replies into plain structs. A value Open-Meteo sends as null is missing (NaN, a code of -1, or a time of 0), never zero.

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
  SRC["app/, lib/kaps/, tweak/, tools/kaps-notify/, tools/kaps-fetch/"] --> CC[xcrun clang, armv6, iOS 4.2]
  MB["tools/vendor/: Mbed TLS"] --> CC
  SDK[tools/sdk/iPhoneOS5.1.sdk] --> CC
  CC --> LD[cctools-port ld64]
  SDK --> LD
  LD --> SIGN[ldid -S]
  SIGN --> OUT["build/Kaps.app, build/KapsTweak.dylib, build/kaps-notify, build/kaps-fetch"]
  OUT -- "scp -O over the USB tunnel" --> VAR["/var/kaps/ on the iPod"]
  VAR --> LINK["links in /Applications and /Library/MobileSubstrate/DynamicLibraries, uicache, sbreload"]
```

Everything lives on the data partition under `/var/kaps/`, because the system partition is full. `/Applications/Kaps.app` and the two files in Substrate's folder are links to it.

The same `lib/kaps/` sources, and Mbed TLS, also build with the Mac's own compiler for `make test`, so logic that doesn't need UIKit is tested on the Mac. `tools/net/tls.test.mjs` runs the Mac's `kaps-fetch` against local Node TLS servers with certificates made for each run: TLS 1.2 and 1.3, an untrusted CA, a wrong host name, an expired certificate, a TLS 1.1-only server, a required client certificate, chunked replies and a server that never answers.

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
