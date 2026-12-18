#include "redirect.h"

kaps_action kaps_redirect(kaps_event event, kaps_redirect_state state) {
  if (!state.kaps_installed || state.exit_to_ios) return KAPS_ACTION_NONE;
  if (state.kaps_in_front) return event == KAPS_EVENT_HOME_PRESSED ? KAPS_ACTION_SHOW_KAPS_HOME : KAPS_ACTION_NONE;
  return KAPS_ACTION_OPEN_KAPS;
}

int kaps_exit_to_ios_after(int exit_to_ios, kaps_signal signal) {
  switch (signal) {
    case KAPS_SIGNAL_EXIT_TO_IOS: return 1;
    case KAPS_SIGNAL_KAPS_OPENED: return 0;
  }
  return exit_to_ios;
}
