---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: feat/forecast-drawer
tests: affected
---

# City wallpaper: a forecast card that hides behind the city's name

## Goal

The owner doesn't like the City wallpaper's forecast card: the week has no day names and no temperatures, and the card covers more of the scene than it needs to. At rest only a handle with the city's name shows at the bottom of the screen; a tap on it slides the forecast up.

Asked for by the owner on 2026-12-22:

1. Each day of the week says which day it is (Sun, Mon, Tue), starting from today.
2. Each day shows its high and low temperature under its icon.
3. The forecast slides up when asked for, easing in and out; a tap again slides it back, and it slides back by itself after 30 seconds.

The owner's corrections on 2026-12-22, after seeing it on the iPod. The first build kept a skinny card at rest, with the name and the conditions line and a small arrow tab. It looked cramped, so every row got more room and the tab got bigger. The owner then found the skinny card unpolished against the scene and asked for this instead: at rest everything is hidden, and the handle at the bottom of the screen is the city's name.

## Design in brief

- **Shut, only the handle shows.** The handle is a tab of glass standing on the screen's bottom edge with the city's name on it, cut to the name's width. The card itself is under the edge, out of sight.
- **Open, the card has slid up** from under the edge with the tab on its top: the conditions line, a hairline, and the week, per day its name, icon, high and low in the units chosen in Settings. Its size never changes, so sliding only moves it.
- **A touch on the handle** opens and shuts it. On the open card the conditions line counts too.
- **Tapping a day still shows that day** in the scene, with a brighter pill down its column. A touch on the open card starts the 30 seconds again. When the card slides back, the scene goes back to today.
- **Where it stands.** Beside the pet's cushion where that leaves it wide enough (the landscape view); otherwise the screen's width, where, open, it covers the pet until it shuts.
- **Rules are shared.** Where the card, tab and rows sit at any openness, how the slide eases, when it shuts by itself and what a touch picks are scene rules, in `scene.mjs` and `city_scene.c` with the same test cases. What a day says ("Tue", "12°", "4°") is a rule in `forecast_text.c`.

## Acceptance criteria

Tick each box once it is met. The plan can only be marked implemented when every box is ticked.

- [x] Shut, nothing of the card shows but a tab on the screen's bottom edge with the city's name on it, in both views.
- [x] A touch on the tab slides the card up, and the same touch slides it back.
- [x] The slide takes about a third of a second, starting and ending gently, with no jump when it is turned round half way.
- [x] Open, the card shows the conditions line, centred when it fits and scrolling when it doesn't, and each of the seven days with its day name starting from today, its icon, and its high and low in the chosen units; a missing temperature shows "--".
- [x] An open card shuts by itself 30 seconds after the last touch on it.
- [x] A tap on a day of the open card shows that day in the scene; a touch on the week while the card is moving picks no day.
- [x] The tab fits the city's name, with a least width for a thumb and a most that stops short of the card's corners.
- [x] The Mac preview shows the same handle, slide and card, with a sample week.
- [x] On the iPod the handle and the open card look right in both views, and the slide is smooth *(owner)*.

## Test list

Every criterion, UI or not, has at least one test, written before the code.

- Unit: `city scene: shut, only the card's handle shows; open, the card has slid up from under the screen` in `city-sim.test.mjs`, and the same cases in `city_scene_test`, prove where the card and its tab are shut, half way and open, the tab's width for short, long and missing names, the rows' order and paddings, and where the card stands in both views.
- Unit: `city scene: the week slides open and shut with an ease, and shuts by itself after 30 seconds` and `city_scene_test` prove the slide starts and ends gently, takes its time, turns round without a jump, and times out.
- Unit: `city scene: a touch on the handle opens the card, and a tap on a day picks it only when the card is open` and `city_scene_test` prove what a touch picks.
- Unit: `forecast_text_test` proves a day's words: the day name in the city's own time, high and low in both units, "--" for a missing value, never "-0".
- Owner: watch the preview and the iPod.

## Wiki

- update `docs/architecture/city-wallpaper.md`: the handle, the card that slides up, the week's rows and how the iPod draws the slide; the developer stand-in for opening the week.
- keep `docs/architecture/page-shell.md`: it describes the Weather (text) wallpaper's lines, which are unchanged; `forecast_text.c` only gains the words for one day of the City wallpaper's week.

## Out of scope

- Dragging the card open with a finger: it opens and shuts on a tap.
- Hourly forecast, and any change to the conditions line's words.
- A real blur behind the glass on the iPod.
