# Using Kaps

What each screen on the iPod does: Home and the swipes, Wallpapers, Settings (Network and Weather) and Power. How the pieces fit behind the screens is in [How Kaps works](how-kaps-works.md).

## Getting to Kaps

The iPod opens Kaps after it boots and every time you unlock it. Pressing Home anywhere brings you back to Kaps. Pressing Home inside Kaps returns to its Home page.

## The pages

Home shows the time and date over the wallpaper chosen in System → Wallpapers. The clock follows the iPod's 24-Hour Time setting (Settings → General → Date & Time).

From Home, swipe to open a page, and swipe the opposite way or press Home to come back:

| Swipe | Page |
| --- | --- |
| Down | System |
| Up | Input, reserved for text and voice |
| Left or right | App slots. Each says "No app assigned" until there are apps |

## The System page

Swipe down from Home. Apps and Gallery say "Coming later".

**Wallpapers** lists the wallpapers, with a check mark on the one in use. Tap another and Home shows it straight away. **Still** is the picture; **Weather (text)** shows your city's weather below the clock: the city with its own local time, the temperature and condition now, and a line for each of the next 7 days with the day, condition, high and low. Until you set a city it tells you where to do it, and when its data is more than 3 hours old it says when it was last updated.

**Settings** shows Network and Weather, **Exit to iOS**, and the Kaps version. Exit to iOS shows the stock iOS home screen, and Home goes there too until you tap the Kaps icon or restart the iPod.

**Network** checks that Kaps can reach each server it uses over a secure connection. It runs when you open it, and again when you tap **Check now**. Each server shows its TLS version and how long the check took, or what went wrong in plain words. Open-Meteo is always on the list; the others come from the iPod's own config ([Connecting Kaps to the platform](connecting-to-the-platform.md)). A server marked "(certificate)" is checked with the iPod's client certificate.

**Weather** sets the city that weather comes from. Type a city in the search bar and tap Search; tap one of the matches to use it, and its forecast arrives a few seconds later. **Units** switches between Metric (°C, km/h, mm) and US (°F, mph, in) at once. **Now**, **Feels like** and **Wind** show the latest reading, **Updated** says how long ago it came (or why the last update failed), and **Refresh now** fetches it again. Kaps updates it every 30 minutes while it's open and keeps the last forecast, so it still shows without Wi-Fi. Times and days are the city's own, so a city in Japan shows Japan's today and Japan's clock.

**Power** shows:

| Row | What it does |
| --- | --- |
| Battery, Power | The battery level, and whether the iPod is charging, full or on battery |
| Stay awake on charger | On the charger, the screen never turns off by itself. On battery, the iOS Auto-Lock setting applies either way |
| Dim in the dark | Kaps dims the screen when the room gets dark and brings it back when it's light, with a short fade |
| Lowest | The dimmest Kaps goes in the dark |
| Light sensor | The current light reading. Around 150 is a lit room; a hand over the top of the iPod reads under 5 |

Kaps hands brightness back to iOS whenever it isn't in front or the iPod locks, so the brightness slider in iOS Settings applies everywhere else.

## When it goes wrong

- **Home goes to the iOS home screen.** Exit to iOS is on. Tap the Kaps icon to turn it off.
- **Kaps won't let you reach iOS.** Use Exit to iOS, or one of the other ways out in [Recovering the iPod](recovery.md).
- **Light sensor says "Not available".** This iOS doesn't offer the sensor to Kaps. Kaps then dims between 22:00 and 07:00 instead.
- **Weather says the last update failed.** The reason is under it in plain words. With no Wi-Fi the last forecast stays until the next update works; tap Refresh now to try again.
- **Network says the clock is wrong.** Certificates can only be checked against the right date. Set it in iOS Settings → General → Date & Time.
- **Network says the server wants a client certificate.** The certificate files named in the config are missing or not set. See [Connecting Kaps to the platform](connecting-to-the-platform.md).
