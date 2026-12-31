---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: fix/broker-reconnect
tests: affected
---

# Reconnecting to the broker by hand

## Goal

When the broker is down, the phone app connects again without a pause and drains the battery. It should try once, tell the owner with a notification, and wait for them to tap Reconnect.

## Acceptance criteria

- [x] A connection that fails is not tried again by the app. Neither the nine-minute alarm nor a new network starts another attempt.
- [x] A failure shows a notification, and tapping it opens the Devices screen.
- [x] The Devices screen shows a Reconnect button after a failure. It makes one attempt; if that works, the button and the notification go.
- [x] A phone without internet doesn't count as a broker failure: the app waits without a notification and makes one attempt when a network arrives. Moving to another network gets one attempt too.

## Test list

- Unit: `a_failed_connection_is_not_tried_again` in `BrokerTest` counts the connections a server that drops each one receives.
- Unit: `reconnect_makes_one_more_attempt` in `BrokerTest`.
- Unit: `a_new_network_or_a_check_does_not_undo_a_failure` in `BrokerTest`.
- Unit: `without_a_network_it_waits_and_then_tries_once` in `BrokerTest`.
- Unit: `losing_the_connection_on_the_same_network_is_a_failure`, `another_network_gets_one_attempt` and `no_network_means_waiting` in `BrokerTest` prove the rule for a connection that worked and then dropped.
- The notification, the screen it opens and the button are checked on the owner's phone, with the broker stopped and then started.

## Wiki

- update `docs/architecture/summon.md`: how the phone connects, when it stops and what the owner sees.
- update `docs/wiki/summoning.md`: the notification and the Reconnect button.
- update `docs/wiki/running-tests.md`: what the phone app's tests cover.
- keep `docs/architecture/build-and-install.md`: the phone app builds and installs with the same commands.

## Out of scope

- The iPod's own link, which waits 2 to 60 seconds between attempts.
- Why the broker stayed down after a reboot: that is fixed in the platform repository.
