---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: feat/city-wallpaper-look
tests: affected
---

# City wallpaper, piece 1: the look and the scene builder

## Goal

The first weather wallpaper is a city seen from a balcony, in the hand-drawn style of the owner's reference pictures, lit for the real time of day. This piece settles the look before the whole city is built: scripts that make Blender build one city block in that style and render it as the light layers the iPod will mix, plus a preview on the Mac that mixes them the way the iPod will.

## Design in brief

- **Blender is the workshop, the iPod plays its output.** The iPod (480×320, OpenGL ES 1.1, no shaders) can't draw this city live. Blender builds the scene in 3D on the Mac and renders layers through a fixed camera; the iPod mixes those layers every frame.
- **Scripts only.** The scene is built by Python scripts run by Blender without its window, from a seed. No hand-made `.blend` file is kept, so the scene can be rebuilt, reviewed and changed like code.
- **Layers, not finished pictures.** For one camera Blender renders: colour with ink lines, sky light, sun light for a given sun direction, night lights (windows, lamps, signs), and distance. The lit picture is `colour × (sky light × sky colour + sun light × sun colour) + night lights`, then haze by distance, over a drawn sky. Each step is a multiply or an add of a tinted layer, which OpenGL ES 1.1 can do, so time of day changes by changing colours, with no fade between pictures.
- **Ink and paint come from a paint-over.** Blender alone gives a clean 3D cartoon, not the reference's hand-inked look (tried first, and kept as the fallback). So the builder also writes a flat-lit picture of the scene, an image model inks and paints over it with a reference picture as the style guide, and the painted picture replaces the flat colours. It stays lined up with the scene, so Blender's light, night-light and distance layers still fit it.
- **The owner's picture is the art.** The owner supplied the scene in the iPod's own shape (2:3 portrait, 3:2 landscape), so nothing is cropped. Each view's day picture is its master. Edited versions of it ("plates") are made with the image model and lined up with the master by measurement: the picture with everything that moves taken out, with the sky painted flat magenta for the cut-out, and relit at night. A plate more than a pixel off is refused. The other times of day in the owner's set are redrawn and don't line up, so they serve as targets for colour, not as layers.
- **A moving preview on the Mac.** A page draws the layers with the same steps the iPod has (tint, add, cut-out) and runs the scene's rules: the sun and moon rise from behind the skyline, rest at the top of the screen and set; light follows the sun's height through the owner's four pictures; the string lights come on at dusk; clouds are separate shapes at three depths; a train leaves and the next arrives as each minute turns; cars loop the avenue behind trees and poles, fewer at night; rain, storm, fog and snow; a glass clock, the city's name and a forecast strip whose days can be tapped for 30 seconds. The rules are plain functions with tests, so the iPod's C code can follow the same ones.
- **The look is data.** Material colours, line weights and the sky, sun and haze colours for day, golden hour, blue hour and night live in `tools/wallpaper/city/look.json`.
- **Judged at the iPod's size.** The preview is compared with the reference pictures scaled to the same pixel density.

Asked for by the owner on 2026-12-21, for the later pieces: the balcony string lights are their own light that switches on at dusk, apart from the city's windows; and the rooftop billboard is a live panel for something useful, such as a notification badge. On the iPod the near billboard is about 24 by 18 pixels, so it can hold an icon, a number or a colour, not a sentence.

The owner's corrections while watching the preview on 2026-12-21, all applied: clouds must be separate shapes with parallax, not a repeating strip; the sun is a flat painted disc with an ink edge, never a glare; rain and snow are painted versions of the scene (wet reflective streets, snow on roofs), never a grey wash; the clock is big, bold, tall liquid glass that stands in the sky behind the buildings, as on an iOS depth-effect lock screen. The owner's full-size pictures are in `assets/`, and the build reads its masters from there.

Pets and billboards, asked for by the owner on 2026-12-21: the balcony has a pet, a cat or a beagle (or none), chosen in the wallpaper's settings on the iPod. The pet is one still drawing, resting on the cushion: the cat is the owner's own drawing, the beagle an edited version of the same picture. A pet that sat, stretched and walked was tried twice, first as cut-out poses and then as a 3D animal, and the owner rejected both on 2026-12-21: the pet stays still. The near billboard shows the temperature on a panel coloured by how warm it is; the second shows an unread count, and nothing when there is none.

