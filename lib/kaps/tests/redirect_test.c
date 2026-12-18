/* The SpringBoard tweak's rule: when to open Kaps instead of the iOS home screen. */
#include "check.h"
#include "redirect.h"

static kaps_redirect_state state(int installed, int in_front, int exit_to_ios) {
  kaps_redirect_state s = {installed, in_front, exit_to_ios};
  return s;
}

int main(void) {
  expect_int("opens Kaps when SpringBoard finishes booting",
             kaps_redirect(KAPS_EVENT_BOOT_FINISHED, state(1, 0, 0)), KAPS_ACTION_OPEN_KAPS);
  expect_int("opens Kaps when Home is pressed in another app",
             kaps_redirect(KAPS_EVENT_HOME_PRESSED, state(1, 0, 0)), KAPS_ACTION_OPEN_KAPS);
  expect_int("tells Kaps to show its Home page when Home is pressed in Kaps",
             kaps_redirect(KAPS_EVENT_HOME_PRESSED, state(1, 1, 0)), KAPS_ACTION_SHOW_KAPS_HOME);
  expect_int("leaves boot to iOS when Kaps is not installed",
             kaps_redirect(KAPS_EVENT_BOOT_FINISHED, state(0, 0, 0)), KAPS_ACTION_NONE);
  expect_int("leaves Home to iOS when Kaps is not installed",
             kaps_redirect(KAPS_EVENT_HOME_PRESSED, state(0, 0, 0)), KAPS_ACTION_NONE);
  expect_int("leaves Home to iOS after Exit to iOS",
             kaps_redirect(KAPS_EVENT_HOME_PRESSED, state(1, 0, 1)), KAPS_ACTION_NONE);
  expect_int("lets Home quit Kaps after Exit to iOS",
             kaps_redirect(KAPS_EVENT_HOME_PRESSED, state(1, 1, 1)), KAPS_ACTION_NONE);
  expect_int("leaves boot to iOS after Exit to iOS",
             kaps_redirect(KAPS_EVENT_BOOT_FINISHED, state(1, 0, 1)), KAPS_ACTION_NONE);
  expect_int("opens Kaps on unlock when the iOS home screen is showing",
             kaps_redirect(KAPS_EVENT_UNLOCKED, state(1, 0, 0)), KAPS_ACTION_OPEN_KAPS);
  expect_int("does nothing on unlock when Kaps is already in front",
             kaps_redirect(KAPS_EVENT_UNLOCKED, state(1, 1, 0)), KAPS_ACTION_NONE);
  expect_int("leaves unlock to iOS after Exit to iOS",
             kaps_redirect(KAPS_EVENT_UNLOCKED, state(1, 0, 1)), KAPS_ACTION_NONE);
  expect_int("Exit to iOS turns exit mode on", kaps_exit_to_ios_after(0, KAPS_SIGNAL_EXIT_TO_IOS), 1);
  expect_int("opening Kaps again ends exit mode", kaps_exit_to_ios_after(1, KAPS_SIGNAL_KAPS_OPENED), 0);
  expect_int("opening Kaps outside exit mode changes nothing", kaps_exit_to_ios_after(0, KAPS_SIGNAL_KAPS_OPENED), 0);
  return check_done();
}
