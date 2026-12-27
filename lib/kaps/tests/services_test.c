/* The core-services registry and lifecycle. */
#include "check.h"
#include "services.h"

int main(void) {
  expect_true("at least one service is registered", kaps_service_count() >= 1);
  expect_str("the network service is registered", kaps_service_lookup("network")->title, "Network");
  expect_str("the weather service is registered", kaps_service_lookup("weather")->title, "Weather");
  expect_str("the chat service is registered", kaps_service_lookup("chat")->title, "Chat");
  expect_str("the summon service is registered", kaps_service_lookup("summon")->title, "Summon");
  expect_str("the glance service is registered", kaps_service_lookup("glance") ? kaps_service_lookup("glance")->title : NULL, "Glance");
  expect_true("an unknown id is NULL", kaps_service_lookup("nope") == NULL);
  expect_true("a NULL id is NULL", kaps_service_lookup(NULL) == NULL);
  expect_true("an index past the end is NULL", kaps_service_at(kaps_service_count()) == NULL);

  expect_int("services run with Kaps in front and unlocked", kaps_services_should_run(1, 0), 1);
  expect_int("services stop when the iPod locks", kaps_services_should_run(1, 1), 0);
  expect_int("services stop when Kaps leaves the front", kaps_services_should_run(0, 0), 0);
  expect_int("nothing runs while locked in the background", kaps_services_should_run(0, 1), 0);

  char dir[128];
  kaps_service_state_dir("/var/mobile/Library/Kaps", "weather", dir, sizeof dir);
  expect_str("each service has its own state folder", dir, "/var/mobile/Library/Kaps/services/weather");
  expect_int("an id with a slash gets no folder", (long)kaps_service_state_dir("/r", "a/b", dir, sizeof dir), 0);
  expect_int("an id with .. gets no folder", (long)kaps_service_state_dir("/r", "..", dir, sizeof dir), 0);
  expect_int("an empty id gets no folder", (long)kaps_service_state_dir("/r", "", dir, sizeof dir), 0);
  expect_int("a path that doesn't fit gets no folder", (long)kaps_service_state_dir("/root", "weather", dir, 8), 0);
  return check_done();
}
