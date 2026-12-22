---
# The code this page explains. When it changes, gourd verify asks for this page too.
covers:
  - Makefile
---

# Building and installing Kaps

How to set up a Mac to build Kaps for the iPod and install it over SSH. The iPod has to be jailbroken with OpenSSH first; [Recovering the iPod](recovery.md) covers getting it back to stock if something goes wrong. Why the toolchain looks like this is in [ADR 0005](../adr/0005-armv6-toolchain.md).

## What you need

| Piece | Where it comes from | Where it lives |
| --- | --- | --- |
| Apple clang | The installed Xcode (`xcrun clang`) | System |
| iOS 5.1 SDK, with armv6 libraries | Xcode 4.4.1, extracted with `make sdk` | `tools/sdk/iPhoneOS5.1.sdk` |
| armv6 linker, `ld64-957.1` | cctools-port, built with `make toolchain` | `tools/sdk/toolchain/` |
| `ldid` for fake code signing | `brew install ldid` | Homebrew |
| `iproxy` for the USB tunnel | `brew install libimobiledevice` | Homebrew |
| Mbed TLS 4.1 with TF-PSA-Crypto | Fetched by `make vendor`, checked against the SHA-256 in the Makefile | `tools/vendor/mbedtls-<version>/` |
| Mozilla CA bundle, as curl publishes it | Fetched by `make vendor`, checked the same way | `tools/vendor/cacert-<date>.pem` |
| OpenSSL 3.4 or newer, for the TLS tests | `brew install openssl` | Homebrew |

Everything under `tools/sdk/` and `tools/vendor/` stays on your machine. Git ignores both, and the privacy scan fails if any of it becomes committable: Apple's licence forbids sharing the SDK, and the Mbed TLS sources carry test keys. Why Kaps brings its own TLS is in [ADR 0007](../adr/0007-modern-tls-with-mbed-tls.md).

## Set up the Mac

1. Sign in at `https://developer.apple.com/download/all/` with an Apple ID (a free account works), download **Xcode 4.4.1** (about 1.9 GB), and save it as `tools/sdk/Xcode_4.4.1.dmg`. Don't install it; it won't run on a current Mac.
2. Extract the SDK. This mounts the image read-only and copies the SDK out:

   ```bash
   make sdk
   ```

3. Build the linker from the pinned cctools-port commit. It takes about a minute:

   ```bash
   make toolchain
   ```

4. Install the signer, the USB tools and a current OpenSSL for the tests:

   ```bash
   brew install ldid libimobiledevice openssl
   ```

5. Fetch Mbed TLS and the CA bundle. `make build` and `make test` also fetch them when they're missing:

   ```bash
   make vendor
   ```

6. Check everything is in place:

   ```bash
   make doctor
   ```

   Each line reads `ok` or `missing`, and a missing piece comes with how to get it.

To keep the SDK or linker somewhere else, set `SDK` or `TOOLCHAIN` in a `toolchain.local.mk` file at the repo root, or on the command line. Git ignores that file. `IPOD` names the SSH host to install to, `kaps-ipod` by default.

## Connect to the iPod

The iPod runs OpenSSH 6.7, which needs two settings a current Mac turns off: `ssh-rsa` host keys and, for copying files, the old scp protocol (`scp -O`). The Makefile passes `-O`; the host key setting goes in `~/.ssh/config`.

Over USB, `iproxy 2222:22` forwards local port 2222 to the iPod's SSH, and `make install` starts it if nothing is listening there. Add this to `~/.ssh/config`:

```
Host kaps-ipod
  HostName localhost
  Port 2222
  User root
  IdentityFile ~/.ssh/kaps_ipod
  IdentitiesOnly yes
  HostKeyAlgorithms +ssh-rsa
  WarnWeakCrypto no-pq-kex
```

Over Wi-Fi, use the iPod's address instead (Settings → Wi-Fi → the blue arrow next to your network), drop the `Port` line and set `TUNNEL_PORT=` when you run `make install`. For example, with `HostName 192.0.2.40`. Reserve that address for the iPod on your router so it doesn't change.

The iPod only joins 2.4 GHz networks with WPA2 or older security.

