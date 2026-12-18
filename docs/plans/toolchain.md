---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: feat/toolchain
docs: affected
tests: affected
---

# Toolchain spike: from a blank iPod to "hello world"

## Goal

Prove that this Apple Silicon Mac can build a native app for the iPod touch 2G and install it over SSH, with a recovery path that is tested first. This is the first step of the Kaps foundation milestone. If both toolchain routes fail after two working sessions, this plan is rejected and the owner decides what comes next.

Steps marked *(owner)* need the owner's hands: device buttons, passwords, Apple ID downloads and the jailbreak tool.

## Acceptance criteria

Tick each box once it is met. The plan can only be marked implemented when every box is ticked.

- [x] The stock `iPod2,1_4.2.1_8C148_Restore.ipsw` is stored outside the repo, its SHA-1 matches the published value, and Apple's signing status for it was checked the same day.
- [x] The iPod has entered and left DFU mode once on purpose *(owner)*, and a stock 4.2.1 restore on this Mac succeeded and booted.
- [x] `docs/wiki/recovery.md` lists the exact steps that worked: the tools, versions, button timings and how to get out of each mode.
- [x] The iPod runs a jailbroken 4.2.1 from Legacy iOS Kit *(owner)*. It boots to the home screen with no computer attached, and has OpenSSH and MobileSubstrate.
- [x] The iPod is on a 2.4 GHz WPA2 (or older) Wi-Fi network. The root and `mobile` passwords are changed *(owner)*. `ssh kaps-ipod true` from this Mac succeeds with key login and no password prompt. The host alias and the legacy algorithm settings live in the owner's `~/.ssh/config`, and the wiki shows them with a documentation IP.
- [x] `make build` on this Mac produces `build/Kaps.app`. Its executable is a Mach-O for armv6 with a minimum iOS version of 4.2 or lower and an `ldid` code signature, and its `Info.plist` lints clean.
- [x] `make build` also links an empty armv6 dynamic library, which proves the toolchain can build the SpringBoard tweak later.
- [x] The SDK and any toolchain binaries live in the project folder under the git-ignored `tools/sdk/` (listed in `.privacy/local-only.txt`), at paths set in a git-ignored `toolchain.local.mk`. `make doctor` names anything missing and how to get it. `build/`, `*.ipsw` and SDK folders are git-ignored.
- [x] `make install` copies `Kaps.app` over SSH to `/var/kaps/Kaps.app` on the data partition (the system partition is full), links it as `/Applications/Kaps.app` and runs `uicache`. Tapping the Kaps icon on the iPod shows a full-screen UIKit label reading "Hello from Kaps".
- [x] `make test` compiles a small shared C library and its tests for the Mac and runs them. The same library is linked into the armv6 app, and `commands.test` in `.gourd/manifest.yaml` runs `make test`.
- [x] ADRs record the platform choice (jailbreak plus a native app) and the toolchain route the spike settled on, including the routes that failed.
- [x] Legacy iOS Kit lives in the project folder at `tools/Legacy-iOS-Kit*/` and is git-ignored, as are `*.ipsw`, `*.shsh` and `*.shsh2`. `.privacy/local-only.txt` lists the same paths, and the privacy scan fails if git would commit a matching file, even one added with `git add -f`. The scan also flags ECIDs and UDIDs shown as USB serial numbers.

## Test list

Every criterion, UI or not, has at least one test, written before the code.

- Integration: `build produces an armv6 executable with min iOS <= 4.2` (`tools/toolchain/build.test.mjs` runs `make build` and reads the Mach-O with `otool` and `lipo`) proves criterion 6.
- Integration: `build output carries a code signature and a valid Info.plist` proves criterion 6.
- Integration: `build links an armv6 dylib` proves criterion 7.
- Integration: `make doctor reports a missing SDK path` (run with a temporary config that points nowhere) proves criterion 8.
- Integration: `git check-ignore covers build/, *.ipsw, toolchain.local.mk and the SDK folder` proves criterion 8.
- Unit: `kaps_version_string returns the version from the build` (C, run by `make test`) proves criterion 10. It is the first host-tested logic and sets the pattern for the foundation's tests.
- Integration: `make install dry run targets kaps-ipod and runs uicache` (`make -n install`) proves the command half of criterion 9.
- Unit: `kaps_version_string returns the version from the build` lives in `lib/kaps/tests/version_test.c`; the Node tests live in `tools/toolchain/build.test.mjs`.
- Manual, recorded in the PR: criteria 1 to 5 and the on-device half of criterion 9, with each step's output or a photo of the screen.
- Criterion 11 is documentation, checked by `gourd verify`'s docs gate.
- Unit: `scanText flags an ECID in hex or decimal` and `scanText flags a 40-character UDID shown as a USB serial number` (`tools/privacy-scan/scan.test.mjs`) prove the new rules in criterion 12.
- Integration: `scanRepo fails when git would commit a local-only path` (a throwaway repository, including `git add -f`) proves the guard in criterion 12.
- Integration: `this repository keeps device data and the jailbreak kit out of git` (`git check-ignore` plus `.privacy/local-only.txt`) proves the ignore rules in criterion 12.

## Docs affected

- `docs/adr/0004-native-app-on-jailbroken-ios.md`: why a jailbroken native app over Rockbox, Linux and a web app.
- `docs/adr/0005-armv6-toolchain.md`: the route that worked and the ones that didn't.
- `docs/wiki/recovery.md`: restoring the iPod, DFU and recovery mode, the IPSW and its checksum.
- `docs/wiki/building-and-installing.md`: getting the SDK, `toolchain.local.mk`, the SSH config, and the `make` targets.
- `docs/wiki/running-tests.md`: `make test` joins the test command.
- `docs/architecture/overview.md`: the app, the shared C library and the build pipeline.
- `.gitignore`: `docs/superpowers/` (local design notes) stays out of the repo, and so do the Legacy iOS Kit folder, restore images and SHSH blobs.
- `docs/wiki/privacy.md`: local-only paths, the `local-only` finding, ECIDs, and listing the iPod's identifiers as local terms.
- `docs/architecture/overview.md`: the privacy scan reads `.privacy/local-only.txt` and checks ECIDs.

## Out of scope

- Anything else from the foundation: booting into Kaps, the SpringBoard tweak, pages, swipes, weather, power and dimming. These come in the next plan, written after this one passes.
- TLS, MQTT, n8n and the agent.
- Theos, unless it turns out to save work on top of the route that works.
- Committing any Apple SDK, IPSW or jailbreak tool to the repo.
