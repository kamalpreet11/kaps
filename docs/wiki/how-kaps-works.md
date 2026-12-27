# How Kaps works

A plain tour of the pieces of Kaps and how they fit, for when you want the picture before the detail. The detail, down to file names, starts at the [architecture overview](../architecture/overview.md), which links a page for each part.

```mermaid
flowchart TB
  subgraph iPod
    SB[SpringBoard + KapsTweak] -- opens, Home button --> APP[Kaps app]
    APP --> HOME[Home: clock over a wallpaper]
    APP --> PAGES[System, chat, Summon, Glance]
    APP --> SVC[Core services: network, weather, chat, summon, glance]
    PAGES -- reads --> SVC
    HOME -- reads --> SVC
    SVC --> TLS["Kaps's own TLS 1.2 and 1.3"]
    SVC --> DATA["/var/mobile/Library/Kaps/"]
  end
  TLS -- HTTPS --> OM[Open-Meteo]
  TLS -- "HTTPS, client certificate" --> PLAT["Your platform: MQTT broker, agent in n8n"]
```

## Two programs on the iPod

**The tweak** (`KapsTweak`) runs inside SpringBoard, the program that draws the iOS home screen. It opens Kaps after the iPod boots and each time it's unlocked, and turns a press of the Home button into "go to Kaps", so Kaps acts as the home screen. Settings → Exit to iOS tells the tweak to stand aside until Kaps is opened again. The design is in [How Kaps takes over the iPod](../architecture/ipod-takeover.md).

**The app** (`Kaps.app`) is everything you see. It's a normal iOS app built for the iPod's armv6 chip, so it runs only while it's in front. When the iPod locks, its timers stop and nothing runs in the background.

## Pages

Home is the middle. Swipe down for System, up for the chat with your agent, right for Summon, and left for Glance, which shows your picture, the sun and moon, and two world clocks ([The Glance page](../architecture/glance.md)). System holds Wallpapers, Settings and Power. The design is in [The page shell, Home and wallpapers](../architecture/page-shell.md).

## Core services

A core service is a part of Kaps that gets or keeps information for everything else, the way an operating system service would. Wallpapers and apps don't go to the network themselves; they read a service and get told when its data changes. Each service has its own folder for saved data, and all of them start when Kaps comes to the front unlocked and stop when it locks.

There are five:

- **network** checks that Kaps can reach each server it uses over a secure connection. It's what Settings → Network shows.
- **weather** keeps one city's weather from Open-Meteo: current conditions, the next 48 hours and 7 days, in that city's own time zone. It refreshes every 30 minutes while Kaps is open and keeps the last forecast for when there's no Wi-Fi. Settings → Weather chooses the city and the units.
- **chat** holds the conversation with your agent and sends your messages to it, one turn at a time. The agent itself, and everything it remembers, is in n8n on your platform. The design is in [The chat with the agent](../architecture/agent-chat.md).
- **summon** calls your phone when someone holds your picture on the iPod, through the platform's MQTT broker. The Kaps phone app answers. The design is in [Summon](../architecture/summon.md).
- **glance** keeps the two world clock cities on the Glance page, and asks Open-Meteo how far each is from UTC, because the iPod's own time zone rules are from 2010. It also keeps the list of meeting times the phone app sends, which the Glance page counts down to and the amber meeting screen follows.

More services will join them the same way, such as one for MQTT. The design is in [Core services and the iPod's config](../architecture/core-services.md).

## Wallpapers

A wallpaper is a small app that fills Home behind the clock. It can read any core service. City reads the weather service and lights its scene for that city's time of day and weather. Still just shows a picture. You choose one in System → Wallpapers. It runs while Kaps is in front and unlocked, even when another page covers Home, and stops when the iPod locks.

## Talking to the internet

iOS 4.2.1 only speaks TLS 1.0, which today's servers refuse. So Kaps carries its own TLS, Mbed TLS, with an up-to-date list of trusted certificate authorities inside the app. It allows only TLS 1.2 and 1.3 and always checks the server's certificate. When a server wants proof of who the iPod is, as your MQTT broker and your agent do, it shows the iPod's own client certificate.

Network requests run one at a time in the background, so swipes and the clock never wait on them. The chat has its own line, so a slow answer doesn't hold up the weather. A connection takes about 1 to 2 seconds on the iPod. The design is in [Network and TLS](../architecture/network-and-tls.md).

## What's kept on the iPod

| Folder | What it holds | Who writes it |
| --- | --- | --- |
| `/var/kaps/` | The app, the tweak and two command-line helpers, `kaps-fetch` and `kaps-notify` | `make install` from the Mac |
| `/var/mobile/Library/Kaps/` | `kaps.conf` (servers to check, the agent's address and secret) and `mqtt/` (the iPod's client certificate and key) | You, over SSH. Never in the repository |
| `/var/mobile/Library/Kaps/services/<id>/` | Each service's saved data: the weather city, units and last forecast, the last network check, the chat, your name and picture for Summon, the world clock cities and the meeting times | Kaps |

Installing a new build replaces `/var/kaps/` and leaves `/var/mobile/Library/Kaps/` alone, so settings and certificates survive.

## What runs on the Mac

The Mac builds Kaps with an old iOS SDK and linker that still know armv6, then copies it to the iPod over SSH. The same C code that does the logic on the iPod (TLS, JSON, weather rules, the wallpaper registry) also builds for the Mac, where `make test` checks it without an iPod. [Building and installing Kaps](building-and-installing.md) sets the Mac up, and [Build and install](../architecture/build-and-install.md) has the design.
