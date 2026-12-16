# Architecture overview

Kaps will be a personal AI assistant running on an old iPod touch. The assistant has no code yet; its parts and how they connect go here once its first task picks a design, with the decisions in `docs/adr/`.

The only code is repository tooling in `tools/`.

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
  S --> R{Findings?}
  R -- none --> P[exit 0]
  R -- some --> F[masked report, exit 1]
```

Each text is checked line by line against pattern rules (emails, private keys, API key formats, home paths, Tailscale hostnames, IPv4 and MAC addresses, Apple UDIDs and serial numbers, phone numbers) and against the contributor's local terms. Documentation values such as `example.com`, noreply addresses and the RFC 5737 address ranges pass. Identities must be noreply or documentation addresses, except for commits listed in `.privacy/allow.txt`. Reports show a masked preview, never the matched value.
