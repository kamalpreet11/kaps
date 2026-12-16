---
status: accepted
date: 2026-12-16
---

# 0003. A home-grown privacy scan as the test command

## Context

Kaps is a public repository from its first commit. It will be a personal assistant on an old iPod touch, so the material that passes through a contributor's hands is personal by nature: their name and email, home paths, Wi-Fi and Tailscale hostnames, IP and MAC addresses, the device's UDID and serial number, and API keys for the services the assistant calls. Anything that reaches GitHub stays readable, even after a force-push, through the commit's SHA and the repository's event feed.

The scaffold commit already went out with the owner's personal email as author. The owner chose to leave that commit as it is and to stop it happening again.

## Options

1. **gitleaks.** Mature and well-maintained, with good coverage of API key formats. It doesn't look for personal data such as names, home paths or hostnames, and every contributor has to install a binary.
2. **gitleaks plus a script for personal data.** The most coverage, at the cost of two tools and the install.
3. **A small Node script with no dependencies.** Node is already required by the harness, so there is nothing to install. It covers the common key formats, personal data patterns, commit identities and a per-contributor list of personal terms. The rules are ours to maintain.

## Decision

Option 3. `tools/privacy-scan/scan.mjs` scans the working tree, every blob reachable from `HEAD`, commit messages, and author, committer and configured emails. It runs as part of `commands.test`, so `gourd verify` and the pre-push hook block a push that would leak. Its tests use Node's built-in test runner (`node --test`), which is the tooling stack until the assistant's own stack is chosen.

## Consequences

- A leak is caught before it leaves the machine, as long as the hooks are on (`gourd sync`).
- Contributors commit with a GitHub noreply email; the scan fails on any other.
- Each contributor can list personal terms in the git-ignored `.privacy/local-terms.txt`. The scan fails if that file is ever committable.
- Findings print a masked preview, never the value, so a public CI log can't repeat a leak.
- We maintain the rules. When a new service's key format matters, it gets a rule and a test.
- A leak committed locally still needs rewriting out of local history before the push goes through.
- Images and audio are not inspected. Photos with GPS metadata need checking by hand until a rule exists.
