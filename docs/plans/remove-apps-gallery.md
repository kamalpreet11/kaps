---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: refactor/remove-apps-gallery
tests: not-affected
tests_reason: The System list is a UIKit table with no host test; the change deletes two rows that did nothing, and is checked by building and by a screenshot on the iPod.
---

# System: remove Apps and Gallery

## Goal

The System page lists Apps and Gallery, greyed out with "Coming later". The owner said on 2026-12-26 that neither is needed any more, so both rows go.

## Acceptance criteria

Tick each box once it is met. The plan can only be marked implemented when every box is ticked.

- [x] The System page lists Wallpapers, Settings and Power, and nothing else.
- [x] Each of the three rows still opens its screen.
- [x] No "Coming later" row or the code behind it is left in the System page.
- [x] The wiki describes the System page as it is now.

## Test list

- Build: `make build` compiles the app for the iPod with the two rows gone.
- On the iPod: a screenshot of the System page from a developer build shows the three rows.
- The existing suite (`gourd verify`) stays green.

## Wiki

- update `docs/wiki/using-kaps.md`: the System section lists three rows and no longer mentions "Coming later".
- update `docs/wiki/how-kaps-works.md`: System holds Wallpapers, Settings and Power.

## Out of scope

- The app slots beside Home and the app registry (`lib/kaps/slots.c`, `app/KapsAppPages.m`): Summon uses them.
- The wallpaper gallery in System → Wallpapers.
