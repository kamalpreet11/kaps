---
status: accepted
date: 2026-12-25
supersedes:
---

# 0011. One Kaps phone app, in this repository

## Context

The owner wants one Android app to manage his devices, starting with the iPod. Glance already has an app with a broker connection, summons and a photo cropper, but it is built around the ESP32 knob.

## Options

1. **Add the iPod to Glance's app.** The least new code, and one connection to the broker. The app and its repository belong to the knob.
2. **Copy Glance's app and cut it down.** Knob dashboards, calendar and weather would sit unused, or have to be removed.
3. **A new app here, with the general parts of Glance's carried over.** It starts small. Until the knob moves over, the phone runs two apps with a connection each.

## Decision

Option 3, in `companion/`: Kotlin and Compose, Android 11 or newer. The knob joins it later as another device.

## Consequences

- The iPod's code and the phone's change together, so their messages can't drift apart between repositories.
- `gourd verify` needs a JDK and the Android SDK as well as the iPod's toolchain.
- The phone shows two quiet permanent notifications until the knob moves over.
- Its broker login and certificate come from one file the owner imports. Nothing secret is built into the app.
