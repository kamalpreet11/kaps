---
# The code this design describes. When it changes, gourd verify asks for this page too.
covers:
  - lib/kaps/services.*
  - lib/kaps/config.*
  - lib/kaps/openmeteo.*
  - lib/kaps/weather.*
  - lib/kaps/weather_codes.*
  - app/KapsServices.*
  - app/KapsNetworkService.*
  - app/KapsWeatherService.*
  - config/**
---

# Core services and the iPod's config

Core services are system-level providers that wallpapers and apps read from, so no view goes to the network itself. `lib/kaps/services.c` lists them, and `KapsCoreServices` creates one instance of each at launch, gives it a state folder, and starts and stops them all together. Five exist: **network**, which checks the servers Kaps uses, **weather**, which keeps one city's forecast from Open-Meteo, **chat**, which holds the conversation with the agent, **summon**, which calls the owner's phone, and **glance**, which keeps the Glance page's world clock cities and the phone's meeting list. What must never be in the repository, such as server addresses and certificate paths, comes from the iPod's own config file.

```mermaid
flowchart LR
  REG[services.c: network, weather, chat, summon, glance] --> CORE[KapsCoreServices]
  CORE --> NET[KapsNetworkService]
  CORE --> WX[KapsWeatherService]
  CORE --> CHAT[KapsChatService]
  CORE --> SUM[KapsSummonService]
  CORE --> GL[KapsGlanceService]
  GL --> HTTPS
  CONF --> SUM
  SUM --> MQTT[MQTT session]
  CONF["kaps.conf on the iPod"] --> NET
  CONF --> CHAT
  CHAT --> HTTPS
  NET --> HTTPS[KapsHTTPS]
  WX --> HTTPS
  WX -- "KapsServiceDidChangeNotification" --> READERS[Wallpapers and screens]
  NET -- "KapsServiceDidChangeNotification" --> READERS
```

## Pieces

| Piece | Responsibility | Code |
| --- | --- | --- |
| Registry | Each service's id and title, in start order; the state folder for an id (ids may not contain `/` or `..`); when services should run | `lib/kaps/services.c` |
| Service host | Maps each id to its class in `service_class()`, creates the instances and their folders, starts and stops them. An id with no class is logged and skipped | `app/KapsServices.m` |
| Config | Reads `kaps.conf` and turns its `check.*` lines into the list of servers to check and its `agent.*` lines into the agent's address, secret and certificate, and its `mqtt.*` lines into the broker's address, login and certificate | `lib/kaps/config.c` |
| network service | Checks each server and keeps the last results | `app/KapsNetworkService.m` |
| weather service | Fetches, keeps and refreshes one city's forecast; searches for cities | `app/KapsWeatherService.m` |
| chat service | Sends messages to the agent and keeps the conversation ([The chat with the agent](agent-chat.md)) | `app/KapsChatService.m` |
| summon service | Calls the owner's phone through the broker, and keeps the owner's name and picture ([Summon](summon.md)) | `app/KapsSummonService.m` |
| glance service | Keeps two world clock cities and each one's UTC offset, and the meeting list the phone publishes ([The Glance page](glance.md)) | `app/KapsGlanceService.m` |
| Open-Meteo | Builds the forecast, city search and zone request URLs and reads the replies into plain structs | `lib/kaps/openmeteo.c` |
| Weather rules | When to refresh, when data is stale, unit conversion, age text, city time | `lib/kaps/weather.c` |
| Weather codes | The WMO weather code's text ("Partly cloudy") | `lib/kaps/weather_codes.c` |

### Starting and stopping

The app delegate tells `KapsCoreServices` when Kaps comes to the front unlocked and when the iPod locks or Kaps leaves the front. Services start, in registry order, in the first case and stop in the second, so nothing runs while locked. A stopped service starts no new requests; one already under way finishes. A service announces new data with `KapsServiceDidChangeNotification`, posted on the main thread with the service as its object.

### network

The network service checks each configured server through `KapsHTTPS`, one after another, when Settings → Network opens or Check now is tapped. It reads `kaps.conf` again before each run, so a config change shows on the next check. Open-Meteo is always first, built in, with a request for latitude 0 and longitude 0. At most 8 servers are checked, Open-Meteo included. Each result keeps the TLS version and time taken, or the error. The service never shows a secret: a server checked with a client certificate gets "(certificate)" after its name, and nothing more.

### weather

The weather service keeps one city's forecast for anything in Kaps to read with `[services serviceWithId:@"weather"]`. It knows nothing about its readers.

- **One request** to `api.open-meteo.com/v1/forecast`, about 4 KB, always metric, with `timezone=auto`, `timeformat=unixtime`, `forecast_days=7`, `forecast_hours=48` and coordinates to 4 decimal places. It asks for current conditions (temperature, feels-like, humidity, day or night, precipitation, weather code, cloud cover, wind speed and direction), the next 48 hours (temperature, weather code, chance of precipitation, day or night) and 7 days starting today (weather code, highs and lows, feels-like highs and lows, sunrise, sunset, daylight and sunshine time, moonrise, moonset, moon phase, UV index, precipitation and snowfall totals, chance of precipitation, wind speed, gusts and direction). The forecast's `hour_count` and `day_count` say how many entries arrived.
- **City search** uses `geocoding-api.open-meteo.com/v1/search` in English and returns up to 10 places. Choosing one drops the old forecast and fetches at once. A reply that arrives after the city changed is thrown away.
- **City time.** With `timezone=auto`, days start at the city's midnight and "today" is the city's today. The reply carries the zone name and its UTC offset; readers get the city's clock as the iPod's time plus that offset (`kaps_weather_city_time`). The offset comes with every fetch, so a daylight-saving change is picked up within 30 minutes. Open-Meteo's "current" is its latest 15-minute reading.
- **Units.** Metric or US is a display setting: values stay metric and `lib/kaps/weather.c` converts them, so changing units posts a change notification without a new download.
- **Refresh** (`kaps_weather_next_refresh`): 30 minutes after the last success while running, at once on unlock if the data is that old, at once for a new city, 5 minutes after a failure, never while stopped or with no city. Data over 3 hours old is stale. A bad or failed reply keeps the last good forecast and records the error in plain words.
- **Missing values.** `lib/kaps/openmeteo.c` reads a value Open-Meteo sends as null as missing (NaN, a code of -1, or a time of 0), never zero.

## Data

Everything lives on the iPod in `/var/mobile/Library/Kaps/`. Installs never touch it.

| Path | What it holds | Written by |
| --- | --- | --- |
| `kaps.conf` | `key = value` lines, `#` for comments; a later line for a key replaces an earlier one; at most 64 keys. Each `check.<name>.url` adds a server, with optional `.cert` and `.key` paths relative to the folder unless they start with `/`. Names are under 32 characters. `agent.url`, `agent.secret`, `agent.cert` and `agent.key` set up the chat, and all four are needed. `mqtt.url`, `mqtt.user`, `mqtt.password`, `mqtt.cert` and `mqtt.key` set up Summon, and all five are needed; the address may start with `wss://` or `https://` | The owner, over SSH, from `config/kaps.conf.example` |
| `mqtt/` | The iPod's client certificate and key, for the broker and the agent | The owner, over SSH |
| `services/network/last-check.plist` | When the last check ran and each server's outcome: never paths, secrets or replies | The network service |
| `services/chat/chat.json` | The conversation, the draft and what is waiting to go, mode 600 | The chat service |
| `services/summon/` | The last summon and clear, the owner's name and picture | The summon service |
| `services/glance/clocks.plist` | The two world clock cities, each with its last UTC offset | The glance service |
| `services/glance/meetings.json` | The last meeting list from the phone: start and end times only | The glance service |
| `services/weather/settings.plist` | The city and units | The weather service |
| `services/weather/forecast.json` | The last good reply, parsed again at launch so the forecast is there offline | The weather service |
| `services/weather/status.plist` | When it last fetched, and the last error | The weather service |

Kaps creates the folder and its `services/` folders with default permissions if they're missing. Locking it down to `mobile` with mode 700, and the config and keys to 600, is a step for the owner, in [Connecting Kaps to the platform](../wiki/connecting-to-the-platform.md). `lib/kaps/config.c` also has `kaps_config_mask`, which writes a secret as "set, N characters"; nothing in the app calls it.

## Decisions

- [ADR 0003](../adr/0003-privacy-scan.md): why secrets and personal data stay out of the repository.
