---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: docs/wiki-audit
tests: not-affected
tests_reason: Docs only; no code, build or test file changes.
---

# Wiki audit: give every page its code, and fix what drifted

## Goal

Bittergourd v0.4.0 can flag a page whose code changed, but only when the page names that code in `covers`. No Kaps page does, so nothing flags drift today, and some pages have already drifted. This plan gives each page the code it explains, splits the architecture overview into one page per design, and fixes every statement the code contradicts.

## Findings

From `gourd docs-audit` and from reading every page against the code at `06ee28f`.

- **No coverage.** No wiki or architecture page has `covers`. The audit lists `app/`, `lib/`, `config/`, `tweak/`, `tools/` and the `Makefile` as code no page covers.
- **One architecture page for seven designs.** `overview.md` holds the iPod takeover, the page shell, network and TLS, config, core services, power and brightness, the build, and the privacy scan. Bittergourd's rule is one design per page, and a page covering all the code would be flagged by every change.
- **Process pages describe Bittergourd v0.3.** `working-on-kaps.md` and `running-tests.md` describe a `--fast` pre-push run (pre-push runs the full `verify`), `docs: not-affected` (replaced by the plan's `## Wiki` section), a `commands.build` the manifest doesn't set, and a "design in brief" plan section the template doesn't have. They don't mention `## Wiki`, `covers`, `tests: not-affected`, the `wiring` check or `gourd docs-audit`. `gourd doctor` is described as checking the project's tools; it checks git, node, gh and the repo wiring, while `make doctor` checks the SDK and toolchain.
- **Statements the code contradicts:**
  - `using-kaps.md`: Weather (text) shows today and the next 6 days, not "the next 7 days". Dim in the dark sets its own level from the light sensor (full brightness at 300 lux and above); it doesn't "bring back" the iOS level.
  - `building-on-kaps.md`: the weather snippet calls `kaps_weather_code_text` without `#include "weather_codes.h"`, so it doesn't compile. The Wallpapers and Power screens don't receive `KapsCoreServices`. Adding a settings row means growing the `ROW_*` enum and both branches in `KapsSettingsController.m`, not just adding a row.
  - `how-kaps-works.md`: a wallpaper runs while Kaps is in front and unlocked, even under System or a slot page, not "only while Home is on screen". The diagram says TLS 1.3; Kaps allows 1.2 and 1.3. `getting-started.md` says "TLS 1.3" too.
  - `overview.md`: the tweak links only `redirect.c`, not the whole library; `kaps-fetch` links the library and isn't mentioned. The Makefile target list leaves out `vendor`. The services each wallpaper reads, listed in `wallpapers.c`, are never read by the app. Kaps never shows a secret at all; `kaps_config_mask` has no caller. Code doesn't set mode 700 on `/var/mobile/Library/Kaps/`; the owner's `chmod` does. The night-hours fallback also applies before the sensor's first reading.
  - `running-tests.md`: the toolchain checks skip when either the SDK or the linker is missing, not only when both are. Some build checks run without a toolchain.
  - `connecting-to-the-platform.md`: `ca-file` also comes from `kaps-fetch` with a wrong `--ca` path, or on the Mac without `--ca`.
- **Missing from every page:** the app delegate's role (lifecycle, `dev.kaps.opened`, services and clock start and stop), `version.c` and where the version shows, the screenshot listener (`KapsScreenshot.m`), how to add an app to a slot, `hour_count`/`day_count` on the forecast, the Power defaults (on, on, Lowest 0.1, range 0.02 to 0.6), the 8-server limit on Settings → Network, the full list of network error ids, `kaps-fetch`'s flags and output fields, and the privacy scan's rule names.

## Acceptance criteria

Tick each box once it is met. The plan can only be marked implemented when every box is ticked.

- [x] `gourd docs-audit` passes and lists no uncovered code under `app/`, `lib/kaps/` (tests aside), `config/`, `tweak/`, `tools/` or the `Makefile`.
- [x] `docs/architecture/overview.md` is a map: the system diagram, the code layout and the app's lifecycle, linking one page per design. It covers `app/main.m` and `app/KapsAppDelegate.*`.
- [x] Seven architecture pages exist, each from `.gourd/templates/architecture.md` and each with `covers`: `ipod-takeover.md`, `page-shell.md`, `network-and-tls.md`, `core-services.md`, `power-and-brightness.md`, `build-and-install.md`, `privacy-scan.md`. Together they hold everything the overview held, with the contradictions above fixed.
- [x] Wiki pages that explain code have `covers`: `using-kaps.md`, `building-on-kaps.md`, `connecting-to-the-platform.md`, `building-and-installing.md`, `running-tests.md`, `privacy.md`. Concept pages (`README.md`, `getting-started.md`, `how-kaps-works.md`, `recovery.md`, `working-on-kaps.md`) have none.
- [x] `working-on-kaps.md` and `running-tests.md` describe Bittergourd v0.4.0 as vendored: the plan template's sections, `## Wiki` and `covers`, `tests: not-affected`, what pre-commit, pre-push and `verify --land` run, `gourd doctor` against `make doctor`, and `gourd docs-audit`.
- [x] Every contradiction listed under Findings is fixed on its page.
- [x] `using-kaps.md` gives the Power defaults and range, the Home date line, the Settings Version row, and the 8-server limit and "Last checked" footer on Network.
- [x] `building-on-kaps.md` has a compiling weather snippet, says to loop to `hour_count` and `day_count`, says the wallpaper's service list is informational, describes the settings row change correctly, and has a section on adding an app to a slot.
- [x] `connecting-to-the-platform.md` lists every error id in `lib/kaps/neterr.c` with what to do, and `kaps-fetch`'s flags, output fields and exit codes.
- [x] `privacy.md` names each scan rule and what it lets through.
- [x] Measurements stay, worded as measurements in the present tense, and no page has history phrasing.
- [x] Every page written or changed has been through the humanizer skill, and `gourd verify` passes.

## Test list

Docs only, so no new tests. `gourd docs-audit` and `gourd verify` prove the coverage, links and front-page reachability. Every other criterion is checked by reading the page against the code.

## Wiki

- update `docs/architecture/overview.md`: becomes the map and the app lifecycle; the designs move out.
- create `docs/architecture/ipod-takeover.md`: the SpringBoard tweak, the redirect rule and the Darwin notifications. Covers `tweak/**`, `lib/kaps/redirect.*`.
- create `docs/architecture/page-shell.md`: pages, swipes, slots, Home, the clock and wallpapers. Covers `app/KapsShellController.*`, `app/KapsHomeView.*`, `app/KapsAppPages.*`, `app/KapsPlaceholderView.*`, `app/KapsWallpapers.*`, `lib/kaps/nav.*`, `lib/kaps/slots.*`, `lib/kaps/clock.*`, `lib/kaps/wallpapers.*`, `lib/kaps/forecast_text.*`.
- create `docs/architecture/network-and-tls.md`: the TLS and HTTP stack, errors and `kaps-fetch`. Covers `lib/kaps/buf.*`, `lib/kaps/url.*`, `lib/kaps/http.*`, `lib/kaps/tls.*`, `lib/kaps/https.*`, `lib/kaps/neterr.*`, `app/KapsHTTPS.*`, `lib/mbedtls-config/**`, `tools/kaps-fetch/**`.
- create `docs/architecture/core-services.md`: the registry, the iPod's config, the network and weather services. Covers `lib/kaps/services.*`, `lib/kaps/config.*`, `lib/kaps/openmeteo.*`, `lib/kaps/weather.*`, `lib/kaps/weather_codes.*`, `app/KapsServices.*`, `app/KapsNetworkService.*`, `app/KapsWeatherService.*`, `config/**`.
- create `docs/architecture/power-and-brightness.md`: the charger rule, the light sensor and the fade. Covers `lib/kaps/power.*`, `lib/kaps/brightness.*`, `app/KapsPower.*`, `app/KapsLightSensor.*`.
- create `docs/architecture/build-and-install.md`: the armv6 build, `DEV=1`, install layout, version and screenshot listener. Covers `Makefile`, `app/Info.plist`, `app/Wallpaper.png`, `app/KapsScreenshot.*`, `lib/kaps/version.*`, `tools/kaps-notify/**`, `tools/toolchain/**`.
- create `docs/architecture/privacy-scan.md`: what the scan reads and its rules. Covers `tools/privacy-scan/**`, `.privacy/allow.txt`, `.privacy/local-only.txt`.
- update `docs/wiki/using-kaps.md`: fixes and missing screen details; covers the screen controllers (`app/KapsSystemController.*`, `app/KapsSettingsController.*`, `app/KapsNetworkController.*`, `app/KapsWeatherController.*`, `app/KapsPowerController.*`).
- update `docs/wiki/building-on-kaps.md`: fixes, the slot-app section; covers `app/KapsServices.h`, `app/KapsWallpapers.h`, `app/KapsWeatherService.h`, `app/KapsAppPages.*`, `lib/kaps/services.c`, `lib/kaps/wallpapers.c`, `lib/kaps/slots.c`, `lib/kaps/openmeteo.h`, `lib/kaps/weather.h`.
- update `docs/wiki/connecting-to-the-platform.md`: error ids and `kaps-fetch`; covers `config/kaps.conf.example`, `lib/kaps/config.*`, `lib/kaps/neterr.c`, `tools/kaps-fetch/**`.
- update `docs/wiki/building-and-installing.md`: the CA bundle log lines and `IPOD`; covers `Makefile`.
- update `docs/wiki/running-tests.md`: v0.4.0 checks, the skip rule, the full module list; covers `lib/kaps/tests/check.h`, `lib/kaps/tests/fixture.h`, `tools/net/**`, `tools/toolchain/**`.
- update `docs/wiki/privacy.md`: the scan's rules; covers `tools/privacy-scan/**`, `.privacy/allow.txt`, `.privacy/local-only.txt`.
- update `docs/wiki/working-on-kaps.md`: rewritten for Bittergourd v0.4.0.
- update `docs/wiki/how-kaps-works.md`: the wallpaper and TLS fixes, links to the new architecture pages.
- update `docs/wiki/getting-started.md`: "TLS 1.2 and 1.3".
- keep `docs/wiki/README.md`: it already links every page; the new architecture pages are linked from the overview.
- keep `docs/wiki/recovery.md`: checked against the Makefile and tweak; still true, and it explains no code of its own.

## Out of scope

- Code changes. The audit found dead code (`kaps_config_mask`, `kaps_wallpaper_uses`, `kaps_wallpaper_default_id`) and a Settings screen with its service rows hard-coded. The pages will describe them as they are; changing them is separate work.
- `.gourd/guides/git.md` still mentions `--fast`. That file belongs to Bittergourd and is fixed upstream, not here.
- ADRs: they record past decisions and aren't edited.
