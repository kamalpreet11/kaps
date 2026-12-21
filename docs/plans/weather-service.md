---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: feat/weather-service
docs: affected
tests: affected
---

# The weather core service and the wallpaper gallery

## Goal

Built on the core platform ([core-platform](core-platform.md)), Kaps gets its first data service: weather. You pick a city in Settings, and the service keeps that city's current conditions, the next 48 hours and 7 days from Open-Meteo up to date, in the city's own time. Weather is a core service, so any part of Kaps can read it: wallpapers now, apps in the slots later. System → Wallpapers becomes a gallery of wallpapers, each a small app; a text-only weather wallpaper proves the chain end to end. The real weather design comes later.

Steps marked *(owner)* need the owner's eyes or hands on the iPod.

## Design in brief

- **Weather is a core service** on the platform's service framework: started and stopped with the app, its settings and last good reply kept in its state folder (`services/weather/`), changes announced with `KapsServiceDidChangeNotification`. Readers (wallpapers, apps) get it with `[services serviceWithId:@"weather"]`, read its forecast and listen for changes; none of them call the network. The service knows nothing about who reads it.
- **What it fetches** (one request, about 4 KB, `timezone=auto`, `timeformat=unixtime`, always metric):
  - current: temperature, feels-like, humidity, day or night, precipitation, weather code, cloud cover, wind speed and direction;
  - hourly, next 48 hours: temperature, weather code, precipitation probability, day or night;
  - daily, 7 days: weather code, high and low, feels-like high and low, sunrise, sunset, daylight and sunshine duration, moonrise, moonset, moon phase, UV index max, precipitation sum, snowfall sum, precipitation probability max, wind speed and gusts max, dominant wind direction.
  City search uses `https://geocoding-api.open-meteo.com/v1/search`.
