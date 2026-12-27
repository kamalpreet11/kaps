---
# The code this page explains. When it changes, gourd verify asks for this page too.
covers:
  - app/KapsServices.h
  - app/KapsWallpapers.h
  - app/KapsWeatherService.h
  - app/KapsAppPages.*
  - lib/kaps/services.c
  - lib/kaps/wallpapers.c
  - lib/kaps/slots.c
  - lib/kaps/openmeteo.h
  - lib/kaps/weather.h
---

# Building on Kaps

Use this page when you add a wallpaper, a core service or a slot app, or want to read a service's data from code. [How Kaps works](how-kaps-works.md) explains what those are; every change still follows [Working on Kaps](working-on-kaps.md).

Wherever you add code:

- **Logic goes in C, in `lib/kaps/`, with a test.** Anything that doesn't need UIKit (parsing, rules, text to show) is a module `lib/kaps/<name>.c` with its test in `lib/kaps/tests/<name>_test.c`, listed in `LIB_MODULES` in the `Makefile`. It runs on the Mac with `make test`, so it's tested without the iPod.
- **The Objective-C in `app/` stays thin.** Views, timers and wiring only. A new `.m` file goes in `APP_SRC` in the `Makefile`. The app uses manual reference counting (`retain`, `release`), not ARC.

## Read the weather service

Any view or controller can read weather. It needs the `KapsCoreServices` object the app creates at launch. Home, System and Settings already receive it; the Wallpapers and Power screens don't, so a new screen opened from those needs it passed in.

```objc
#import "KapsWeatherService.h"
#include "weather_codes.h"

KapsWeatherService *weather = [services serviceWithId:@"weather"];

// Hear about new data, a new city or new units.
[[NSNotificationCenter defaultCenter] addObserver:self
                                         selector:@selector(update)
                                             name:KapsServiceDidChangeNotification
                                           object:weather];

- (void)update {
  const kaps_forecast *f = weather.forecast;  // NULL until the first forecast arrives
  if (f == NULL) return;
  double now = kaps_weather_temperature(f->current.temperature, weather.units);  // °C or °F
  const char *sky = kaps_weather_code_text(f->current.weather_code);          // "Partly cloudy"
}
```

What you can read:

| Property | What it is |
| --- | --- |
| `city`, `place` | The chosen city's name, and its place dictionary: name, full label and coordinates (`KapsWeatherPlaceName`, `KapsWeatherPlaceLabel`, `KapsWeatherPlaceLatitude`, `KapsWeatherPlaceLongitude`). `nil` when none is set |
| `forecast` | The last good forecast as a C struct (`lib/kaps/openmeteo.h`): `current`, `hours[48]` with `hour_count`, `days[7]` with `day_count`, the city's `timezone` and `utc_offset`. `days[0]` is the city's today. Valid until the next change notification |
| `units` | Metric or US. Values in `forecast` are always metric; convert with `kaps_weather_temperature`, `kaps_weather_speed`, `kaps_weather_rain` and `kaps_weather_snow`, and label them with the `kaps_weather_*_unit` functions (`lib/kaps/weather.h`) |
| `fetched`, `stale` | When the forecast arrived, in seconds since the epoch (0 for none), and whether it's over 3 hours old. `kaps_weather_age_text` turns the age into "12 min ago" |
| `lastError`, `updating` | Why the last update failed, in plain words, and whether one is under way |

A screen that changes weather calls `-search:completion:` (up to 10 places), `-choosePlace:` or `-refreshNow`, or sets `units`.

Watch for four things:

- **Counts.** Loop to `hour_count` and `day_count`, not to 48 and 7; a short reply fills fewer.
- **Missing values.** A number Open-Meteo didn't send is NaN; check it with `kaps_om_has()`. A missing weather code is `-1`, and a missing time (no moonrise that day) is `0`.
- **City time.** Times are seconds since the epoch. For the city's wall clock or weekday, use `kaps_weather_city_time(t, f->utc_offset, &tm)`, never `localtime`, which gives the iPod's own time zone.
- **No network calls from readers.** Read the service; if you need data it doesn't have, add the field to the service.

To show another city's clock, don't trust the iPod's own time zone rules, which date from 2010. `kaps_om_zone_url` asks Open-Meteo for a place's zone alone and `kaps_om_parse_zone` reads its UTC offset; the glance service (`app/KapsGlanceService.m`) is the example.

## Add a wallpaper

