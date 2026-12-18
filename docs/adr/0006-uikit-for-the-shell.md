---
status: accepted
date: 2026-12-18
---

# 0006. UIKit for the page shell

## Context

The first milestone of Kaps is a page shell: Home in the middle with a wallpaper and a text clock, one page on each swipe, and a System page with Settings and Power. Everything on screen is text, lists, switches and sliders. Later the wallpaper becomes a live weather scene, and the slots beside Home get apps.

The iPod has a PowerVR MBX Lite GPU with OpenGL ES 1.1 only, no programmable shaders, and 128 MB of RAM. iOS 4.2.1 is the newest system it runs.

## Options

1. **UIKit for everything.** Native text rendering, table views, switches, sliders, navigation bars and swipe gesture recognisers come for free and look right on iOS 4. Animation is Core Animation, which the GPU accelerates. A custom animated scene is harder to do in UIKit alone.
2. **OpenGL ES for everything.** Full control over every pixel, and one rendering path for a future animated wallpaper. Text, lists, controls and touch handling all have to be written from scratch, on a GPU with no shaders.
3. **UIKit for the shell, OpenGL ES inside one view when needed.** The shell, pages and controls are UIKit. A view that needs custom drawing, like a live wallpaper, hosts its own OpenGL ES layer and leaves everything else alone.

## Decision

Option 3. The shell, the pages and the System screens are UIKit views and controllers, written in Objective-C with manual reference counting. The wallpaper is a plain `UIImageView` at the back of Home. When a live wallpaper arrives, it replaces that one view and can draw with OpenGL ES inside it.

## Consequences

- Building pages is quick: a placeholder page is a view with two labels, and Settings and Power are grouped table views.
- Swipes use `UISwipeGestureRecognizer` on the shell's view. A scrolling list would take the swipe for itself, so System pages that should give swipes back to the shell keep their lists short and turn scrolling off.
- iOS 4 doesn't pass appearance calls to a view controller whose view is added by hand, so the shell tells the System page when it's about to appear.
- Rules that don't need UIKit (page navigation, the clock text, power and brightness) live in the C library in `lib/kaps/`, where `make test` checks them on the Mac. The UIKit code stays a thin layer over them.
- The live weather wallpaper's own design decides how it draws inside its view.
