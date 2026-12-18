#include "nav.h"

kaps_page kaps_nav_swipe(kaps_page current, kaps_swipe swipe) {
  switch (current) {
    case KAPS_PAGE_HOME:
      switch (swipe) {
        case KAPS_SWIPE_UP: return KAPS_PAGE_INPUT;
        case KAPS_SWIPE_DOWN: return KAPS_PAGE_SYSTEM;
        case KAPS_SWIPE_LEFT: return KAPS_PAGE_SLOT_RIGHT;
        case KAPS_SWIPE_RIGHT: return KAPS_PAGE_SLOT_LEFT;
      }
      break;
    case KAPS_PAGE_INPUT: return swipe == KAPS_SWIPE_DOWN ? KAPS_PAGE_HOME : current;
    case KAPS_PAGE_SYSTEM: return swipe == KAPS_SWIPE_UP ? KAPS_PAGE_HOME : current;
    case KAPS_PAGE_SLOT_LEFT: return swipe == KAPS_SWIPE_LEFT ? KAPS_PAGE_HOME : current;
    case KAPS_PAGE_SLOT_RIGHT: return swipe == KAPS_SWIPE_RIGHT ? KAPS_PAGE_HOME : current;
  }
  return current;
}

kaps_page kaps_nav_home(kaps_page current) {
  (void)current;
  return KAPS_PAGE_HOME;
}

kaps_edge kaps_nav_edge(kaps_page page) {
  switch (page) {
    case KAPS_PAGE_INPUT: return KAPS_EDGE_BOTTOM;
    case KAPS_PAGE_SYSTEM: return KAPS_EDGE_TOP;
    case KAPS_PAGE_SLOT_LEFT: return KAPS_EDGE_LEFT;
    case KAPS_PAGE_SLOT_RIGHT: return KAPS_EDGE_RIGHT;
    case KAPS_PAGE_HOME: break;
  }
  return KAPS_EDGE_NONE;
}
