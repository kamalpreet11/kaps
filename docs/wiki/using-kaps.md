---
# The code this page explains. When it changes, gourd verify asks for this page too.
covers:
  - app/KapsGlanceView.*
  - app/KapsCityPicker.*
  - app/KapsMeetingView.*
  - app/KapsSystemController.*
  - app/KapsSettingsController.*
  - app/KapsNetworkController.*
  - app/KapsWeatherController.*
  - app/KapsPowerController.*
---

# Using Kaps

What each screen on the iPod does: Home and the swipes, Glance, Wallpapers, Settings (Network and Weather) and Power. How the pieces fit behind the screens is in [How Kaps works](how-kaps-works.md).

## Getting to Kaps

The iPod opens Kaps after it boots and every time you unlock it. Pressing Home anywhere brings you back to Kaps. Pressing Home inside Kaps returns to its Home page.

## The pages

Home shows the time, and the date under it ("Friday, December 18"), over the wallpaper chosen in System → Wallpapers. The clock follows the iPod's 24-Hour Time setting (Settings → General → Date & Time).

From Home, swipe to open a page, and swipe the opposite way or press Home to come back:

| Swipe | Page |
| --- | --- |
| Down | System |
| Up | The chat with your agent ([Chatting with the agent](chatting-with-the-agent.md)). Swipe down on its title bar to close it |
| Right | Summon: hold the picture to call the owner's phone ([Summoning the owner](summoning.md)) |
| Left | Glance: your picture, the sun and moon, and two world clocks ([The Glance page](#the-glance-page)) |

While the owner is summoned, an orange banner says so at the top of every page.

Left alone, Kaps changes pages by itself: the wallpaper for 2 minutes, then Glance for 1, and round again. Touching the screen starts the wait over, so a page you're using stays. Summon and System go back to the wallpaper after 2 minutes without a touch; the chat stays where it is. Nothing changes during a meeting or while you're typing.

## The Glance page

Swipe left from Home. Swipe right or press Home to go back.

The top tile has your picture and name, as set in the Kaps phone app, with today's date. Once the phone app sends your meetings ([Summoning the owner](summoning.md#meetings-on-the-ipod)), the date gives way, whenever a meeting is within the next 24 hours, to a badge that counts down to it, such as "Next meeting in 2h 42m", with its start time under it. The tile is dark while the meeting is more than an hour away, warms toward amber inside the hour, is amber at 15 minutes and red for the last 5.

The dial in the middle is your weather city's day. Midnight is at the top and noon at the bottom, and the ring is coloured like the sky: dark at night, orange at sunrise and sunset, blue in daylight. The red hand and the small time beside it show where the day is now. "SUNRISE" and "SUNSET" with their times are written along the lit part of the ring. The moon in the middle is shaded for tonight's phase, and the phase's name and how much of the moon is lit are written along the top. The dial's times are always in 24 hour style. It needs a weather city: choose one in Settings → Weather.

Turn the iPod on its side and the page turns with it: the dial on the left, and your tile and the two clocks down the right.

The two tiles at the bottom are world clocks. Tap one, type a city, tap Search and tap a match. The tile then shows that city's time, whether it is today, tomorrow or yesterday there, and how far it is from the iPod's time. Tap a clock again to change its city. The clocks follow the iPod's 24-Hour Time setting, and they keep working without Wi-Fi.

## During a meeting

When a meeting starts, the whole screen turns amber on every page: the time, "In Meeting", and "Back at" with the time the meeting ends. Meetings that run into each other count as one. Swipes and the Home button do nothing until it ends, and then Kaps is back on the page it was on.

Your picture stays at the bottom with "PRESS AND HOLD TO SUMMON" curved round it and your name on a plate, so someone can still call you. To end the amber screen early, turn off **Meetings on the iPod** in the phone app.

Kaps only runs while the iPod is awake, so an iPod that was asleep shows the amber screen as soon as it wakes.

## The System page

Swipe down from Home. It lists Wallpapers, Settings and Power. Swipe up to go back, and System opens at this list again next time.

**Wallpapers** lists the wallpapers, with a check mark on the one in use. **Still** is the picture; tap it and Home shows it straight away. **City** is a city seen from a balcony, lit for your weather city's time of day and weather, with its own clock in the sky. Tap City to open its page, where you choose it, pick the pet on the balcony (a cat, a beagle or none) and turn the billboards on or off. The billboard's number is what it feels like outside.

With City on Home, the tab at the bottom of the screen carries your city's name. Tap it and the forecast slides up: what it's like out now, then today and the next 6 days, each with its day, an icon, and its high and low. Tap a day and the scene shows that day's weather for 30 seconds. Tap the tab again to slide the forecast away; it also goes by itself 30 seconds after your last touch. Turn the iPod on its side and the city turns with it. Until the first forecast arrives, the city keeps the iPod's own time.

**Settings** shows Network, Weather (with the chosen city, or "Not set"), **Exit to iOS**, and the Kaps version. Exit to iOS closes Kaps and shows the stock iOS home screen, and Home goes there too until you tap the Kaps icon or restart the iPod.

**Network** checks that Kaps can reach each server it uses over a secure connection. It runs when you open it, and again when you tap **Check now**. Each server shows its address and, on the right, "Checking…", its TLS version and how long the check took, or "Failed" with what went wrong in plain words under the name. "Last checked" at the bottom says when the last check ran; the results stay after Kaps restarts. Open-Meteo is always first; the others come from the iPod's own config ([Connecting Kaps to the platform](connecting-to-the-platform.md)), up to 8 servers in all. A server marked "(certificate)" is checked with the iPod's client certificate.

**Weather** sets the city that weather comes from. Type a city in the search bar and tap Search; up to 10 matches appear, and tapping one uses it. Its forecast arrives a few seconds later. **Units** switches between Metric (°C, km/h, mm) and US (°F, mph, in) at once. **Now**, **Feels like** and **Wind** show the latest reading, **Updated** says how long ago it came (or why the last update failed), and **Refresh now** fetches it again. Kaps updates it every 30 minutes while it's open, tries again 5 minutes after a failed update, and keeps the last forecast, so it still shows without Wi-Fi. Times and days are the city's own, so a city in Japan shows Japan's today and Japan's clock.

**Power** shows:

| Row | What it does |
| --- | --- |
| Battery, Power | The battery level, and "Charging", "Full, on the charger" or "On battery" |
| Stay awake on charger | On the charger, the screen never turns off by itself. On battery, the iOS Auto-Lock setting applies either way. On by default |
| Dim in the dark | Kaps sets the brightness from the room's light: the Lowest level in the dark, full brightness in a lit room, and a short fade between. On by default |
| Lowest | The dimmest Kaps goes in the dark, from 0.02 to 0.6. 0.1 by default |
| Light sensor | The current light reading. Around 150 is a lit room; a hand over the top of the iPod reads under 5 |

While Dim in the dark is on and the sensor works, the brightness slider in iOS Settings has no effect inside Kaps. Kaps hands brightness back to iOS whenever it isn't in front or the iPod locks, so the slider applies everywhere else.

## When it goes wrong

- **Home goes to the iOS home screen.** Exit to iOS is on. Tap the Kaps icon to turn it off.
- **Kaps won't let you reach iOS.** Use Exit to iOS, or one of the other ways out in [Recovering the iPod](recovery.md).
- **Light sensor says "Not available" or "Waiting".** Kaps has no reading to use, so it dims to Lowest between 22:00 and 07:00 and uses the iOS brightness setting the rest of the day.
- **A world clock says "Finding its time…".** It needs Wi-Fi once, to learn the city's time zone. It tries again by itself every 5 minutes.
- **The dial says "Set a city in Settings → Weather".** No weather city is chosen yet.
- **The badge says "not updated".** The phone hasn't sent the meetings for an hour. Open the Kaps app on the phone and check it is connected.
- **Weather says the last update failed.** The reason is under it in plain words. With no Wi-Fi the last forecast stays until the next update works; tap Refresh now to try again.
- **Network says the clock is wrong.** Certificates can only be checked against the right date. Set it in iOS Settings → General → Date & Time.
- **Network says the server wants a client certificate.** The certificate files named in the config are missing or not set. See [Connecting Kaps to the platform](connecting-to-the-platform.md).
- **A server you added doesn't show.** Network lists at most 8 servers, Open-Meteo included, and reads the config again each time it checks.
