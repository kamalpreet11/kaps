---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: chore/privacy-guardrails
docs: affected
tests: affected
---

# Privacy guardrails

## Goal

Kaps is public from day one. Nothing personal or secret (emails, names, home paths, hostnames, device IDs, keys) should reach GitHub, and a push that would leak one is blocked before it leaves the machine.

## Acceptance criteria

- [x] `node tools/privacy-scan/scan.mjs` exits non-zero and names the file and line when a tracked file, an untracked file that is not ignored, or any blob in history reachable from `HEAD` contains: a personal email address, a private key block, a known API key or token format, a home-directory path with a real username, a Tailscale `*.ts.net` hostname, a non-documentation IPv4 address, a MAC address, an Apple device UDID or serial number, or a phone number in international format.
- [x] Documentation values pass: `example.com`/`.org`/`.net` emails, `noreply` addresses, GitHub noreply addresses, `git@` SSH URLs, `127.0.0.1`, `0.0.0.0`, the RFC 5737 ranges, placeholder home paths (`/Users/you`, `/home/user`), and 40-hex git SHAs that aren't labelled as a UDID.
- [x] Each line in the git-ignored `.privacy/local-terms.txt` is matched case-insensitively, so a contributor can list their own name, email, Wi-Fi name or hostname without committing it. The scan fails if that file is tracked or not ignored.
- [x] Every commit reachable from `HEAD` must have a noreply or documentation author and committer email, and so must the configured `git config user.email`. Commits listed in `.privacy/allow.txt` are exempt from the identity check only.
- [x] Findings never print the matched value in full: the output shows the rule, the place and a masked preview, so a public CI log can't repeat the leak.
- [x] `commands.test` in `.gourd/manifest.yaml` runs the scanner's tests and the scan, so `gourd verify` and the pre-push hook fail on a leak.
- [x] `.gitignore` covers iOS signing material, Xcode user data, local databases, crash logs and `.privacy/local-terms.txt`.
- [x] The repository as it stands passes the scan, with the scaffold commit `7e9f73b` allowlisted for its author email.

## Test list

- Unit: `scanText flags <rule>` for each rule above proves criterion 1.
- Unit: `scanText passes documentation values` proves criterion 2.
- Unit: `scanText flags local terms case-insensitively` and integration: `scanRepo fails when the local terms file is not ignored` prove criterion 3.
- Unit: `checkIdentity flags personal emails`, `checkIdentity skips allowlisted commits` prove criterion 4.
- Unit: `mask hides the matched value` proves criterion 5.
- Integration: `scan of a temporary git repo fails on a leaked file, a leak deleted in a later commit, and a personal author email` proves criteria 1 and 4 end to end.
- Integration: `scan of this repository passes` proves criterion 8.
- Criteria 6 and 7 are configuration, checked by running `gourd verify` and `git check-ignore` once.

## Docs affected

- `docs/adr/0003-privacy-scan.md`: why a home-grown scanner, run as the test command.
- `docs/wiki/privacy.md`: the rules for contributors, the local terms file, and what to do when the scan fails.
- `docs/wiki/running-tests.md`: the test command now exists.
- `docs/architecture/overview.md`: the scanner is the first code in the repo.
- `README.md`: a short privacy note pointing at the wiki page.

## Out of scope

- Rewriting the scaffold commit's author email. It is already public, and the owner chose to leave it.
- GitHub settings (email privacy, secret scanning, push protection), CI workflows and a `SECURITY.md`. They need the owner's decisions and are listed as follow-ups.
- Image metadata (EXIF GPS) and audio content checks.
- Runtime privacy of the assistant itself. That belongs with the assistant's first design.
