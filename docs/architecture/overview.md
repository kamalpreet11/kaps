# Architecture overview

Kaps will be a personal AI assistant running on an old iPod touch 2nd generation (armv6, iOS 4.2.1, jailbroken). For now it is a native app that shows one label, plus the toolchain that builds it and installs it over SSH ([ADR 0004](../adr/0004-native-app-on-jailbroken-ios.md), [ADR 0005](../adr/0005-armv6-toolchain.md)).

## Code layout

| Path | What it is |
| --- | --- |
| `app/` | The UIKit app: `main.m`, `KapsAppDelegate`, and the `Info.plist` template. Objective-C with manual reference counting |
| `lib/kaps/` | The shared C library. It builds for the iPod, linked into the app, and for the Mac, where `lib/kaps/tests/` tests it |
| `tweak/` | The SpringBoard tweak, a placeholder dylib for now |
| `Makefile` | `doctor`, `sdk`, `toolchain`, `build`, `test`, `install` and `clean` |
| `tools/toolchain/` | Node tests for the build output and the Makefile |
| `tools/privacy-scan/` | The privacy scan |
| `tools/sdk/`, `tools/Legacy-iOS-Kit*/` | Apple's SDK, the built linker and the jailbreak tool. They stay on the owner's machine: git ignores them and the privacy scan refuses to let them be committed |

## Build and install

```mermaid
flowchart LR
  SRC[app/, lib/kaps/, tweak/] --> CC[xcrun clang, armv6, iOS 4.2]
  SDK[tools/sdk/iPhoneOS5.1.sdk] --> CC
  CC --> LD[cctools-port ld64]
  SDK --> LD
  LD --> SIGN[ldid -S]
  SIGN --> OUT[build/Kaps.app, build/KapsTweak.dylib]
  OUT -- scp -O over the USB tunnel --> IPOD["/var/kaps/Kaps.app on the iPod"]
  IPOD --> LINK["/Applications/Kaps.app link, uicache"]
```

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
