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
  - lib/kaps/forecast_text.*
---

# The page shell, Home and wallpapers

Kaps is one screen of pages around Home, moved between with swipes. `KapsShellController` holds Home and builds each other page the first time it's needed. Which swipe leads where is a C rule in `lib/kaps/nav.c`, and what Home shows is a clock over a wallpaper, a small app picked from a registry in `lib/kaps/wallpapers.c`.

```mermaid
flowchart TB
  HOME[Home: wallpaper + clock]
  HOME -- "swipe down" --> SYS[System]
  HOME -- "swipe up" --> IN[Input, placeholder]
  HOME -- "swipe left" --> R[Right app slot]
  HOME -- "swipe right" --> L[Left app slot]
```

## Pieces

| Piece | Responsibility | Code |
| --- | --- | --- |
| Shell | Holds Home, builds pages on first use, slides them in and out over Home in 0.3 seconds, and ignores swipes while a page is moving | `app/KapsShellController.m` |
| Navigation rule | Which page a swipe or the Home button leads to, and the edge each page slides in from | `lib/kaps/nav.c` |
| Home | The wallpaper at the back, the time and date on top, redrawn just after each minute starts, on a significant time change and on a locale change | `app/KapsHomeView.m`, `lib/kaps/clock.c` |
| App slots | The app id in each side slot, and the registry of apps | `lib/kaps/slots.c`, `app/KapsAppPages.m` |
| Placeholders | A title and one line of text, for Input and for slots with no app | `app/KapsPlaceholderView.m` |
| Wallpapers | The registry, the view class for each id, the saved choice and the System → Wallpapers screen | `lib/kaps/wallpapers.c`, `app/KapsWallpapers.m` |
| Weather (text) lines | The text the Weather (text) wallpaper shows, worked out from a forecast | `lib/kaps/forecast_text.c` |

| Swipe from Home | Page | Slides in from |
| --- | --- | --- |
| Up | Input, a reserved placeholder | Bottom |
| Down | System | Top |
| Left | Right app slot | Right |
| Right | Left app slot | Left |

The opposite swipe, or the Home button, slides the page back out. A side page never leads straight to another side page. Leaving System resets it to its top list.

### App slots

Each slot holds an app id, and both start as `empty`. `lib/kaps/slots.c` lists the apps Kaps knows, and the first entry is the fallback for an unknown id. The only app is `empty`, titled "No app assigned". `+viewForAppId:frame:` in `app/KapsAppPages.m` builds the view for an id; today every id gets a placeholder that reads "Apps for this slot come later." Nothing on the iPod changes a slot yet.

### Home

The time is 64-point bold at 120 points down, and the date ("Friday, December 18") is below it at 200 points; together they fill the band from 120 to 230 points. The time follows the locale's 12- or 24-hour format, read through `NSDateFormatter`'s `j` template. The date and time text come from `lib/kaps/clock.c`.

### Wallpapers

A wallpaper is a `UIView` that adopts `KapsWallpaperView` and fills the screen behind the clock. `-setRunning:` turns it on and off with the clock, so it runs while Kaps is in front and unlocked, including while System or a slot page covers Home, and stops when the iPod locks or Kaps leaves the front.

`lib/kaps/wallpapers.c` lists each wallpaper's id, title and the services it reads, its own settings (each a key, a title and a short list of choices, the first being the default) and whether it draws the clock itself. The app reads the ids, titles, settings and the clock flag; the service list is there for people and tests, and nothing in the app reads it. `+viewForId:frame:services:` in `app/KapsWallpapers.m` picks the class for each id and fetches the services that class needs. The choice is saved in Kaps's preferences under the id, and an unknown or missing id falls back to the first entry, Still. Choosing a wallpaper posts `KapsWallpaperDidChangeNotification`, and Home swaps the view. When the wallpaper draws the clock itself, Home hides its own time and date.

A wallpaper with settings gets its own page in System → Wallpapers, where it is chosen and each setting is changed. Each choice is saved per wallpaper under `wallpaper.<id>.<key>`, an unknown saved choice falls back to the setting's default, and a change posts `KapsWallpaperSettingsDidChangeNotification` so the running wallpaper can follow it at once.

Three wallpapers ship:

- **Still** (`still`) shows `Wallpaper.png` from the app bundle.
- **Weather (text)** (`weather-text`) shows the weather service's data as plain lines below the clock, over a darkened Still image: the city and its local time, the current temperature and condition, and a line for today and each following day the forecast holds. It redraws on each service change and each minute. With no city it reads "Set a city in System → Settings → Weather.", with a city but no data yet "Waiting for the first forecast.", and with data over 3 hours old it adds when it was last updated. If the weather service is missing, Still shows instead.
- **City** (`city`) is a city seen from a balcony, lit for the real time and weather, drawn with OpenGL ES 1.1. It draws its own clock and has two settings: the pet on the balcony and the billboards. [The city wallpaper](city-wallpaper.md) has its design.

## Data

The wallpaper choice and each wallpaper's own settings are the only saved state, in Kaps's `NSUserDefaults`. Slots aren't saved; they start as `empty` at each launch.

## Decisions

- [ADR 0006](../adr/0006-uikit-for-the-shell.md): UIKit for the shell.
