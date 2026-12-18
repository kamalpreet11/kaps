/* The power rules: desk mode on the charger, phone behaviour on battery. */
#ifndef KAPS_POWER_H
#define KAPS_POWER_H

typedef struct {
  int on_charger;            /* charging or full */
  int stay_awake_on_charger; /* the switch in System > Power */
  int locked;                /* screen locked or Kaps inactive */
} kaps_power_input;

typedef struct {
  int keep_screen_on; /* turn the idle timer off */
  int timers_running; /* clock tick and brightness polling */
} kaps_power_decision;

kaps_power_decision kaps_power_decide(kaps_power_input in);

#endif
