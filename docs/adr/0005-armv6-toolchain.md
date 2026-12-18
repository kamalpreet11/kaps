---
status: accepted
date: 2026-12-18
---

# 0005. Build armv6 with Apple clang, the iOS 5.1 SDK and a cctools-port ld64

## Context

ADR 0004 makes Kaps a native app for an armv6 iPod on iOS 4.2.1. The build machine is an Apple Silicon Mac on macOS 27 with Xcode installed. Its clang still compiles armv6 objects (`-target armv6-apple-ios4.2`), but Apple's linker refuses them ("linking for armv6 is no longer supported"). Apple Silicon can't virtualize the Intel macOS that old Xcode versions need. The owner wants a toolchain that keeps working after future macOS updates.

Linking also needs an SDK with armv6 libraries. Xcode 4.4.1 is the last release whose iOS SDK (5.1) still includes them, and Apple still offers it to download with an Apple ID.

## Options

1. **LLVM's linker (`ld64.lld`).** Installs from Homebrew. It refuses every 32-bit ARM architecture (`armv6`, `armv7` and the rest); its Mach-O port no longer supports them.
2. **Xcode 4.4.1's own `ld`, run under Rosetta.** The linker that shipped with the SDK, and its libraries still exist on macOS 27. It's an Intel program, and Apple has said macOS 27 is the last release with full Rosetta, so this route probably breaks at the next major update.
3. **`ld64` from cctools-port, built from source.** A port of Apple's open-source linker that still enables armv6 (`SUPPORT_ARCH_armv6`). It builds as a native arm64 program in about a minute with what macOS already has: no Rosetta, no TAPI library (the 5.1 SDK uses real `.dylib` stubs), no extra Homebrew packages.
4. **A Linux container with the same toolchain.** Works, but adds Docker and file sharing to every build for no gain over option 3.

## Decision

Option 3. Apple clang from the installed Xcode compiles. `ld64-957.1` from cctools-port, pinned to commit `7c795a0577400813459beed403ac1399197cd9a5`, links against `iPhoneOS5.1.sdk`. Homebrew's `ldid` signs. `make toolchain` rebuilds the linker from that commit, and `make sdk` extracts the SDK from the Xcode 4.4.1 image. Both land in `tools/sdk/`, which git ignores and `.privacy/local-only.txt` protects, because Apple's licence forbids redistributing the SDK.

## Consequences

- Builds run natively on Apple Silicon and don't depend on Rosetta. A C program, a UIKit app and a dylib all link for armv6 with minimum iOS 4.2, and the app runs on the iPod.
- Each new machine needs three manual setup steps: an Apple ID download of Xcode 4.4.1, `make sdk` and `make toolchain`. `make doctor` names whatever is missing.
- We depend on cctools-port keeping armv6. Pinning a commit protects us from upstream changes, and a newer Xcode clang dropping armv6 output would show up in the build tests.
- Kaps uses manual reference counting: ARC on iOS 4 needs a support library that modern clang no longer ships.
- The iPod's system partition is full (1.8 MB free), so `make install` puts the app in `/var/kaps/Kaps.app` on the data partition and links it from `/Applications`. SpringBoard and `uicache` accept the link.
- The iPod's OpenSSH 6.7 needs `ssh-rsa` host keys allowed and `scp -O` (the old scp protocol); the `kaps-ipod` SSH alias and the Makefile handle both.
