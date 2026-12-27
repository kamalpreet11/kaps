/* The app registry and the two app slots. */
#include "check.h"
#include "slots.h"

int main(void) {
  kaps_slots slots = kaps_slots_default();
  expect_str("the left slot holds Summon", kaps_slot_app(&slots, KAPS_SLOT_LEFT)->id, "summon");
  expect_str("the right slot holds Glance", kaps_slot_app(&slots, KAPS_SLOT_RIGHT)->id, "glance");
  expect_str("Glance has its title", kaps_app_lookup("glance")->title, "Glance");
  expect_str("the empty app says no app is assigned", kaps_app_lookup("empty")->title, "No app assigned");

  expect_str("an unknown id falls back to the empty app", kaps_app_lookup("no-such-app")->id, "empty");
  expect_str("a missing id falls back to the empty app", kaps_app_lookup(NULL)->id, "empty");

  slots.right = "no-such-app";
  expect_str("a slot holding an unknown id shows the empty app", kaps_slot_app(&slots, KAPS_SLOT_RIGHT)->id, "empty");

  expect_int("the registry lists the empty app, Summon and Glance", kaps_app_count(), 3);
  return check_done();
}
