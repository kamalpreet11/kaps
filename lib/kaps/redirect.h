/* The SpringBoard tweak's rule: when to open Kaps instead of the iOS home screen. */
#ifndef KAPS_REDIRECT_H
#define KAPS_REDIRECT_H

typedef enum {
  KAPS_EVENT_BOOT_FINISHED, /* SpringBoard finished launching */
  KAPS_EVENT_UNLOCKED,      /* the lock screen was unlocked */
  KAPS_EVENT_HOME_PRESSED   /* a single Home click while unlocked */
} kaps_event;

/* Darwin notifications between Kaps and the SpringBoard tweak. */
#define KAPS_NOTIFY_EXIT_TO_IOS "dev.kaps.exit-to-ios" /* Kaps -> tweak: stop redirecting */
#define KAPS_NOTIFY_KAPS_OPENED "dev.kaps.opened"      /* Kaps -> tweak: Kaps is in front */
#define KAPS_NOTIFY_SHOW_HOME "dev.kaps.show-home"     /* tweak -> Kaps: Home was pressed */
#define KAPS_BUNDLE_ID "dev.kaps.app"

typedef enum {
  KAPS_ACTION_NONE,           /* let iOS do what it normally does */
  KAPS_ACTION_OPEN_KAPS,      /* open Kaps instead of the iOS home screen */
  KAPS_ACTION_SHOW_KAPS_HOME  /* Kaps is in front: keep it open and tell it to show its Home page */
} kaps_action;

typedef struct {
  int kaps_installed;
  int kaps_in_front;
  int exit_to_ios; /* set by Exit to iOS; cleared when Kaps opens again, or by a reboot or respring */
} kaps_redirect_state;

kaps_action kaps_redirect(kaps_event event, kaps_redirect_state state);

typedef enum {
  KAPS_SIGNAL_EXIT_TO_IOS, /* System > Settings > Exit to iOS */
  KAPS_SIGNAL_KAPS_OPENED  /* Kaps came to the front, for example from its icon */
} kaps_signal;

/* Whether exit mode is on after a signal from Kaps. */
int kaps_exit_to_ios_after(int exit_to_ios, kaps_signal signal);

#endif
