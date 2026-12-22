---
status: accepted
date: 2026-12-21
supersedes:
---

# 0008. The city wallpaper is painted layers mixed with OpenGL ES 1.1

## Context

The first weather wallpaper is a city seen from a balcony, in the hand-drawn style of pictures the owner supplied: day, golden hour, blue hour and night, in portrait and landscape. It has to follow the real time of day and weather with no cut or fade between pictures, and has moving parts: sun, moon, clouds, a train each minute, traffic, a pet, string lights, lit billboards, a clock and a forecast strip. The owner will not accept a result whose style or elements differ from those pictures, and there is no artist.

The iPod touch 2G has a 480×320 screen, a 533 MHz chip, 128 MB of memory and OpenGL ES 1.1, which has no shaders.

## Options

1. **Draw the city live in 3D on the iPod.** The chip can't draw a city of this detail, and nothing in OpenGL ES 1.1 gives the inked look.
2. **Build the city in Blender and render it to layers.** Tried first. Scripts built a block with buildings, an elevated line and a train, and rendered colour, sky light, sun light, night lights and distance as separate layers. The lighting worked for all four times of day, but the result read as a clean 3D cartoon next to the owner's pictures. An image model could ink and paint over the render and stay lined up with it, which closed much of the gap, but the scene was still not the owner's scene.
3. **Make the owner's own day picture the art.** An image model edits that picture into "plates": the same drawing with everything that moves removed, with the sky or the road painted flat magenta for cut-outs, relit at night, wet with rain, under snow, and with the pet in each pose. Each plate is lined up with the master by measurement and refused if it doesn't fit. The iPod mixes the resulting layers.

## Decision

Option 3. Each view's master is the owner's day picture. Plates made from it give the layers, the Mac builds them with scripts, and the iPod mixes them with OpenGL ES 1.1: a tint is a quad's colour, the night picture and string lights are added, cut-outs are alpha. The scene's rules (sun, light, train, traffic, weather, clouds, pet, billboards) are plain functions with the same tests in JavaScript for the Mac preview and in C for the iPod.

## Consequences

- The wallpaper is the owner's drawing, so style and elements match by construction. Nothing is cropped, because the owner's pictures are already the screen's shape.
- Time of day changes by changing tints and how much of the night picture is added, so there is no picture-to-picture fade. Shadows don't move with the sun: the drawings have few, and a sun layer from matching Blender geometry can be added later.
- Plates depend on an image model, which hands every edit back a few pixels off and slightly recoloured. The line-up step corrects the position and refuses a plate that copied another picture's layout. Colour drift is why movers are cut out by local change, not by plain difference.
- The plates and the owner's originals are too big for the repository's history to carry casually. Plates stay outside the repository; the layers the iPod draws from are kept in `app/wallpapers/city/`.
- The other three of the owner's pictures in each view were redrawn and don't line up with the day picture. They set the tints for their time of day and nothing else.
- The Blender block builder stays as the proof of the layer mix and as the route to sun and shadow layers.
