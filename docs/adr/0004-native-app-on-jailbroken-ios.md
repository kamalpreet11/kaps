---
status: accepted
date: 2026-12-18
---

# 0004. A native app on a jailbroken iOS 4.2.1

## Context

Kaps runs on an iPod touch 2nd generation (MB531, `iPod2,1`): a 533 MHz ARM11 (armv6) with 128 MB of RAM, a 480×320 screen and OpenGL ES 1.1. Its last iOS is 4.2.1. The owner wants the iPod to boot straight into Kaps, with swipeable pages, a clock and weather now, and an assistant later. The owner also wants to be able to bring the iPod back to stock if anything goes wrong.

This iPod has the old bootrom (`iBoot-240.4`). Its read-only boot code has a known flaw, so DFU mode always works and a jailbreak boots on its own, with no computer needed. A stock restore from Finder works on the owner's Mac (`docs/wiki/recovery.md`).

## Options

1. **Rockbox.** Custom firmware for iPods, but it has never run on any iPod touch.
2. **Linux through openiBoot.** Partial support for this model; the project stopped in 2012. No working Wi-Fi or touch is likely without months of driver work.
3. **A web app in Mobile Safari.** No jailbreak needed, but it can't boot into itself, can't take over the Home button, and iOS 4's Safari can't reach most modern HTTPS sites or run modern JavaScript.
4. **Jailbreak and a native app.** A UIKit app built for armv6, plus a MobileSubstrate tweak for SpringBoard that makes Kaps the first thing on screen and the place the Home button returns to. It uses the iPod's real frameworks, sensors and Wi-Fi.

## Decision

Option 4. The iPod runs iOS 4.2.1 jailbroken with Legacy iOS Kit's "Jailbreak Device" option (untethered), with OpenSSH and MobileSubstrate from Cydia. Kaps is a native Objective-C and C app for armv6, installed over SSH. A SpringBoard tweak will handle booting into Kaps and the Home button.

## Consequences

- Kaps gets UIKit, the accelerometer, the ambient light sensor and Wi-Fi as iOS 4.2 offers them, and nothing newer. There is no `NSJSONSerialization` (it arrived in iOS 5), so Kaps bundles its own JSON parsing, and HTTPS needs a bundled TLS library when the assistant work starts.
- Building needs an armv6 toolchain, which current Apple tools no longer provide. ADR 0005 covers it.
- The jailbreak tools run on the owner's machine, never from this repository, and the owner runs them. The Legacy iOS Kit folder lives in `tools/` but git ignores it, and the privacy scan fails if any of it becomes committable.
- Recovery is a Finder restore from DFU mode, which wipes the iPod back to stock 4.2.1. Running it once before the jailbreak proved it works.
- Escape hatches for the boot tweak have to avoid holding Home at power-on, which enters recovery mode. MobileSubstrate's safe mode and a Settings entry in Kaps are the planned ways out.
