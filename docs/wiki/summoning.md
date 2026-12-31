---
# The code this page explains. When it changes, gourd verify asks for this page too.
covers:
  - app/KapsSummonView.*
  - companion/app/src/main/**
---

# Summoning the owner

Anyone near the iPod can call you from it. They swipe right from Home, press your picture and hold it for a second. Your Android phone rings, and the iPod says "Kamal has been summoned", with your own name, until you clear it.

## On the iPod

Swipe right from Home. The page to the left of the wallpaper shows your picture in the middle of the screen, or the first letter of your name until you send one. "PRESS AND HOLD TO SUMMON" curves round the top of it, and your name sits on a plate at its lower edge. Hold the picture and a ring fills around it. A hold on the ring, the curved words or the name counts too, and letting go early cancels.

The curved words turn amber and read "CALLING" with your name for a moment, then your name and "HAS BEEN SUMMONED", with "Waiting for an answer" at the bottom of the page. An orange banner says the same on every page of Kaps, and only your phone can take it down.

"COULDN'T REACH" means the summon didn't get out within 10 seconds, and it won't be sent later. Hold again to retry.

## On the phone

The Kaps app shows your devices. For now that's the iPod, with whether it is online.

- **Clear a summon** with the button on the notification, or in the app. Swiping the notification away leaves the summon on the iPod.
- **Change the picture:** tap the iPod, then **Choose picture**. Drag and pinch until it sits well in the circle, and tap **Send to iPod**.
- **Change the name** in the box under it.

### Meetings on the iPod

Turn on **Meetings on the iPod** on the iPod's screen in the app and allow calendar access. The app then tells the iPod when your meetings start and end for the next 24 hours, and nothing else about them: no titles, people or places. The iPod counts down to the next one on the Glance page and turns amber while one is on ([Using Kaps](using-kaps.md#during-a-meeting)).

Every calendar on the phone counts at first. To pick, tap **Choose** beside **Calendars**: tick as many as you want, with **All** and **None** to set the whole list, then tap **Done**. Nothing changes until Done, and Cancel leaves the choice as it was. If you tick only some, a calendar added to the phone later is left out until you tick it.

All-day events, ones you declined, cancelled ones and ones marked free don't count. Under the calendars the app shows the next meeting the iPod will hear of and when it last sent the list ("Sent to the iPod at 11:52 PM"). Turning the switch off clears the iPod's list, which also ends an amber screen.

If the iPod is locked or away, it takes the changes the next time it connects. Android keeps a quiet "Listening for summons" notification up while the app runs. It says "Not connected" when the app has no connection.

### When the broker can't be reached

Kaps tries once. If that fails, or the connection drops later, you get a "Kaps can't reach the broker" notification and Kaps stops trying, which saves the battery. Summons and meetings don't get through until you reconnect. Tap the notification to open Devices, then tap **Reconnect**. If the broker still doesn't answer, the notification comes back.

You don't need to do anything when the phone loses its internet or moves between Wi-Fi and mobile data. Kaps connects once the new network works.

## Setting it up

You need the iPod's broker login in `kaps.conf` ([Connecting Kaps to the platform](connecting-to-the-platform.md)) and one setup file for the phone.

1. In the platform repository, issue the phone's certificate and make the file it imports:

   ```bash
   bin/mqtt-ca issue kaps-phone && bin/mqtt-ca bundle kaps-phone
   ```

2. Put these lines above the certificate in that bundle, and save it as `kaps-phone.kaps-setup`. The password is `MQTT_KAPS_PHONE_PASSWORD` from the platform's `mqtt/.env`:

   ```
   mqtt.url = wss://mqtt.<domain>/
   mqtt.user = kaps-phone
   mqtt.password = <password>
   ```

3. With the phone connected over USB and USB debugging on, install the app and copy the file to it. The app goes to the phone's main user only, so a phone with a work profile, Secure Folder or dual apps gets one copy:

   ```bash
   make companion-install
   ```

   ```bash
   adb push kaps-phone.kaps-setup /sdcard/Download/
   ```

4. Open Kaps on the phone, tap **Import setup file** and pick it. Then allow notifications and background use when the app asks.
5. Delete the file from the phone. It opens the broker to whoever has it, so keep it out of this repository too.

## When it goes wrong

| What you see | What to do |
| --- | --- |
| "Summon isn't set up" on the iPod | Add the five `mqtt` lines to `kaps.conf`, then lock and unlock the iPod |
| "Couldn't reach" on the iPod | Check its Wi-Fi. Settings → Network shows whether it reaches the broker |
| The phone says the iPod is "Offline or locked" | Unlock the iPod with Kaps in front |
| "Couldn't clear it" on the phone | The phone is offline. The summon stays until you try again |
| The switch for meetings turns itself off | The app has no calendar access. Allow it in the phone's settings for Kaps |
| "Kaps can't reach the broker" on the phone | Check that the broker is running on the platform, then tap **Reconnect** in the app |
| Summons arrive late | Allow background use in the app's Settings. Some phones also have a battery setting of their own for each app |
| The app says the file has no certificate or key | Make the bundle again with `bin/mqtt-ca bundle` |

## Design

[Summon](../architecture/summon.md) has the topics, the rule both sides follow and how each stays connected.
