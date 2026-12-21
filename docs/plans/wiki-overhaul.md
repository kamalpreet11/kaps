---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: docs/wiki-overhaul
docs: affected
tests: not-affected
tests_reason: Docs only; no code, build or test file changes.
---

# Wiki overhaul: say what Kaps is and how it works

## Goal

The wiki doesn't tell a reader what Kaps is, what it does today, or how the iPod, the Mac and the platform fit together. `getting-started.md` is about the coding-agent workflow, not about Kaps. This plan rewrites the wiki around what the owner needs: a start page that explains Kaps and links to everything, a plain tour of how it works, how to use it, how to build on it (core services and wallpapers), and how changes are made. The repository README says what Kaps is now.

## Design in brief

- `getting-started.md` becomes the start page: what Kaps is, what works today, the three places it lives (iPod, Mac, platform), the path from nothing to a working iPod, and a map of every page.
- New `how-kaps-works.md`: a plain-language tour with one diagram: the tweak, the app and its pages, core services, wallpapers, the TLS layer, where data lives on the iPod, and what talks to what over the network. It links to the architecture overview for detail.
- New `building-on-kaps.md`: how to read a core service from a wallpaper or app, and the steps to add a wallpaper or a service, with the files to touch.
- New `working-on-kaps.md`: the change loop (branch, plan, tests, docs, verify, commit, PR, merge), taking it out of the start page.
- `using-kaps.md`, `running-tests.md` and `building-and-installing.md` are brought up to date: weather and wallpapers in the tour of the screens, fixtures and the TLS tests in running tests.
- `README.md` says what Kaps is and does, and points at the start page.
- Every page goes through the humanizer skill.

## Acceptance criteria

Tick each box once it is met. The plan can only be marked implemented when every box is ticked.

- [x] `getting-started.md` says in its first paragraph what Kaps is, lists what works today, and links to every other wiki page with one line on when to read it.
- [x] `how-kaps-works.md` explains the tweak, the app, pages, core services, wallpapers, TLS, the iPod's data folders and the network connections, in plain words, with a diagram.
- [x] `building-on-kaps.md` shows how a wallpaper or app reads the weather service, and lists the steps and files for adding a wallpaper and a core service.
- [x] `working-on-kaps.md` describes the change loop from branch to merge, including that PRs are rebase-merged and there is no CI.
- [x] `using-kaps.md`, `running-tests.md` and `building-and-installing.md` match how Kaps works now.
- [x] `README.md` says what Kaps is and does today and links to the start page.
- [x] Every changed page has been through the humanizer skill, and `gourd verify --land` passes.

## Test list

- No code changes. `gourd verify` (privacy scan, docs check) and `gourd docs-check` run over the new pages.
- Owner reads `getting-started.md` and agrees it explains Kaps *(owner)*.

## Docs affected

- `README.md`, every page in `docs/wiki/`.

## Out of scope

- The architecture overview and ADRs, which are current.
- Code changes of any kind.
