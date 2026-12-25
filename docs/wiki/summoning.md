---
# The code this page explains. When it changes, gourd verify asks for this page too.
covers:
  - app/KapsSummonView.*
  - companion/app/src/main/**
---

# Summoning the owner

Anyone near the iPod can call you from it. They swipe right from Home, press your picture and hold it for a second. Your Android phone rings, and the iPod says "Kamal has been summoned", with your own name, until you clear it.

## On the iPod

Swipe right from Home. The page to the left of the wallpaper shows your picture, or the first letter of your name until you send one. Hold it and a ring fills around it. Letting go early cancels.

The page says "Calling" for a moment, then "has been summoned". An orange banner says the same on every page of Kaps, and only your phone can take it down.

"Couldn't reach" means the summon didn't get out within 10 seconds, and it won't be sent later. Hold again to retry.

## On the phone

The Kaps app shows your devices. For now that's the iPod, with whether it is online.

- **Clear a summon** with the button on the notification, or in the app. Swiping the notification away leaves the summon on the iPod.
- **Change the picture:** tap the iPod, then **Choose picture**. Drag and pinch until it sits well in the circle, and tap **Send to iPod**.
- **Change the name** in the box under it.

If the iPod is locked or away, it takes the changes the next time it connects. Android keeps a quiet "Listening for summons" notification up while the app runs.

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

3. With the phone connected over USB and USB debugging on, install the app and copy the file to it:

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
| Summons arrive late | Allow background use in the app's Settings. Some phones also have a battery setting of their own for each app |
| The app says the file has no certificate or key | Make the bundle again with `bin/mqtt-ca bundle` |

## Design

[Summon](../architecture/summon.md) has the topics, the rule both sides follow and how each stays connected.
