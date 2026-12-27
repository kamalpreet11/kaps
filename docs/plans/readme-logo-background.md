---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: fix/readme-logo-background
tests: not-affected
tests_reason: Only a picture's background and its width in the README change; the logo tests already check that the picture is square and opens the README.
---

# The README logo without its dark background

## Goal

The logo at the top of the README sat on a dark rounded square. The owner wants only the gadget there, with nothing behind it, so it sits on the page itself in GitHub's light and dark themes.

## Acceptance criteria

- [x] `docs/logo.png` is the gadget alone on a transparent background, with a clean outline on a white page and on a dark one.
- [x] The README still opens with it, at about the size the gadget had before.

## Test list

- None new: the change is a picture's look. `the logo is a square picture and the README opens with it` in `tools/logo/logo.test.mjs` still covers the file and the README.

## Wiki

- none: no page describes the README's logo picture.

## Out of scope

- The app icons on the iPod and the phone, which keep their dark ground.
- `assets/logo.png`, the square master.
