---
# The code this design describes. When it changes, gourd verify asks for this page too.
covers:
  - app/KapsShellController.*
  - app/KapsHomeView.*
  - app/KapsAppPages.*
  - app/KapsPlaceholderView.*
  - app/KapsWallpapers.*
  - lib/kaps/nav.*
  - lib/kaps/slots.*
  - lib/kaps/clock.*
  - lib/kaps/wallpapers.*
---

# The page shell, Home and wallpapers

Kaps is one screen of pages around Home, moved between with swipes. `KapsShellController` holds Home and builds each other page the first time it's needed. Which swipe leads where is a C rule in `lib/kaps/nav.c`, and what Home shows is a clock over a wallpaper, a small app picked from a registry in `lib/kaps/wallpapers.c`.

```mermaid
flowchart TB
  HOME[Home: wallpaper + clock]
  HOME -- "swipe down" --> SYS[System]
  HOME -- "swipe up" --> IN[Input: the chat]
  HOME -- "swipe left" --> R[Right app slot: Glance]
  HOME -- "swipe right" --> L[Left app slot: Summon]
```

## Pieces

| Piece | Responsibility | Code |
| --- | --- | --- |
| Shell | Holds Home, builds pages on first use, slides them in and out over Home in 0.3 seconds, and ignores swipes while a page is moving | `app/KapsShellController.m` |
| Navigation rule | Which page a swipe or the Home button leads to, the edge each page slides in from, how long a page stays untouched and where Kaps goes then | `lib/kaps/nav.c` |
| Home | The wallpaper at the back, the time and date on top, redrawn just after each minute starts, on a significant time change and on a locale change | `app/KapsHomeView.m`, `lib/kaps/clock.c` |
| App slots | The app id in each side slot, and the registry of apps | `lib/kaps/slots.c`, `app/KapsAppPages.m` |
| Input | The chat with the agent | `app/KapsChatView.m` ([The chat with the agent](agent-chat.md)) |
| Placeholders | A title and one line of text, for a slot with no app | `app/KapsPlaceholderView.m` |
| Banner | Says the owner has been summoned, over every page | `app/KapsShellController.m` ([Summon](summon.md)) |
| Meeting screen | Covers every page while a meeting is on, and holds the pages still | `app/KapsShellController.m`, `app/KapsMeetingView.m` ([The Glance page](glance.md)) |
| Wallpapers | The registry, the view class for each id, the saved choice and the System → Wallpapers screen | `lib/kaps/wallpapers.c`, `app/KapsWallpapers.m` |

| Swipe from Home | Page | Slides in from |
| --- | --- | --- |
| Up | Input, the chat with the agent | Bottom |
| Down | System | Top |
| Left | Right app slot, Glance | Right |
| Right | Left app slot, Summon | Left |

The opposite swipe, or the Home button, slides the page back out. A side page never leads straight to another side page. Leaving System resets it to its top list.

On Input a swipe counts only when it starts on the title bar, because the messages below it scroll. The shell asks the chat page about each touch before its swipe recognizers see it. A page that closes takes the keyboard with it.

### App slots

Each slot holds an app id. The left one starts as `summon` and the right one as `glance`. `lib/kaps/slots.c` lists the apps Kaps knows, and the first entry is the fallback for an unknown id. There are three: `empty`, titled "No app assigned", `summon` ([Summon](summon.md)) and `glance` ([The Glance page](glance.md)). `+viewForAppId:frame:services:` in `app/KapsAppPages.m` builds the view for an id, and `empty` gets a placeholder that reads "Apps for this slot come later." Nothing on the iPod changes a slot yet.

### The banner

While a summon is active, an orange banner 32 points high lies across the top of the screen, above every page. Home and Summon have room for it. System, Chat and the right slot start below it, so their title bars and swipes stay in reach, and Glance lays its tiles out again in the shorter space. When it comes or goes with one of those open, the page moves with it. It is drawn upright, also when City has turned to landscape.

### Pages that change by themselves

Left alone, Kaps moves between Home and Glance: Home stays 2 minutes and Glance 1. Two minutes on Home is long enough to see the wallpaper's train leave and the next one arrive, since one leaves as each minute turns. Summon and System go back to Home after 2 minutes without a touch, so the iPod never rests on a page someone walked away from. The chat is never left, because an answer may be on its way. Without Glance in the right slot, Home stays put.

`kaps_nav_stay` gives a page's stay in seconds and `kaps_nav_after_stay` the page that follows. The shell keeps one timer for the page showing and starts it again on every move and on every touch: its swipe recognizers are asked about each touch on any page, and that question is where the timer restarts. When the timer ends during a meeting, a slide, with a keyboard up or with Glance's city search open, the shell waits a full stay again. Nothing moves while the iPod is locked, and the wait starts fresh when it wakes.

In developer builds `kaps-notify dev.kaps.stay 6` makes every stay 6 seconds, and `0` puts the real ones back.

### The meeting screen

While a meeting is on, the shell lays `KapsMeetingView` over whatever page is showing, under the banner. Swipes and the Home button do nothing until it goes, and a keyboard that was up is put away. The shell asks the meeting rules whether one is on when the meeting list changes, when Kaps comes to the front, and at the moment the next meeting starts or the block ends, for which it sets one timer. When the block ends the screen fades out and the page underneath is where it was.

### Home

The time is 64-point bold at 120 points down, and the date ("Friday, December 18") is below it at 200 points; together they fill the band from 120 to 230 points. The time follows the locale's 12- or 24-hour format, read through `NSDateFormatter`'s `j` template. The date and time text come from `lib/kaps/clock.c`.

### Wallpapers

A wallpaper is a `UIView` that adopts `KapsWallpaperView` and fills the screen behind the clock. `-setRunning:` turns it on and off with the clock, so it runs while Kaps is in front and unlocked, including while System or a slot page covers Home, and stops when the iPod locks or Kaps leaves the front.

`lib/kaps/wallpapers.c` lists each wallpaper's id, title and the services it reads, its own settings (each a key, a title and a short list of choices, the first being the default) and whether it draws the clock itself. The app reads the ids, titles, settings and the clock flag; the service list is there for people and tests, and nothing in the app reads it. `+viewForId:frame:services:` in `app/KapsWallpapers.m` picks the class for each id and fetches the services that class needs. The choice is saved in Kaps's preferences under the id, and an unknown or missing id falls back to the first entry, Still. Choosing a wallpaper posts `KapsWallpaperDidChangeNotification`, and Home swaps the view. When the wallpaper draws the clock itself, Home hides its own time and date.

A wallpaper with settings gets its own page in System → Wallpapers, where it is chosen and each setting is changed. Each choice is saved per wallpaper under `wallpaper.<id>.<key>`, an unknown saved choice falls back to the setting's default, and a change posts `KapsWallpaperSettingsDidChangeNotification` so the running wallpaper can follow it at once.

Two wallpapers ship:

- **Still** (`still`) shows `Wallpaper.png` from the app bundle.
- **City** (`city`) is a city seen from a balcony, lit for the real time and weather, drawn with OpenGL ES 1.1. It draws its own clock and has two settings: the pet on the balcony and the billboards. [The city wallpaper](city-wallpaper.md) has its design.

## Data

The wallpaper choice and each wallpaper's own settings are the only saved state, in Kaps's `NSUserDefaults`. Slots aren't saved; they start the same at each launch.

## Decisions

- [ADR 0006](../adr/0006-uikit-for-the-shell.md): UIKit for the shell.