### First login

A fresh jailbreak has the publicly known password `alpine` for both `root` and `mobile`. Change both, and install a key, before anything else:

1. `ssh-keygen -t ed25519 -f ~/.ssh/kaps_ipod -C kaps-ipod`, with an empty passphrase so builds can install without a prompt. The key only opens the iPod.
2. `ssh -p 2222 -o HostKeyAlgorithms=+ssh-rsa root@localhost`, log in with `alpine`, run `passwd` and then `passwd mobile`, and `exit`.
3. `ssh-copy-id -i ~/.ssh/kaps_ipod.pub -p 2222 -o HostKeyAlgorithms=+ssh-rsa root@localhost`, with the new root password.
4. `ssh kaps-ipod true` should now return with no password prompt.

The first connection after a jailbreak takes a minute or so while the iPod generates its host keys.

## Build, test and install

| Command | What it does |
| --- | --- |
| `make build` | Runs `make doctor`, then builds `build/Kaps.app` (armv6, minimum iOS 4.2, signed with `ldid`, with Mbed TLS linked in and `cacert.pem` in the bundle), the SpringBoard tweak `build/KapsTweak.dylib` with its filter `build/KapsTweak.plist`, and the `build/kaps-notify` and `build/kaps-fetch` helpers. This is the default target. |
| `make test` | Builds the shared C library, Mbed TLS and their tests for the Mac and runs them, and builds `build/host/kaps-fetch` for the TLS tests |
| `make vendor` | Fetches the pinned Mbed TLS release and CA bundle into `tools/vendor/` and checks their checksums |
| `make install` | Builds, copies everything to `/var/kaps/` on the iPod (the helpers to `/var/kaps/bin/`), links the app into `/Applications` and the tweak into `/Library/MobileSubstrate/DynamicLibraries`, runs `uicache`, and restarts SpringBoard |
| `make reload` | Builds and swaps the app on the iPod without restarting SpringBoard, so the iPod stays unlocked. Needs a `DEV=1` install, and doesn't replace the tweak |
| `make uninstall` | Removes Kaps, its tweak and `/var/kaps/` from the iPod and restarts SpringBoard to stock |
| `make screenshot` | Asks Kaps for a picture of the screen and copies it to `build/screenshot.png`. Kaps has to be in front, from a `DEV=1` install |
| `make clean` | Deletes `build/` |

### Developer builds

`make build DEV=1` and `make install DEV=1` add developer aids to Kaps: the screenshot listener that `make screenshot` uses, and a way for `make reload` to open Kaps again after swapping the app. They build into `build/dev/`, apart from everyday builds in `build/`. Any program on the iPod can ask the listener for a screenshot, so everyday installs leave it out. A `DEV=1` app carries a `DevTools` file in its bundle, and `make screenshot` stops with a message if the installed Kaps doesn't have it. The picture is saved in `/var/mobile/Library/Caches/`, which a computer can't read over USB, and `make screenshot` copies it over SSH.

Everything lives on the data partition because the iPod's system partition is full. `/Applications/Kaps.app`, `KapsTweak.dylib` and `KapsTweak.plist` are links into `/var/kaps/`, which SpringBoard and MobileSubstrate follow like normal files.

After `make install` restarts SpringBoard, the iPod shows the lock screen; unlock it and Kaps opens. The ways out of Kaps are in [Recovering the iPod](recovery.md).

Kaps reads its endpoints and client certificate from `/var/mobile/Library/Kaps/` on the iPod, which no install touches. Setting that folder up is in [Connecting Kaps to the platform](connecting-to-the-platform.md).

The app logs `Kaps <version> started` when it launches, and the tweak logs `KapsTweak loaded` when SpringBoard starts. If the app logs that the CA bundle is missing, run `make install` again; if it logs that the bundle is over a year old, move `CA_BUNDLE_DATE`, `CA_BUNDLE_TIME` and `CA_BUNDLE_SHA256` in the `Makefile` to a newer bundle from curl and rebuild. To watch the iPod's log over USB, run `idevicesyslog`.

The design behind the build is in [Build and install](../architecture/build-and-install.md).