- **City time.** With `timezone=auto`, Open-Meteo answers in the city's time zone: days start at the city's midnight and "today" is the city's today. The reply carries the zone name and its UTC offset; the service keeps both, and readers get the city's clock as the iPod's time plus that offset. The offset is fetched again every 30 minutes, so a daylight-saving change is picked up. "Current" is the latest 15-minute reading, not the hour.
- **Units.** Data is stored metric. The unit setting is Metric (°C, km/h, mm) or US (°F, mph, in) and is converted on the iPod, so switching needs no new download and works offline.
- **Refresh.** Every 30 minutes while Kaps is in front, at once on unlock if the data is that old, at once when the city changes, 5 minutes after a failure, never while locked. Data older than 3 hours is stale.
- **Replies** are read with the platform's JSON parser into plain C structs in `lib/kaps/openmeteo.c`, so all of it is tested on the Mac. The rules (refresh, stale, units, city time) are in `lib/kaps/weather.c`.
- **Wallpapers** are registered in `lib/kaps/wallpapers.c` (id, title, the services each uses), with their views in `app/`. A wallpaper view fills Home behind the clock and is started and stopped with the clock. Two ship: **Still** (today's image) and **Weather (text)**.
- **Settings** gets a Weather row next to Network. It opens city search, the results to pick from, the units, the last update or error, and Refresh now.

## Acceptance criteria

Tick each box once it is met. The plan can only be marked implemented when every box is ticked.

**Weather in Settings**
- [x] System → Settings shows a Weather row whose detail is the chosen city, or "Not set".
- [x] In Weather, searching a city lists up to 10 matches, each with its region and country; tapping one saves it and fetches the forecast *(owner)*.
- [x] Weather shows the units (Metric or US); changing them updates the numbers at once without a new download.
- [x] Weather shows when the data was last updated, or the last error in plain words (no network, no city set, bad reply), and Refresh now fetches at once *(owner)*.
- [x] The chosen city, the units and the last good forecast survive a relaunch; with no network, the last forecast still shows *(owner)*.

**The weather service**
- [x] The service turns an Open-Meteo reply into current conditions, 48 hourly entries and 7 daily entries with every field listed above; a value the API sends as null reads as missing, not as zero.
- [x] Days, hours, sunrise and sunset are in the city's own time: for a Tokyo reply, today, the day names and the local clock are Tokyo's, whatever the iPod's time zone.
- [x] Every WMO weather code Open-Meteo sends maps to a short condition text ("Clear", "Partly cloudy", "Fog", "Rain", "Snow", "Thunderstorm"…), and an unknown code maps to "Unknown".
- [x] It refreshes 30 minutes after the last success while Kaps is in front, on unlock when the data is 30 minutes old or more, at once when the city changes, 5 minutes after a failure, and never while locked or with no city.
- [x] Data older than 3 hours is flagged as stale.
- [x] A malformed, truncated or error reply leaves the last good forecast in place and records the error.
- [x] Any part of Kaps can read the service through the core services registry; the service has no knowledge of wallpapers.

**The wallpaper gallery**
- [x] System → Wallpapers is enabled and lists Still and Weather (text), with a check mark on the current one.
- [x] Picking a wallpaper shows it on Home at once, and the choice survives a relaunch *(owner)*.
- [x] An unknown or missing wallpaper id falls back to Still.
- [x] Weather (text) shows the city with its local time, the current temperature and condition, and one line per day for 7 days with the day name, condition, high and low, below the clock *(owner)*.
- [x] With no city set, Weather (text) says to set one in System → Settings → Weather; with stale data, it says when it was last updated.

**Docs and decisions**
- [x] The architecture overview describes the weather service, what it fetches, city time, and wallpapers; the wiki explains setting the city and choosing a wallpaper.

## Test list

Logic lives in plain C under `lib/kaps/` and runs on the Mac with `make test`. Fixtures are recorded replies for well-known places (Tokyo, Springfield), never the owner's city.

- Unit: `openmeteo_test` proves the geocoding URL encodes the city (spaces, accents, `&`), the forecast URL carries the coordinates, `timezone=auto`, `timeformat=unixtime` and every field, a recorded geocoding reply becomes a list of places, a reply with no results becomes an empty list, the recorded Tokyo reply becomes current, 48 hours and 7 days with its zone and offset, nulls read as missing, and an error reply (`"error": true`), truncated JSON or missing fields are errors.
- Unit: `weather_codes_test` proves every documented WMO code maps to its text and an unknown one to "Unknown".
- Unit: `weather_test` proves the refresh rules (30 minutes in front, on unlock when 30 minutes old, at once on a city change, 5 minutes after failure, never while locked, nothing without a city), the 3-hour stale flag, the unit conversions, and the city clock (Tokyo's local time and day from a UTC time).
- Unit: `wallpapers_test` proves the registry lists Still and Weather (text), Still is the default, an unknown or NULL id falls back to Still, and Weather (text) declares that it uses the weather service.
- Unit: `forecast_text_test` proves the text wallpaper's lines: "Tokyo · 1:30 AM Tue", "1°C Clear", day lines like "Tue  Clear  10° / -1°", in °F for US units, the "set a city" message and the "Updated 4 h ago" stale line.
- Unit: `services_test` proves the weather service is registered.
- Integration: `build.test.mjs` proves the new modules are compiled into the app and that every `lib/kaps` module has a host test.
- Owner, on the iPod: search a city, pick it, see the forecast on Weather (text); switch to US units; turn off Wi-Fi and relaunch to see the cached forecast; switch back to Still.

## Docs affected

- `docs/architecture/overview.md`: the weather service, what it fetches, city time, refresh rules, the wallpaper registry, and the Home layers.
- `docs/wiki/using-kaps.md`: Settings → Weather and System → Wallpapers.

## Out of scope

- The real weather wallpaper design, icons, animation and OpenGL.
- Location from the device (GPS or Wi-Fi positioning); the city is typed in.
- Weather alerts, air quality, minutely data, and more than one city.
- An app in the slots that reads weather (the service is ready for one).
- TLS, the HTTPS client, JSON and the service framework themselves: they come from [core-platform](core-platform.md).
- MQTT and n8n.
- The Gallery row on the System page; it stays "Coming later".