The owner's corrections after watching the iPod's recordings on 2026-12-21, all applied: the train stretched and lost its shape as it left, and vanished suddenly; cars did not move as real ones do; the sun and moon slid along the top of the screen in a flat line and looked scrappy; the clouds were too cartoonish. So the train is now a solid (its front face pushed back to the vanishing point, every point with its own depth) that keeps its shape, leaves through the edge of the screen and comes in at a steady speed before braking; cars keep one shape and one speed along the road; the sun and moon rise straight up from behind the skyline and cross the sky in an arc, drawn from a clean sheet (a painted sun, the owner's eight moon photographs); and the clouds are repainted in the hand of the owner's own skies.

The strip, asked for by the owner on 2026-12-21: by day the glass was barely legible, so it is now smoked glass with a gloss, dark enough for white icons over a sunlit street; the city's name is bigger; and under the name one line of the current conditions scrolls like a ticker. The name and the line start to the right of the cushion so they never cover the pet. The owner then found the floating name and line unfinished and, from four mock pictures, chose one glass card: the name and the ticker sit inside the glass on one line, above a hairline and the week's icons, with even paddings. The card runs the width under the pet, and in landscape starts beside the cushion.

Later pieces, each with its own plan: the whole city with the portrait and landscape cameras; the OpenGL view on the iPod with a speed test first; the sun, moon, sky and clouds from the weather service; train, cars, people and the cat; rain, storm, fog and snow; the glass clock, forecast strip and city name.

## On the iPod

- **Wallpapers are mini apps with their own settings.** A wallpaper declares its settings in the registry (`lib/kaps/wallpapers.c`): each is a short list of choices with a default. System → Wallpapers opens a wallpaper's own page, where it is chosen and its settings are changed; choices are saved per wallpaper and the running wallpaper is told at once. The city wallpaper's settings are the pet on the balcony (cat, beagle, none) and the billboards (on, off). A wallpaper that draws its own clock says so, and Home hides its clock.
- **The scene's rules are C.** `lib/kaps/city_scene.c` holds the same rules as the Mac preview's `scene.mjs`, with the same tests, so the iPod and the preview agree.
- **OpenGL ES 1.1.** The city wallpaper's view draws the layers with textured quads: a tint is a quad's colour, the night picture and string lights are added, cut-outs are alpha. Layers are exported for the iPod at its screen size into `app/wallpapers/city/`. Speed is measured on the iPod before features are added.

## Acceptance criteria

Tick each box once it is met. The plan can only be marked implemented when every box is ticked.

- [x] One command builds the test block in Blender from the scripts and a seed, with no window and no saved `.blend`; the same seed gives the same list of objects.
- [x] It writes the layers for one camera as PNG files at the size asked for: colour with ink, sky light, sun light for each lit time of day, night lights, and distance, and a manifest naming them.
- [x] The Mac preview mixes those layers into day, golden hour, blue hour and night pictures using only tinted multiplies and adds, after rounding every layer to 8 bits as the iPod will hold them.
- [x] It writes a flat-lit base picture for painting over, and given a painted picture it uses that picture's colours in place of the flat ones, at any size.
- [x] An edited picture that comes back shifted and stretched is lined up with its master to within a pixel, and the fit is reported.
- [x] From the master and its plates, one command writes a view's layers and its day, golden hour, blue hour and night previews at the iPod's size, with nothing cropped, and a sheet with the owner's four pictures above them.
- [x] The moving preview shows the portrait view through a whole day and in each kind of weather, and its rules (sun, moon, light, string lights, clouds, train, traffic, weather codes, forecast taps, billboard panels) pass their tests.
- [x] With the reference pictures on the Mac, it also writes one sheet with the reference above the preview for all four times of day; without them it skips the sheet and still succeeds.
- [x] The owner accepts the look of the block at the iPod's size *(owner)*.
- [x] Rendered files go to `build/`; the reference and painted pictures stay outside the repository.
- [x] A wallpaper can declare settings; System → Wallpapers opens a page for such a wallpaper where it is chosen and each setting is changed, and the choices survive a relaunch *(owner)*.
- [x] The gallery lists City with its pet and billboard settings; an unknown saved choice falls back to the setting's default.
- [x] The scene's rules in C give the same answers as the preview's for the sun, moon, light, train, traffic, weather, clouds and billboards.
- [x] On the iPod the City wallpaper draws both views with OpenGL ES 1.1: the sky with sun, moon, stars and clouds, the clock behind the skyline, the city lit for the hour, the train each minute, traffic, the resting pet and the billboards from its settings, rain, snow and fog, and the forecast strip with the city's name, whose days can be tapped. It hides Home's clock, turns with the iPod, and its measured frame rate is recorded *(owner)*.
- [x] An architecture page describes the pipeline, and an ADR records the choice of Blender-rendered layers mixed on the iPod.

## Test list

Every criterion, UI or not, has at least one test, written before the code.

- Integration: `city look: the same seed lists the same objects` runs the builder twice with `--list-only` and compares the manifests.
- Integration: `city look: a quick build writes every layer and preview at the size asked for` runs a small, low-quality build and checks each PNG's size and the manifest.
- Integration: `city look: the build succeeds without reference pictures and writes no sheet`.
- Integration: `city look: a painted picture replaces the flat colours` paints the base one flat colour and checks the day preview takes it.
- Unit: `city look: the preview mix is tinted multiplies and adds on 8-bit layers` runs the mixer's self-test: with no sun and no lights the result is colour × sky light × sky colour; sun and night lights only add; haze moves a pixel toward the haze colour by its distance.
- Unit: `city plates: an edited picture that came back shifted and stretched is lined up with the master` runs the line-up self-test.
- Integration: `city plates: layers and previews are written at the size asked for, with nothing cropped` builds a view from made-up pictures, each knocked out of line its own way.
- Unit: `city scene: …` in `tools/wallpaper/city-sim.test.mjs` proves each rule of the moving preview: the sun's height and its arc from behind the skyline, light without jumps, string lights and stars, the train's minute, that a train moves as a heavy thing does and keeps its shape and length as a solid, that a car keeps its lane, shape and speed, night traffic, weather codes, forecast taps, cloud depths and parallax.
- Unit: `city_scene_test` and `city-sim.test.mjs` prove the forecast card's place and paddings in both views, that the week's icons are spread evenly, and which day a touch picks.
- Unit: `forecast_text_test` proves the line of current conditions in both units, with missing values left out; `city_scene_test` and `city-sim.test.mjs` prove a line that fits stays put and a longer one scrolls round at a steady speed without a jump.
- Unit: `city preview server: …` in the same file proves the preview's server answers only this Mac and serves only the preview's folders.
- Unit: `wallpapers_test` proves three wallpapers ship, City declares its pet and billboards settings with their defaults, a wallpaper without settings has none, and an unknown or NULL choice falls back to the default.
- Unit: `city_scene_test` proves the C rules with the same cases as `city-sim.test.mjs`.
- Integration: `build.test.mjs` proves the city wallpaper's files, the sky sheet included, are in the app bundle and the app links OpenGL ES.
- The Blender tests are skipped with a reason on a Mac without Blender, like the toolchain tests without the SDK.
- Owner: look at the sheet and the previews at the iPod's size.

## Wiki

- create `docs/architecture/city-wallpaper.md`: how the city wallpaper is made, from the owner's picture to plates, layers, the preview and the iPod's view.
- update `docs/architecture/overview.md`: `tools/wallpaper/`, `app/wallpapers/` and `assets/` in the code layout, and `reload` among the Makefile's targets.
- update `docs/architecture/page-shell.md`: wallpapers' own settings, a wallpaper that draws the clock itself, and the third wallpaper, City.
- update `docs/architecture/build-and-install.md`: `make reload`, the wallpapers' pictures in the app, and the frameworks the City wallpaper links.
- update `docs/architecture/ipod-takeover.md`: the `dev.kaps.open` hook in `DEV=1` tweaks, which `make reload` uses.
- update `docs/wiki/building-on-kaps.md`: a wallpaper's settings, and how to rebuild the city wallpaper's pictures and run the preview.
- update `docs/wiki/building-and-installing.md`: `make reload`.

## Out of scope

- A real blur behind the strip's glass, an unread count for the second billboard (no service provides one yet), and turning the rest of Kaps to landscape.
- Sun and moon positions from an almanac: the sun follows the clock and the moon's phase comes from the weather service.

## Left for later

The owner accepted the wallpaper as implemented on 2026-12-21, with these known gaps to fix in later plans:

- The first build after a source change sometimes fails at the link step (`_map_error in tls.c.o`) and passes on the next run. The cause is not known.
- People in the street stand still; only the train and the cars move.
- Taps on the card and turning the iPod were checked through the developer stand-ins, not by hand. A storm was not watched on the iPod.
- The frame rate was last measured before the forecast card was added.
- In fog, a stray patch of the foreground mask stays clear.
