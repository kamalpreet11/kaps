---
# The code this design describes. When it changes, gourd verify asks for this page too.
covers:
  - tools/wallpaper/**
  - lib/kaps/city_scene.*
  - lib/kaps/forecast_text.*
  - app/KapsCityWallpaper.*
  - app/wallpapers/**
  - assets/**
---

# The city wallpaper

A city seen from a balcony, lit for the weather city's time of day and weather. The art is the owner's own picture; edited versions of it give the layers, the Mac builds them, and the iPod mixes them with OpenGL ES 1.1 ([ADR 0008](../adr/0008-city-wallpaper-from-painted-layers.md)).

```mermaid
flowchart LR
  M[Owner's day picture] --> P[Plates: edits by an image model]
  P --> R[Line-up: register.py]
  R --> B[build_plates.py]
  M --> B
  B --> L[Layers and cut-outs]
  L --> S[Mac preview: sim/]
  L --> D[app/wallpapers/city]
  D --> G[KapsCityWallpaperView, OpenGL ES 1.1]
  C[city_scene.c rules] --> G
  J[scene.mjs rules] --> S
  W[Weather service] --> G
```

## Pieces

| Piece | Responsibility | Code |
| --- | --- | --- |
| Line-up | Finds how far an edited picture came back shifted and stretched, from how patches of its outlines match the master's, and redraws it on the master's pixels. Refuses an edit that doesn't fit | `tools/wallpaper/city/register.py` |
| Plate builder | Turns a view's master and plates into layers: the emptied city with its sky cut out, night lights, string lights, foreground and road masks, rain and snow versions, the movers (train, cars, people) and each resting pet cut out, separate clouds, and the tints of the four times of day read off the owner's pictures | `tools/wallpaper/city/build_plates.py` |
| Mix | The lit picture from layers, using only tinted multiplies, adds and alpha, on layers rounded to 8 bits | `tools/wallpaper/city/mix.py` |
| Scene rules | What the sun, moon, light, string lights, clouds, train, traffic, weather and billboards do at a moment. The same rules and test cases twice | `tools/wallpaper/city/sim/scene.mjs`, `lib/kaps/city_scene.c` |
| Mac preview | A page that draws a view from its layers with the scene rules, for any time, weather, pet and view. Its small server answers only this Mac's browser and serves only the preview's page and the built layers | `tools/wallpaper/city/sim/` |
| The view on the iPod | Loads a view's layers and sprite sheets as textures and draws the frame below with OpenGL ES 1.1, from the weather service's sunrise, sunset, moon, weather code, temperature and forecast. Draws the clock, the billboards' faces and the forecast card with Core Graphics into textures. Turns to the landscape view when the iPod is turned. Each time City is chosen, its view makes its own OpenGL ES context and loads the pictures into it; when another wallpaper takes its place, the context and the pictures go with the view | `app/KapsCityWallpaper.m` |
| Block builder | Blender scripts that build one city block and render it as light layers; the first approach, kept as the proof of the mix | `tools/wallpaper/city/build_look.py`, `scene.py` |

## Data

- **Masters**: the owner's pictures in `assets/`, 2:3 for portrait and 3:2 for landscape, the same shape as the screen.
- **Plates**: edits of a master, kept outside the repository (`../kaps-local/wallpaper-city/plates/`), named `<view>-<plate>.jpg`. A view needs `empty`, `skykey`, `empty-night`, `night-strings-off`, `frontkey` and `roadkey`; `empty-rain`, `empty-snow` and `beagle-sleep` (the beagle resting on the cushion) are extra.
- **Layers**: `build/wallpaper/city/<view>/`, with a `manifest.json` that names them, how well each plate fitted, the movers' boxes, each pet's place, the clouds, the billboards' corners and the four times' tints.
- **The iPod's copy**: `app/wallpapers/city/<view>/`. Layers at the screen's size (`colour`, `lights`, `rain`, `snow`, `snow-night`, the `front` and `road` masks, `strings` cropped to where the bulbs are), sprite sheets (`movers` with the cars and people at twice the screen's scale and the train at three times; `clouds`; `sky` with the sun, its glow and the moon's eight phases; one sheet per pet), and `scene.json`, which says where everything goes: the vanishing point, each mover's place and lane, the train's solid shape, each pet's place, the clouds' shapes, the billboards' corners and the four times' tints. The build copies it into the app.
- **Settings**: the pet and the billboards, declared in `lib/kaps/wallpapers.c` and saved by the app per wallpaper.

## How a frame is mixed

1. The sky: a gradient between the hour's two sky colours, then stars, the sun or moon, clouds at three depths, and the sun's glow or the moon again, faintly, where the sky is cloudy.
2. The clock, in the sky, so the skyline crosses it.
3. The city: the emptied day picture multiplied by the hour's tint. In rain or snow the wet or white version comes in over it first.
4. The night picture and the string lights, added by how far on they are. When snow has settled, the snowy night picture is added in place of the dry one; the two cross over as the snow arrives and leaves.
5. Billboard panels (the temperature panel's number and colour both come from the feels-like temperature, and it stays off without one), cars masked to the road, the train, fog, then the balcony again over all of them, and the pet: one still drawing, resting on the cushion.
6. Rain or snow, then the forecast card's handle, or the card itself when it is open.

## The forecast card

At rest the card is hidden so the scene is left alone. Only its handle shows: a tab of smoked glass standing on the bottom edge of the screen with the city's name on it, cut to the name's width.

A touch on the handle slides the card up from under the edge, with the tab riding on its top. The slide takes about a third of a second and starts and ends gently. The card is smoked glass, dark enough that white text reads over a sunlit street. At its top is what it is like out now (the sky, temperature, feels-like, wind, humidity, the day's high and low), a line that sits in the middle when it fits and scrolls round when it is longer than its box. Under a hairline is the week: each of the seven days, from today, with its day name, an icon, and its high and low in the units chosen in Settings.

A touch on the handle or on the conditions line slides the card back down, and it goes down by itself 30 seconds after the last touch on it.

A tap on a day of the open card shows that day's weather in the scene, with a brighter pill down its column. When the card goes down the scene goes back to today.

In the landscape view the card stands to the right of the pet's cushion. In the upright view there is no room beside the cushion, so the card runs the screen's width and covers the pet while it is open.

Where the card, its tab and its rows sit at any openness, how the slide eases, when it shuts by itself and what a touch picks are scene rules, shared with the preview. The words of the conditions line and what a day says ("Tue", "12°", "4°") come from `lib/kaps/forecast_text.c`.

The iPod draws the card's picture, tab and week and all, only when what it says changes. Sliding moves that one picture, and the part under the screen's bottom edge is not seen. The conditions line is its own picture, drawn over the card each frame.

On the iPod a tint is a quad's colour and an add is additive blending. Two things need the chip's second texture unit: the wet and snowy pictures borrow the day picture's cut-out, and the city is drawn again through a mask, the `front` mask to put the balcony back over the train and cars, and the `road` mask turned inside out to put trees and poles back over each car.

## How things move

The picture is flat art. It looks straight down the avenue, so everything that travels the avenue moves along lines to one vanishing point, and how deep a thing is can be worked out from the picture alone. The moving things use that depth, so they move as solid objects would.

- **The train is a solid.** Seen down the line, a train is its front face pushed back toward the vanishing point. `look.json` marks the front face's outline in each view. The builder cuts the train into lines from the vanishing point through that outline and works out how deep the tail is. Every point then has a depth, counted in front-face depths: 1 on the front face, about 1.9 at the tail. Moving the train adds the same depth to every point (`solid` in the scene rules), so the front face stays the same shape, the roof and side stay on their lines, and the train stays the same length. The iPod hands the corners to OpenGL with their depth, which clips what has passed the eye.
- **The train's timetable.** As the minute turns, the standing train pulls away toward the balcony, gaining speed evenly, and has left the screen after 9 seconds. The next one is already on the line: it cruises in at one speed, starts braking 18 seconds into the minute and stops at 27, where it stands until the minute turns again.
- **Cars keep their shape and their speed.** A car is one drawing made bigger or smaller by its distance, never bent. It stays on the line from where it was drawn to the vanishing point and covers the same distance along the road every second, so it crawls up the screen far away and sweeps past close by.
- **The sun and moon follow half an oval.** They come straight up from behind the skyline on one side, arc over the top of the screen at the middle of their time up, and go down on the other side. The sun is a small painted disc from the `sky` sheet, amber with a glow around it when it is low. The moon is the owner's photograph of the phase nearest tonight's, with its dark part left see-through.
- **Clouds** are separate painted shapes at three depths. The sheet is painted by the image model in the hand of the owner's own skies: low, wide, flat-bottomed clouds with soft edges and no ink outline.
- **An overcast day is a closed grey sky.** The sky goes pale grey and the clouds are drawn a little see-through in nearly the same grey, so they read as one layer with no blue between them. The sun has no disc: it is a faint pale glow, drawn behind the clouds and again, at half that strength, over them. The grey is full once the sun is 6 degrees up and gone when it is 4 degrees below the horizon, so an overcast night keeps its own dark sky. Only dry overcast is grey; in rain, storm and snow the sky is slate blue.
- **Snow at night has its own picture.** At night the hour's tint is black, so the day picture and its snowy version both vanish and only the added night picture is seen. The builder therefore makes `snow-night`: the night picture with dim blue snow wherever the snowy plate is whiter than the day one. Lit windows and lamps keep their light.
- **Clouds at night are lit by the city.** They catch its lights from below, on top of their own dark blue, so they stand out from the sky. Far clouds, low over the skyline, get the most light and the warmest; near ones, high up, get less and stay cooler. Rain and storm clouds are darker. By day the city adds nothing.
- **The moon behind clouds.** The thicker the cloud, the fainter the moon: under an overcast sky it is drawn at 45% of its strength. It is then drawn again, more faintly, over the clouds, so it still shows when one crosses it. Less of it comes through rain cloud.

## Speed

Measured on the iPod touch 2G in a developer build: each full-screen blended layer costs about 4.3 ms, and the whole scene draws in about 16 ms, so it runs at its 30 frames a second.

## Developer aids

A developer build (`make install DEV=1`) can be driven from the Mac over SSH:

- `make reload` swaps in a new build and reopens Kaps without restarting SpringBoard, so the iPod stays unlocked.
- `kaps-notify dev.kaps.city <number>` shows another moment: the minute of the day, plus 10000 times one more than the weather kind, plus 1000000 times a touch on the card: 1 to 7 open the card and tap that day (1 is today), 8 only opens the card, 9 shuts it. 0 goes back to the real moment.
- `kaps-notify dev.kaps.city.turn 1` (or 2) stands in for turning the iPod to landscape, 3 holds it upright, 0 follows the iPod again.
- A view that can't load leaves its reason in `/var/mobile/Library/Caches/kaps-city-error.txt`, and the measured speed is in `kaps-city-speed.txt` beside it.

## Decisions

- [ADR 0008](../adr/0008-city-wallpaper-from-painted-layers.md): painted layers from the owner's picture, mixed with OpenGL ES 1.1.
- [ADR 0006](../adr/0006-uikit-for-the-shell.md): the shell stays UIKit; only this wallpaper's view is OpenGL.
