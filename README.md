<p align="center">
  <img src="docs/logo.png" width="160" alt="The Kaps logo: an amber K with a spark on the screen of a small gadget">
</p>

# Kaps

**Kaps is a mini desk agent that helps you with AI-powered, glanceable information.**

It turns an old iPod touch into a small screen for your desk that already has the answer you were about to look up: what it's like outside, how long until your next meeting, what time it is for the people you work with. For anything else there is an AI agent one swipe away.

![Four Kaps screens: the city wallpaper, the Glance page, the meeting screen and the Summon page](docs/screenshots/hero.png)

## The scene outside is the real weather

Home is a clock over a city seen from a balcony. It isn't a looping video. Every frame is mixed on the iPod from painted layers, by rules that read the live weather for your city:

- **The sun and moon keep your city's hours.** They rise and set at today's real sunrise and sunset, and the sky moves through day, golden hour, blue hour and night with them. The moon shows tonight's phase.
- **The sky is the sky you'd see.** Clear, part cloud, overcast, fog, rain, storm or snow, whichever the forecast says it is now.
- **The city reacts.** Windows and string lights come on as it gets dark. Rain wets the streets. Snow falls, then lies on the roofs.
- **The billboard is a thermometer.** Its number is what it feels like outside, and its colour changes with it.
- **It never stands still.** Trains run on the elevated line, cars and people cross the street, and a cat or a beagle sleeps on the balcony.

<p>
  <img src="docs/screenshots/home-day.png" width="200" alt="The city on a clear day">
  <img src="docs/screenshots/home-golden-hour.png" width="200" alt="The city at golden hour">
  <img src="docs/screenshots/home-rain.png" width="200" alt="The city in the rain">
  <img src="docs/screenshots/home-snow.png" width="200" alt="The city on a snowy night">
</p>

Tap the tab with your city's name and a 7-day forecast slides up. Tap a day in it and the city shows that day's weather for half a minute. Turn the iPod on its side and the whole scene turns with it.

<p>
  <img src="docs/screenshots/home-forecast.png" width="200" alt="The 7-day forecast over the city">
  <img src="docs/screenshots/home-sideways-day.png" width="300" alt="The city with the iPod on its side">
  <img src="docs/screenshots/home-sideways-night.png" width="300" alt="The city on its side on a snowy night">
</p>

## The day, on one dial

Swipe left for Glance. The dial in the middle is today where you live, with midnight at the top and noon at the bottom. Its ring is coloured like the sky: dark at night, orange at sunrise and sunset, blue in daylight, each at the minute it really happens. A red hand marks now, and the moon in the centre is lit exactly as far as tonight's moon.

Under it are the times in two other cities, which you choose on the iPod itself. Kaps keeps them right through every daylight saving change.

<p>
  <img src="docs/screenshots/glance.png" width="200" alt="The Glance page">
  <img src="docs/screenshots/world-clock-search.png" width="200" alt="Choosing a city for a world clock">
  <img src="docs/screenshots/glance-sideways.png" width="300" alt="The Glance page with the iPod on its side">
</p>

## It knows when your next meeting is

The Kaps app on your Android phone reads your calendar and tells the iPod when your meetings start and end. Nothing else about them leaves the phone: no titles, no people, no places.

Your tile counts down to the next meeting and warms up as it gets close. It is dark while the meeting is more than an hour away, amber inside the hour and red for the last five minutes.

<p>
  <img src="docs/screenshots/glance-meeting-2h.png" width="200" alt="Two hours to the next meeting">
  <img src="docs/screenshots/glance-meeting-38m.png" width="200" alt="38 minutes to the next meeting, in amber">
  <img src="docs/screenshots/glance-meeting-3m.png" width="200" alt="Three minutes to the next meeting, in red">
</p>

## It tells people when you'll be back

When a meeting starts, the whole screen turns amber and says when you'll be back. Anyone who walks up to your desk has their answer without knocking.

<p>
  <img src="docs/screenshots/meeting.png" width="200" alt="The amber meeting screen">
</p>

## Anyone can call you over

Swipe right and there is your picture, with "press and hold to summon" curved round it. A one-second hold rings your phone. The iPod says you've been summoned until you clear it on the phone. The same hold works on the meeting screen, for the things that can't wait.

<p>
  <img src="docs/screenshots/summon.png" width="200" alt="The Summon page">
  <img src="docs/screenshots/summon-calling.png" width="200" alt="Calling the owner">
  <img src="docs/screenshots/summon-summoned.png" width="200" alt="The owner has been summoned">
  <img src="docs/screenshots/meeting-summoned.png" width="200" alt="Summoned from the meeting screen">
</p>

## An AI agent, one swipe away

Swipe up and you are talking to an AI agent that runs on your own server. It answers questions, searches the web for anything current, and knows the weather in any city. The picture below is a real answer, found on the web a few seconds after the question was sent.

It also has a memory, and you stay in charge of it. Tell it to remember something and a "Remembered" line shows under its answer. Ask "What do you know about me?" to see everything it holds, and say "Forget my home city" to delete something.

<p>
  <img src="docs/screenshots/chat.png" width="200" alt="The agent answering a question about a recent match, after searching the web">
</p>

## It looks after itself

- Left alone, it moves between the city and Glance by itself, so each gets its turn on the screen.
- It stays awake on the charger and dims itself when the room goes dark.
- It keeps the last forecast, so it still has something to show when the Wi-Fi drops.

## What you need

- An iPod touch, 2nd generation, on iOS 4.2.1 and jailbroken.
- A Mac to build Kaps and put it on the iPod.
- An Android phone for the Kaps app, if you want the meeting countdown and Summon.
- A small server of your own, if you want the chat and Summon. The weather needs only Wi-Fi.

[Getting started](docs/wiki/getting-started.md) walks through all of it, and [Using Kaps](docs/wiki/using-kaps.md) explains every screen. Every picture on this page was taken from the iPod and is in [docs/screenshots](docs/screenshots/).

## Changing the code

Kaps is built with AI coding agents, and every change follows the same loop, described in [Working on Kaps](docs/wiki/working-on-kaps.md): a branch, a plan, tests first, then code, then docs. The design is in [docs/architecture](docs/architecture/overview.md) and the reasons behind it are in [docs/adr](docs/adr/).

This repository is public, and a privacy scan blocks any push that would leak personal data. Read [Keeping personal data out of the repo](docs/wiki/privacy.md) before your first commit.
