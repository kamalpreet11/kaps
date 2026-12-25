# Getting started

Kaps turns an old iPod touch into a small always-on screen of its own: it replaces the iOS home screen with its own Home, a clock over a live wallpaper, and builds everything else on top. It's a native app written for this one device, an iPod touch 2nd generation on iOS 4.2.1, jailbroken so Kaps can take over the Home button. The longer aim is a personal assistant on the iPod, built on what's here now.

## What works today

- **Kaps is the iPod's home screen.** It opens when the iPod boots or unlocks, and the Home button always comes back to it.
- **Home** shows the time and date over the wallpaper you pick.
- **Wallpapers.** A gallery of wallpapers, each a small app. Two ship: Still, a picture, and City, a city seen from a balcony and lit for your city's time of day and weather, with a 7-day forecast that slides up.
- **Weather.** Pick any city in Settings. Kaps keeps its current conditions, the next 48 hours and 7 days up to date from Open-Meteo, in that city's own time, and keeps the last forecast for when there's no Wi-Fi.
- **Chat.** Swipe up to talk to your own AI agent, which runs in n8n on your platform and remembers what you ask it to.
- **Secure connections.** Kaps brings its own TLS 1.2 and 1.3, since iOS 4 can't talk to modern servers. Settings → Network checks it can reach Open-Meteo and your platform's servers, including the MQTT broker with the iPod's own client certificate.
- **Power.** The screen stays on while charging, and Kaps dims it in a dark room.

Not there yet: an app in the right side slot, and voice input.

## Where Kaps lives

| Place | What's there |
| --- | --- |
| The iPod | Kaps itself, a SpringBoard tweak that hands it the Home button, and its settings, saved data and certificate in `/var/mobile/Library/Kaps/` |
| Your Mac | This repository. The Mac builds Kaps for the iPod's old ARM chip, runs the tests, and installs over USB or Wi-Fi with SSH |
| The platform | Your VPS, with the MQTT broker and n8n. The chat's agent runs in n8n. Summon goes through the broker |

Weather doesn't touch the platform: the iPod asks Open-Meteo directly.

## From nothing to a working iPod

1. **Jailbreak the iPod and turn on SSH.** If it's in a bad state, [Recovering the iPod](recovery.md) gets it back to stock iOS 4.2.1 first.
2. **Set up the Mac and install Kaps.** [Building and installing Kaps](building-and-installing.md) covers the old SDK and linker, the SSH key, and `make install`.
3. **Unlock the iPod.** Kaps opens. [Using Kaps](using-kaps.md) shows the swipes and screens.
4. **Pick a city** in System → Settings → Weather, and choose City in System → Wallpapers.
5. **Optional: connect to the platform.** [Connecting Kaps to the platform](connecting-to-the-platform.md) puts the iPod's certificate and config on it, so the chat can reach your agent, Summon can call your phone and Settings → Network can check your servers.

## Every page

| Page | Read it when |
| --- | --- |
| [How Kaps works](how-kaps-works.md) | You want the picture: what runs where and what talks to what |
| [Using Kaps](using-kaps.md) | You're holding the iPod and want to know what each screen does |
| [Summoning the owner](summoning.md) | You want to be called from the iPod, or to set up the phone app |
| [Chatting with the agent](chatting-with-the-agent.md) | You want to use the chat, or it says something went wrong |
| [Building and installing Kaps](building-and-installing.md) | You're setting up a Mac, or installing a new build |
| [Connecting Kaps to the platform](connecting-to-the-platform.md) | You're giving the iPod its certificate and server list |
| [Building on Kaps](building-on-kaps.md) | You're adding a wallpaper or a core service, or reading one from code |
| [Working on Kaps](working-on-kaps.md) | You're making a change: branches, plans, tests, merging |
| [Running tests](running-tests.md) | You want to know what the tests cover and how to run them |
| [Keeping personal data out of the repo](privacy.md) | Before your first commit, and when the privacy scan fails |
| [Recovering the iPod](recovery.md) | Kaps won't let go, or the iPod needs a clean iOS |

The technical design is in the [architecture overview](../architecture/overview.md), and the reasons behind the big choices are in the [ADRs](../adr/).
