---
# The code this design describes. When it changes, gourd verify asks for this page too.
covers:
  - app/main.m
  - app/KapsAppDelegate.*
---

# Architecture overview

Kaps will be a personal AI assistant running on an old iPod touch 2nd generation (armv6, iOS 4.2.1, jailbroken). It is a native UIKit app plus a small SpringBoard tweak that makes the iPod open Kaps after boot, after unlock and when Home is pressed ([ADR 0004](../adr/0004-native-app-on-jailbroken-ios.md), [ADR 0006](../adr/0006-uikit-for-the-shell.md)). A toolchain on the Mac builds both and installs them over SSH ([ADR 0005](../adr/0005-armv6-toolchain.md)). Kaps brings its own TLS 1.2 and 1.3, because iOS 4 stops at TLS 1.0 ([ADR 0007](../adr/0007-modern-tls-with-mbed-tls.md)), and its core services build on it.

This page is the map. Each design has its own page:

| Design | Page |
| --- | --- |
| The tweak, the redirect rule and the notifications between Kaps and SpringBoard | [How Kaps takes over the iPod](ipod-takeover.md) |
| Pages, swipes, app slots, Home, the clock and wallpapers | [The page shell, Home and wallpapers](page-shell.md) |
| The HTTPS stack, its errors and `kaps-fetch` | [Network and TLS](network-and-tls.md) |
| The chat page, its queue, retries and the request to the agent | [The chat with the agent](agent-chat.md) |
| The summon page, the MQTT client and the phone app | [Summon](summon.md) |
| The Glance page, its sun and moon dial and its world clocks | [The Glance page](glance.md) |
| The service registry, the iPod's config, the network and weather services | [Core services and the iPod's config](core-services.md) |
| The charger rule, the light sensor and the backlight fade | [Power and brightness](power-and-brightness.md) |
| The armv6 build, developer builds and the install layout | [Build and install](build-and-install.md) |
| Keeping personal data out of commits | [The privacy scan](privacy-scan.md) |

```mermaid
flowchart TB
  subgraph iPod
    TW[KapsTweak in SpringBoard] -- "opens, show-home" --> AD[KapsAppDelegate]
    AD --> SH[Page shell and Home]
    AD --> PW[KapsPower]
    AD --> CS[Core services]
    SH -- reads --> CS
    CS --> NET[HTTPS and TLS]
  end
  NET --> OM[Open-Meteo]
  NET -- "checks, chat, summons" --> PL[The platform: MQTT broker, agent in n8n]
```

## Code layout

| Path | What it is |
| --- | --- |
| `app/` | The UIKit app, in Objective-C with manual reference counting: `main.m` and the app delegate, the page shell, Home and its wallpapers, the chat page, the Summon page, the Glance page with its dial and city search, the placeholder pages, the System, Settings, Network, Weather, Wallpapers and Power screens, the power and light sensor code, the core services, the HTTPS wrapper, the developer screenshot listener, and the `Info.plist` template, the wallpaper and the Glance page's moon picture |
| `lib/kaps/` | The shared C library: the version, the redirect rule, page navigation, app slots, clock text, power rules and brightness curve; the network stack (`buf`, `url`, `http`, `tls`, `https`, `neterr`), JSON, the iPod's config file, the core-services registry, Open-Meteo requests and replies (`openmeteo`), the weather rules (`weather`, `weather_codes`), the City wallpaper's words (`forecast_text`), the chat (`chat_queue`, `chat_protocol`, `chat_store`), Summon (`summon`) and the MQTT client under it (`mqtt`, `websocket`, `mqtt_session`), the Glance page's dial and clocks (`solar_dial`, `world_clock`) and the wallpaper registry (`wallpapers`). The app and `kaps-fetch` link all of it, the tweak only `redirect.c`, and on the Mac `lib/kaps/tests/` tests it |
| `companion/` | The Kaps phone app for Android, in Kotlin |
| `lib/kaps/tests/` | One test program per module, the `check.h` harness, and recorded Open-Meteo replies in `fixtures/` |
| `lib/mbedtls-config/` | Kaps's changes to Mbed TLS's configuration |
| `config/kaps.conf.example` | The shape of the iPod's own config file, with placeholders |
| `tweak/` | `KapsTweak.m`, the SpringBoard tweak, and `KapsTweak.plist`, the filter that loads it into SpringBoard only |
| `tools/kaps-notify/` | A small command-line tool that posts a Darwin notification on the iPod, used by `make screenshot` |
| `tools/kaps-fetch/` | A command-line tool that makes one HTTPS request through Kaps's TLS stack and prints the result as JSON. Built for the iPod and for the Mac |
| `tools/net/` | Node tests that run the Mac's `kaps-fetch` against local TLS servers, and `kaps-mqtt` against a local broker |
| `tools/toolchain/` | Node tests for the build output and the Makefile |
| `tools/privacy-scan/` | The privacy scan |
| `tools/wallpaper/` | The city wallpaper's tools for the Mac: the plate builder, the line-up step, the scene rules and the moving preview ([The city wallpaper](city-wallpaper.md)) |
| `app/wallpapers/` | Each wallpaper's own pictures, copied into the app as they are |
| `assets/` | The owner's pictures the city wallpaper is made from |
| `Makefile` | `doctor`, `sdk`, `toolchain`, `vendor`, `build`, `test`, `install`, `reload`, `uninstall`, `screenshot`, `companion-test`, `companion-install` and `clean` |
| `build/`, `build/dev/` | Build output. `make DEV=1` builds into `build/dev/` with developer aids such as the screenshot listener; everyday builds go to `build/` without them |
| `tools/sdk/`, `tools/Legacy-iOS-Kit*/` | Apple's SDK, the built linker and the jailbreak tool. They stay on the owner's machine: git ignores them and the privacy scan refuses to let them be committed |
| `tools/vendor/` | Mbed TLS and the CA bundle, fetched by `make vendor` at pinned versions and checksums. Ignored and refused like `tools/sdk/` |

## The app's lifecycle

`app/main.m` starts UIKit with `KapsAppDelegate`, which owns the three long-lived objects and moves them through the app's states:

| When | What the app delegate does |
| --- | --- |
| Launch | Creates `KapsPower`, `KapsCoreServices` (rooted at `/var/mobile/Library/Kaps`) and the page shell, and shows the window. Listens for `dev.kaps.show-home`, and in `DEV=1` builds for `dev.kaps.screenshot`. Logs `Kaps <version> started`, and a line if the CA bundle is missing or over a year old |
| Becomes active (unlocked, or back in front) | Posts `dev.kaps.opened`, which ends Exit to iOS. Starts the clock and the wallpaper, the power timers, and the core services |
| Resigns active (locked, or leaving) | Stops the services, the clock and the wallpaper, and the power timers. The backlight goes back to iOS's setting |
| `dev.kaps.show-home` (Home pressed with Kaps in front) | Slides the current page back to Home |
| Terminates | Puts iOS's brightness back |

So nothing in Kaps runs while the iPod is locked or Kaps isn't in front.

The IOKit, backlight and screenshot calls Kaps uses are private, so it looks them up at runtime. If one is missing, that feature turns off and Kaps still launches.
