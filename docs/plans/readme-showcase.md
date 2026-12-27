---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: docs/readme-showcase
tests: not-affected
tests_reason: The change is pictures and the README's words; no code or behaviour changes.
---

# A README that shows what Kaps is

## Goal

Someone who lands on the repository sees at once what Kaps is: a desk helper made from an old iPod touch. The README shows every screen in pictures and sells Kaps through what it does, and leaves the technical detail to the docs.

## Acceptance criteria

- [x] `docs/screenshots/` holds pictures taken from the iPod: the wallpaper in several weathers and times of day, Glance upright and on its side, the meeting countdown, the meeting screen, Summon, a real answer from the agent, and System.
- [x] The README opens with what Kaps is, a mini desk agent, and shows the screens feature by feature in plain words, with no hardware talk.
- [x] The README keeps one short pointer to the docs for people who want to build it.
- [x] No picture shows a Wi-Fi name, an address or a private host name. The owner's picture, name and weather city show, and so does one question he asked the agent.

## Test list

- None: there is no behaviour to test. `gourd verify` runs the privacy scan over the README.

## Wiki

- update `docs/wiki/privacy.md`: the owner's own picture and name in the screenshots are there by his choice.

## Out of scope

- Changing any screen.
- The screens inside System (Wallpapers, Settings, Weather, Power): they need taps on the iPod. Network is left out because it lists server names.
- The phone app's screens.
