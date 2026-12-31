---
# The code this page explains. When it changes, gourd verify asks for this page too.
covers:
  - lib/kaps/tests/check.h
  - lib/kaps/tests/fixture.h
  - tools/net/**
  - tools/toolchain/**
  - tools/logo/**
---

# Running tests

`.gourd/bin/gourd verify` runs the test command in `.gourd/manifest.yaml` (`commands.test`; the project sets no separate build command), then four checks of its own: `plan`, `tests`, `docs` and `wiring`. The pre-push hook runs the same full `verify`. There is no CI, so `gourd verify --land`, which also wants the branch's plan closed, is the last check before you merge. [Working on Kaps](working-on-kaps.md) explains the four checks.

The test command runs the tool tests, the privacy scan, the C library tests, then the phone app's tests:

```bash
node --test "tools/**/*.test.mjs" && node tools/privacy-scan/scan.mjs && make -s test && make -s companion-test
```

| Tests | Where | What they cover |
| --- | --- | --- |
| C library | `lib/kaps/tests/` | All the logic shared with the iPod, one test program per module: version, redirect rule, navigation, slots, clock, power, brightness, buffers, URLs, HTTP, network errors, JSON, TLS rules, HTTPS, config, services, Open-Meteo replies, weather rules, weather codes, the City wallpaper's words, wallpapers, the chat, MQTT packets, WebSocket frames and the summon rule |
| TLS | `tools/net/tls.test.mjs` | The real TLS stack, through the Mac's `kaps-fetch`, against local test servers |
| MQTT | `tools/net/mqtt.test.mjs` | The MQTT session, through the Mac's `kaps-mqtt`, against a small broker written in the test |
| Phone app | `companion/app/src/test/` | The messages, the summon rule, when a summon rings, when the app stops trying to connect, the picture's size and framing, and the setup file |
| Build | `tools/toolchain/build.test.mjs` | The armv6 build, the `Makefile` and what git ignores |
| Logo | `tools/logo/logo.test.mjs` | That the logo in `assets/logo.png` is a square picture with a transparent background and opens the README, the iPod's icon is 57 pixels and named in `Info.plist`, and the phone app's launcher icon is the logo |
| Privacy | `tools/privacy-scan/` | That nothing personal would be committed |

`make test` compiles the shared C library in `lib/kaps/` and its tests in `lib/kaps/tests/` for the Mac and runs them. Each module `lib/kaps/<module>.c` has its tests in `lib/kaps/tests/<module>_test.c`, built as a program of its own with the small harness in `check.h`. Each test prints `ok` or `FAIL` with its name. Tests that read a server's reply load recorded replies from `lib/kaps/tests/fixtures/` with `fixture.h`, so they never touch the network: an Open-Meteo forecast for Tokyo and a city search for Springfield. Record new ones for well-known places, never your own.

`tools/toolchain/build.test.mjs` has two kinds of test:

- **Always run:** `make doctor` reports a missing SDK and missing Mbed TLS, git ignores `build/`, `*.ipsw`, `toolchain.local.mk`, the SDK folder and the fetched sources, `make install` and `make screenshot` do the right things in a dry run, Mbed TLS and the CA bundle are pinned by version and checksum, and every `lib/kaps` module has a test.
- **Need the toolchain:** `make build` and its result: an armv6 executable with minimum iOS 4.2, a code signature, a valid `Info.plist`, the home screen icon, the wallpaper and CA bundle in the app, Mbed TLS linked, the tweak and its SpringBoard filter, signed armv6 `kaps-notify` and `kaps-fetch`, and the screenshot listener in `DEV=1` builds only. These are skipped, with a reason, when either the SDK or the linker in `tools/sdk/` is missing. [Building and installing Kaps](building-and-installing.md) sets them up.

`tools/net/tls.test.mjs` builds `build/host/kaps-fetch`, makes its certificates with `openssl` for each run, and starts TLS servers on `127.0.0.1`: TLS 1.2 and 1.3, an untrusted CA, a wrong host name, an expired certificate, a TLS 1.1-only server, a required client certificate (sent, missing, and unreadable files), a GET with `Content-Length`, a POST with a chunked reply, and a server that never answers. It needs OpenSSL 3.4 or newer (`brew install openssl`).

`tools/net/mqtt.test.mjs` does the same with `build/host/kaps-mqtt`: logging in, publishing, retained messages, a 64 KB message in parts, a refused login or topic, a connection that closes, and a broker that stops answering.

The phone app's tests run on the Mac with Gradle, which needs the Android SDK and a JDK. `make companion-test` uses `JAVA_HOME`, or the JDK inside Android Studio when it isn't set. `companion/local.properties` says where the SDK is, as `sdk.dir=<path>`; Android Studio writes it.

To run one C test on its own, build it and run it from the repo root:

```bash
make -s build/host/weather_test && build/host/weather_test
```

A privacy finding fails the tests like any other failure. [Keeping personal data out of the repo](privacy.md) explains the findings and how to fix them.
