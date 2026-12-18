#include "power.h"

kaps_power_decision kaps_power_decide(kaps_power_input in) {
  kaps_power_decision d;
  d.timers_running = !in.locked;
  d.keep_screen_on = !in.locked && in.on_charger && in.stay_awake_on_charger;
  return d;
}
