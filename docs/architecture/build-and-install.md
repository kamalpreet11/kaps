---
# The code this design describes. When it changes, gourd verify asks for this page too.
covers:
  - Makefile
  - app/Info.plist
  - app/Wallpaper.png
  - app/Icon.png
  - app/KapsScreenshot.*
  - lib/kaps/version.*
  - tools/kaps-notify/**
  - tools/toolchain/**
---

# Build and install

The iPod needs armv6 code for iOS 4.2, which no current Xcode produces. The `Makefile` compiles with the Mac's own clang against the iOS 5.1 SDK, links with an old `ld64` built from cctools-port, fake-signs with `ldid`, and copies the result to the iPod over SSH. The same C library also builds with the Mac's compiler for the tests.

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

## Pieces

| Piece | Responsibility | Code |
| --- | --- | --- |
| Makefile | `doctor`, `sdk`, `toolchain`, `vendor`, `build`, `test`, `install`, `reload`, `uninstall`, `screenshot` and `clean` | `Makefile` |
| Products | `Kaps.app` (the app with `Info.plist`, its home screen icon `Icon.png` (the logo in `assets/logo.png` at 57 pixels), `Wallpaper.png`, `cacert.pem` and each wallpaper's own pictures, copied from `app/wallpapers/` as they are), `KapsTweak.dylib` and its filter, and the `kaps-notify` and `kaps-fetch` helpers. The app links the whole `lib/kaps/` library, Mbed TLS, and OpenGL ES and QuartzCore for the City wallpaper; the tweak links only `redirect.c`; `kaps-fetch` links the library | `Makefile`, `app/Info.plist` |
| Version | `VERSION` in the `Makefile` (0.1.0), compiled in as `KAPS_VERSION`. It shows in Settings, in the launch log line `Kaps <version> started`, and in the `User-Agent` header | `lib/kaps/version.c` |
| Pinned inputs | Mbed TLS 4.1.2 and the Mozilla CA bundle, fetched by `make vendor` and checked against SHA-256 sums in the `Makefile`; cctools-port at a pinned commit | `Makefile` |
| `kaps-notify` | Posts a Darwin notification on the iPod; `make screenshot` uses it | `tools/kaps-notify/kaps-notify.c` |
| Screenshot listener | In `DEV=1` builds only: on `dev.kaps.screenshot`, saves the screen to `/var/mobile/Library/Caches/kaps-screenshot.png` with the private `UIGetScreenImage` | `app/KapsScreenshot.m` |
| Build tests | Check the build output and the `Makefile` | `tools/toolchain/build.test.mjs` |

### Developer builds

`DEV=1` compiles with `KAPS_DEV`, which turns on the screenshot listener, and builds into `build/dev/` so the two kinds never mix. A `DEV=1` app carries an empty `DevTools` file, and `make screenshot` and `make reload` refuse to run unless the installed app has one. `make reload` builds, swaps the app on the iPod and asks the `DEV=1` tweak to open it again by posting `dev.kaps.open`, so SpringBoard is not restarted and the iPod stays unlocked. `kaps-notify` takes an optional number as the notification's state, which the City wallpaper's developer overrides read. Any program on the iPod can post the notification, which is why everyday builds leave the listener out.

### Install

`make install` builds, starts an `iproxy` USB tunnel on `TUNNEL_PORT` (2222) if nothing is listening there, then over SSH to the `IPOD` host alias (`kaps-ipod`):

1. Replaces `/var/kaps/Kaps.app` and `/var/kaps/tweak/`, and copies the helpers to `/var/kaps/bin/`.
2. Links `/Applications/Kaps.app` and the two tweak files in `/Library/MobileSubstrate/DynamicLibraries/` to them.
3. Runs `uicache` as `mobile`, then `sbreload`.

Everything lives on the data partition under `/var/kaps/`, because the system partition is full. `make uninstall` removes the links and `/var/kaps/`, and restarts SpringBoard to stock. Neither touches `/var/mobile/Library/Kaps/`.

## Data

Build output goes to `build/` (or `build/dev/`); the Mac test build goes to `build/host/`. `tools/sdk/` and `tools/vendor/` hold Apple's SDK, the built linker, Mbed TLS and the CA bundle; they stay on the owner's machine, ignored by git and refused by the privacy scan. Paths and tools can be moved in a git-ignored `toolchain.local.mk` or on the command line: `SDK`, `TOOLCHAIN`, `XCODE_DMG`, `IOS_CC`, `HOST_CC`, `LDID`, `IPOD`, `TUNNEL_PORT`, `VENDOR` and `BUILD`.

## Decisions

- [ADR 0005](../adr/0005-armv6-toolchain.md): the armv6 toolchain.
- [ADR 0007](../adr/0007-modern-tls-with-mbed-tls.md): pinning Mbed TLS and the CA bundle.
