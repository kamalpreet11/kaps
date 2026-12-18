# Recovering the iPod

Use this page to bring the iPod back to a clean, stock iOS 4.2.1 whatever state it's in: a broken jailbreak, a boot loop, or an app that won't let go of the screen. The whole thing takes about 20 minutes and needs only a Mac with Finder.

## Get out of Kaps without a restore

Kaps takes over the Home button, but none of these ways out erases anything. Try them in this order:

1. **Exit to iOS.** In Kaps, swipe down, then tap Settings → Exit to iOS. The iOS home screen appears, and Home goes there too until you open Kaps again or the iPod restarts.
2. **Remove Kaps over SSH.** From the Mac, run `make uninstall`. It deletes Kaps and its tweak and restarts SpringBoard to stock. By hand, the same thing is `rm -f /Library/MobileSubstrate/DynamicLibraries/KapsTweak.*` as root, then `sbreload`.
3. **Substrate safe mode.** Hold volume up while the iPod boots, and keep holding until the home screen appears. iOS starts with every tweak off, Kaps's included. Restart normally to leave it.
4. **Restore stock iOS**, as described below, when nothing else works.

If Kaps itself crashes, the iPod shows the iOS home screen and stays there until Home is pressed or the iPod is unlocked.

## The device

| | |
| --- | --- |
| Model | iPod touch 2nd generation, MB531 (`iPod2,1`, board `n72ap`) |
| iOS | 4.2.1, build 8C148, the last release for this model |
| Bootrom | `iBoot-240.4` (old bootrom) |

This bootrom has a flaw in read-only chip memory that no software update can remove, so DFU mode always works and a jailbreak boots on its own without a computer. Check it in DFU mode with `irecovery -q`: the `SRTG` line reads `iBoot-240.4`.

## Before you start

- Plug the iPod straight into the Mac if you can. DFU mode and restores on devices this old can fail through a USB hub or dock. If the Mac doesn't see the iPod through the dock, switch to a direct cable.
- Keep the cable in the whole time. The iPod only stays in DFU mode while it's connected to a computer.
- A restore erases everything on the iPod.
- Optional tools, for checking what mode the iPod is in: `brew install libimobiledevice libirecovery`.

## Enter DFU mode

1. Hold Power and Home together for 10 seconds. The screen goes off, and the Apple logo may flash; keep holding.
2. Let go of Power and keep holding Home for another 10 seconds.
3. Let go of Home.

A completely black screen means it worked. Finder shows the iPod in DFU mode, and `irecovery -q` prints `MODE: DFU`.

An Apple logo means Power was held too long. A cable pointing at an iTunes logo is recovery mode, not DFU. In both cases, hold Power and Home until the iPod restarts, then try again. It often takes two or three tries to get the timing right.

Never use "hold Home while powering on" as a shortcut: that puts the iPod in recovery mode, and getting out of recovery mode needs a computer.

## Leave DFU mode

Hold Power and Home together for about 10 seconds, until the Apple logo appears. A cold boot takes 30 to 60 seconds on this iPod, so a long Apple logo is normal.

## Restore stock iOS 4.2.1

1. Put the iPod in DFU mode.
2. Click the iPod in Finder's sidebar. If a Restore or Update dialog appears, choose Restore.
3. Leave it alone for 10 to 15 minutes. Don't unplug the cable or let the Mac sleep. The iPod shows a progress bar under the Apple logo and restarts by itself.

Finder downloads the restore file from Apple and doesn't let you pick a local one. It keeps a copy at `~/Library/iTunes/iPod Software Updates/iPod2,1_4.2.1_8C148_Restore.ipsw`.

| Restore file | Value |
| --- | --- |
| Name | `iPod2,1_4.2.1_8C148_Restore.ipsw` |
| Size | 363553480 bytes |
| SHA-1 | `b9efddc7bb4350c237a8d3846af61bbfc8a2f647` |

Check a copy with `shasum -a 1 <file>`. To see whether Apple still signs 4.2.1, check `https://api.ipsw.me/v4/device/iPod2,1?type=ipsw`. Keep your own copy outside the repo; restore files are never committed.

## Activate after a restore

After a restore, the iPod shows a cable pointing at an iTunes logo. This is the activation screen, not recovery mode: `ideviceinfo -k ActivationState` reads `Unactivated`.

Click the iPod in Finder's sidebar and set it up as new. The iPod moves to its home screen, and `ideviceinfo -k ActivationState` reads `Activated`.
