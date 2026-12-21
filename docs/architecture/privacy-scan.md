---
# The code this design describes. When it changes, gourd verify asks for this page too.
covers:
  - tools/privacy-scan/**
  - .privacy/allow.txt
  - .privacy/local-only.txt
---

# The privacy scan

Kaps is written to be public, so personal data and secrets must never reach a commit. `tools/privacy-scan/scan.mjs` reads everything git would commit or has committed and fails on anything that looks personal. It is plain Node with no dependencies, its tests use `node --test`, and it runs inside `commands.test`, so `gourd verify` and the pre-push hook stop a push that would leak.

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

## Pieces

| Piece | Responsibility | Code |
| --- | --- | --- |
| Pattern rules | One regular expression per kind of personal data, each with an optional test that lets documentation values through | `tools/privacy-scan/scan.mjs` (`RULES`) |
| Local terms | The contributor's own words to refuse (name, Wi-Fi name, device ids), matched ignoring case; terms under 3 characters are skipped | `.privacy/local-terms.txt`, git-ignored |
| Identity check | Author, committer and configured emails must be noreply or documentation addresses, except for commits listed in `.privacy/allow.txt` | `scan.mjs` (`checkIdentity`) |
| Local-only paths | `.gitignore`-style patterns for third-party tools, SDKs and device data. Any file git would commit that matches is a finding, even one forced past `.gitignore` with `git add -f`, and its contents aren't scanned | `.privacy/local-only.txt` |
| Tests | The rules, the allowances and the repository scan | `tools/privacy-scan/scan.test.mjs` |

Each text is checked line by line. The rules are `private-key`, `api-key`, `email`, `home-path`, `tailnet`, `ipv4`, `mac`, `udid`, `udid-legacy`, `ecid`, `serial`, `phone` and `local-term`, and the file-level ones are `identity`, `terms-file` and `local-only`. [Keeping personal data out of the repo](../wiki/privacy.md) says what each one catches, what it lets through, and how to fix a finding.

Files over 2 MB and binary files are skipped. Reports show the rule, where it was found and a masked preview, never the matched value.

## Data

`.privacy/local-only.txt` lists the Legacy iOS Kit folder, restore images (`*.ipsw`), SHSH blobs (`*.shsh`, `*.shsh2`), Apple SDKs and Xcode downloads (`tools/sdk/`, `*.dmg`, `*.xip`), and `tools/vendor/`. Each is also in `.gitignore`. `.privacy/allow.txt` holds `commit <sha>` lines; today it lists the scaffold commit, made before the scan existed.

`node tools/privacy-scan/scan.mjs [repo]` scans the current repository or the one given. It exits with 0 when clean, 1 on findings, and 2 when the path isn't a git repository.

## Decisions

- [ADR 0003](../adr/0003-privacy-scan.md): the privacy scan.
