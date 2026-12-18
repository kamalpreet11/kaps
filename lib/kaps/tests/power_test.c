/* The power rules: when the screen stays awake and when timers run. */
#include "check.h"
#include "power.h"

static kaps_power_decision decide(int on_charger, int stay_awake, int locked) {
  kaps_power_input in = {on_charger, stay_awake, locked};
  return kaps_power_decide(in);
}

int main(void) {
  expect_int("on the charger with the switch on, the screen stays awake", decide(1, 1, 0).keep_screen_on, 1);
  expect_int("on the charger with the switch off, Auto-Lock applies", decide(1, 0, 0).keep_screen_on, 0);
  expect_int("on battery, Auto-Lock applies", decide(0, 1, 0).keep_screen_on, 0);
  expect_int("unlocked, the timers run", decide(0, 1, 0).timers_running, 1);
  expect_int("locked, no timers run", decide(1, 1, 1).timers_running, 0);
  expect_int("locked, nothing holds the screen awake", decide(1, 1, 1).keep_screen_on, 0);
  return check_done();
}
