---
# The code this design describes. When it changes, gourd verify asks for this page too.
covers:
  - tools/wallpaper/**
  - lib/kaps/city_scene.*
  - app/KapsCityWallpaper.*
  - app/wallpapers/**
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
| Plate builder | Turns a view's master and plates into layers: the emptied city with its sky cut out, night lights, string lights, foreground and road masks, rain and snow versions, the movers (train, cars, people) and each pet pose cut out, separate clouds, and the tints of the four times of day read off the owner's pictures | `tools/wallpaper/city/build_plates.py` |
| Mix | The lit picture from layers, using only tinted multiplies, adds and alpha, on layers rounded to 8 bits | `tools/wallpaper/city/mix.py` |
| Scene rules | What the sun, moon, light, string lights, clouds, train, traffic, weather, pet and billboards do at a moment. The same rules and test cases twice | `tools/wallpaper/city/sim/scene.mjs`, `lib/kaps/city_scene.c` |
| Mac preview | A page that draws a view from its layers with the scene rules, for any time, weather, pet and view | `tools/wallpaper/city/sim/` |
| The view on the iPod | Loads a view's layers and sprite sheets as textures and draws the frame below with OpenGL ES 1.1, from the weather service's sunrise, sunset, moon, weather code, temperature and forecast. Draws the clock, the billboards' faces and the strip with Core Graphics into textures. Turns to the landscape view when the iPod is turned | `app/KapsCityWallpaper.m` |
| Block builder | Blender scripts that build one city block and render it as light layers; the first approach, kept as the proof of the mix | `tools/wallpaper/city/build_look.py`, `scene.py` |

## Data

- **Masters**: the owner's pictures in `assets/`, 2:3 for portrait and 3:2 for landscape, the same shape as the screen.
- **Plates**: edits of a master, kept outside the repository (`../kaps-local/wallpaper-city/plates/`), named `<view>-<plate>.jpg`. A view needs `empty`, `skykey`, `empty-night`, `night-strings-off`, `frontkey` and `roadkey`; `empty-rain`, `empty-snow` and the pets' poses are extra.
- **Layers**: `build/wallpaper/city/<view>/`, with a `manifest.json` that names them, how well each plate fitted, the movers' boxes, the pets' poses, the clouds, the billboards' corners and the four times' tints.
- **The iPod's copy**: `app/wallpapers/city/<view>/`. Layers at the screen's size (`colour`, `lights`, `rain`, `snow`, the `front` and `road` masks, `strings` cropped to where the bulbs are), sprite sheets at twice the screen's scale (`movers` with the train, cars, people and the moon; `clouds`; one sheet per pet), and `scene.json`, which says where everything goes: the vanishing point, each mover's place and lane, the pets' poses, the clouds' shapes, the billboards' corners and the four times' tints. The build copies it into the app.
- **Settings**: the pet and the billboards, declared in `lib/kaps/wallpapers.c` and saved by the app per wallpaper.

## How a frame is mixed

1. The sky: a gradient between the hour's two sky colours, then stars, the sun or moon, and clouds at three depths.
2. The clock, in the sky, so the skyline crosses it.
3. The city: the emptied day picture multiplied by the hour's tint. In rain or snow the wet or white version comes in over it first.
4. The night picture and the string lights, added by how far on they are.
5. Billboard panels, cars masked to the road, the train, fog, then the balcony again over all of them, and the pet.
6. Rain or snow, then the forecast strip.

On the iPod a tint is a quad's colour and an add is additive blending. Two things need the chip's second texture unit: the wet and snowy pictures borrow the day picture's cut-out, and the city is drawn again through a mask, the `front` mask to put the balcony back over the train and cars, and the `road` mask turned inside out to put trees and poles back over each car.

## Speed

Measured on the iPod touch 2G in a developer build: each full-screen blended layer costs about 4.3 ms, and the whole scene draws in about 16 ms, so it runs at its 30 frames a second.

## Developer aids

A developer build (`make install DEV=1`) can be driven from the Mac over SSH:

- `make reload` swaps in a new build and reopens Kaps without restarting SpringBoard, so the iPod stays unlocked.
- `kaps-notify dev.kaps.city <number>` shows another moment: the minute of the day, plus 10000 times one more than the weather kind, plus 1000000 times one more than a tapped forecast day. 0 goes back to the real moment.
- `kaps-notify dev.kaps.city.turn 1` (or 2) stands in for turning the iPod to landscape, 3 holds it upright, 0 follows the iPod again.
- A view that can't load leaves its reason in `/var/mobile/Library/Caches/kaps-city-error.txt`, and the measured speed is in `kaps-city-speed.txt` beside it.

## Decisions

- [ADR 0008](../adr/0008-city-wallpaper-from-painted-layers.md): painted layers from the owner's picture, mixed with OpenGL ES 1.1.
- [ADR 0006](../adr/0006-uikit-for-the-shell.md): the shell stays UIKit; only this wallpaper's view is OpenGL.
