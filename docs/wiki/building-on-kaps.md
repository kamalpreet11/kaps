# Building on Kaps

Use this page when you add a wallpaper or a core service, or want to read a service's data from code. [How Kaps works](how-kaps-works.md) explains what those are; every change still follows [Working on Kaps](working-on-kaps.md).

Wherever you add code:

- **Logic goes in C, in `lib/kaps/`, with a test.** Anything that doesn't need UIKit (parsing, rules, text to show) is a module `lib/kaps/<name>.c` with its test in `lib/kaps/tests/<name>_test.c`, listed in `LIB_MODULES` in the `Makefile`. It runs on the Mac with `make test`, so it's tested without the iPod.
- **The Objective-C in `app/` stays thin.** Views, timers and wiring only. A new `.m` file goes in `APP_SRC` in the `Makefile`. The app uses manual reference counting (`retain`, `release`), not ARC.

## Read the weather service

Any view or controller can read weather. It needs the `KapsCoreServices` object the app creates at launch, which Home and the System screens already receive.

```objc
#import "KapsWeatherService.h"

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
| `city`, `place` | The chosen city's name, and its full label and coordinates. `nil` when none is set |
| `forecast` | The last good forecast as a C struct (`lib/kaps/openmeteo.h`): `current`, `hours[48]`, `days[7]`, the city's `timezone` and `utc_offset`. Valid until the next change notification |
| `units` | Metric or US. Values in `forecast` are always metric; convert with `kaps_weather_temperature`, `kaps_weather_speed`, `kaps_weather_rain` and `kaps_weather_snow` |
| `fetched`, `stale` | When the forecast arrived, and whether it's over 3 hours old |
| `lastError`, `updating` | Why the last update failed, in plain words, and whether one is under way |

Watch for three things:

- **Missing values.** A number Open-Meteo didn't send is NaN; check it with `kaps_om_has()`. A missing weather code is `-1`, and a missing time (no moonrise that day) is `0`.
- **City time.** Times are seconds since the epoch. For the city's wall clock or weekday, use `kaps_weather_city_time(t, f->utc_offset, &tm)`, never `localtime`, which gives the iPod's own time zone.
- **No network calls from readers.** Read the service; if you need data it doesn't have, add the field to the service.

## Add a wallpaper

1. **Register it** in `lib/kaps/wallpapers.c`: an id, a title, and the ids of the services it reads. Add a line to `lib/kaps/tests/wallpapers_test.c`.
2. **Put its logic in C.** Whatever it shows that can be worked out without UIKit (lines of text, positions, which picture for which weather) goes in a `lib/kaps/` module with a test. `forecast_text.c` is the example.
3. **Write the view** in `app/`: a `UIView` that adopts `KapsWallpaperView` (`app/KapsWallpapers.h`). It fills the whole screen. Home's clock and date sit on top of it in the band from 120 to 230 points down, so keep that area plain. `-setRunning:` turns it on and off with the clock: start timers and animations on `YES`, stop them on `NO`.
4. **Hook it up** in `+viewForId:frame:services:` in `app/KapsWallpapers.m`, which picks the class for each id and hands it the services it needs.
5. **Try it**: `make install DEV=1`, pick it in System → Wallpapers, and `make screenshot` to see Home.

It appears in System → Wallpapers by itself.

## Add a core service

1. **Register it** in `lib/kaps/services.c` with an id and a title, and add a line to `lib/kaps/tests/services_test.c`.
2. **Put its rules and parsing in C** in `lib/kaps/`, with tests and recorded replies in `lib/kaps/tests/fixtures/`. `weather.c` (when to refresh) and `openmeteo.c` (reading replies) are the example.
3. **Write the class** in `app/`, adopting `KapsService` (`app/KapsServices.h`):
   - `-initWithServices:stateDirectory:` gets its own folder, `/var/mobile/Library/Kaps/services/<id>/`. Load what it saved there.
   - `-start` and `-stop` come when Kaps comes to the front unlocked and when it locks or leaves. Start timers in one, stop them in the other; a request already under way may finish.
   - Post `KapsServiceDidChangeNotification`, with the service as the object, whenever its data changes.
4. **Use `KapsHTTPS`** for the network. It runs requests one at a time in the background and calls back on the main thread, so the screen never waits.
5. **Keep secrets out of the repository.** Hosts, passwords and certificate paths go in `kaps.conf` on the iPod, read with `lib/kaps/config.c`. See [Connecting Kaps to the platform](connecting-to-the-platform.md).
6. **Map the id to the class** in `service_class()` in `app/KapsServices.m`.
7. **If it has settings,** add a row to `app/KapsSettingsController.m` that opens its own screen, as Weather does.

## When it goes wrong

- **`gourd verify` fails with a missing test.** Every module in `LIB_MODULES` needs `lib/kaps/tests/<module>_test.c`.
- **The build says a class or symbol is undefined.** A new `.m` file isn't in `APP_SRC`, or a new C module isn't in `LIB_MODULES`.
- **Picking the new wallpaper shows Still.** Its id isn't handled in `+viewForId:frame:services:`, so Home falls back to Still.
- **Home's text runs into the clock.** The view draws in the clock's band; start below 230 points.