1. **Register it** in `lib/kaps/wallpapers.c`: an id, a title, the ids of the services it reads, its settings if it has any (each a key, a title and a short list of choices, the first being the default), and whether it draws the clock itself. The service list documents the wallpaper and its tests; the app doesn't read it. The first entry is the default wallpaper. Add lines to `lib/kaps/tests/wallpapers_test.c`. Read a setting with `+[KapsWallpapers choiceFor:ofWallpaper:]` and listen for `KapsWallpaperSettingsDidChangeNotification`.
2. **Put its logic in C.** Whatever it shows that can be worked out without UIKit (lines of text, positions, which picture for which weather) goes in a `lib/kaps/` module with a test. `forecast_text.c` is the example.
3. **Write the view** in `app/`: a `UIView` that adopts `KapsWallpaperView` (`app/KapsWallpapers.h`). It fills the whole screen. Home's clock and date sit on top of it in the band from 120 to 230 points down, so keep that area plain. `-setRunning:` turns it on and off with the clock: start timers and animations on `YES`, stop them on `NO`.
4. **Hook it up** in `+viewForId:frame:services:` in `app/KapsWallpapers.m`, which picks the class for each id and fetches the services the view needs from `services`. Fall back to Still if the view can't be made, as City does when OpenGL ES or its pictures can't be had.
5. **Try it**: `make install DEV=1`, pick it in System → Wallpapers, and `make screenshot` to see Home.

It appears in System → Wallpapers by itself.

## Rebuild the city wallpaper's pictures

The city wallpaper's layers are built on the Mac from the owner's pictures in `assets/` and their edited versions, which live outside the repository. It needs Blender. [The city wallpaper](../architecture/city-wallpaper.md) has the design.

```bash
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python tools/wallpaper/city/build_plates.py -- --name portrait --device app/wallpapers/city
```

To watch a view move through a day and its weather, start the preview and open the address it prints:

```bash
node tools/wallpaper/city/sim/serve.mjs
```

## Add a core service

1. **Register it** in `lib/kaps/services.c` with an id and a title, and add a line to `lib/kaps/tests/services_test.c`. Services start in the order they're listed. An id can't contain `/` or `..`.
2. **Put its rules and parsing in C** in `lib/kaps/`, with tests and recorded replies in `lib/kaps/tests/fixtures/`. `weather.c` (when to refresh) and `openmeteo.c` (reading replies) are the example.
3. **Write the class** in `app/`, adopting `KapsService` (`app/KapsServices.h`):
   - `-initWithServices:stateDirectory:` gets its own folder, `/var/mobile/Library/Kaps/services/<id>/`. Load what it saved there.
   - `-start` and `-stop` come when Kaps comes to the front unlocked and when it locks or leaves. Start timers in one, stop them in the other; a request already under way may finish.
   - Post `KapsServiceDidChangeNotification`, with the service as the object, whenever its data changes.
4. **Use `KapsHTTPS`** for the network. It runs requests one at a time in the background and calls back on the main thread, so the screen never waits. For a request that can take minutes, use `+fetchAlongside:`, which doesn't hold up the others.
5. **Keep secrets out of the repository.** Hosts, passwords and certificate paths go in `kaps.conf` on the iPod, read with `lib/kaps/config.c`. See [Connecting Kaps to the platform](connecting-to-the-platform.md).
6. **Map the id to the class** in `service_class()` in `app/KapsServices.m`. An id with no class is logged at launch and skipped.
7. **If it has settings,** give it a row in Settings. `app/KapsSettingsController.m` has a fixed list of service rows (`ROW_NETWORK`, `ROW_WEATHER`) and treats every row after Network as Weather, so add a `ROW_` value before `SERVICE_ROWS` and a branch for it in both `-tableView:cellForRowAtIndexPath:` and `-tableView:didSelectRowAtIndexPath:`.

## Add an app to a slot

The left and right pages are app slots. The left one holds Summon and the right one Glance, and nothing on the iPod changes them yet.

1. **Register it** in `lib/kaps/slots.c`: an id and a title. The first entry, `empty`, is the fallback for an unknown id, so add yours after it. Add a line to `lib/kaps/tests/slots_test.c`.
2. **Build its view** in `+viewForAppId:frame:services:` in `app/KapsAppPages.m`, by `app->id`. An id gets a placeholder until you add a branch for it.
3. **Put it in a slot** by changing `kaps_slots_default()` in `lib/kaps/slots.c`, until there's a setting for it.

## When it goes wrong

- **`gourd verify` fails with a missing test.** Every module in `LIB_MODULES` needs `lib/kaps/tests/<module>_test.c`; `make test` builds one test program per module.
- **The build says a class or symbol is undefined.** A new `.m` file isn't in `APP_SRC`, or a new C module isn't in `LIB_MODULES`.
- **Picking the new wallpaper shows Still.** Its id isn't handled in `+viewForId:frame:services:`, or a service it needs is missing, so Home falls back to Still.
- **Home's text runs into the clock.** The view draws in the clock's band; start below 230 points.
- **A new settings row opens Weather.** The row isn't in `KapsSettingsController.m`'s `ROW_` list and branches.
