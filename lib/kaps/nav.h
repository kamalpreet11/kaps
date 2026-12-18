/* The page rules. Home sits in the middle; each swipe from Home opens one page,
 * and the opposite swipe (or the Home button) returns to Home. */
#ifndef KAPS_NAV_H
#define KAPS_NAV_H

typedef enum {
  KAPS_PAGE_HOME,
  KAPS_PAGE_INPUT,      /* swipe up: sits below Home */
  KAPS_PAGE_SYSTEM,     /* swipe down: sits above Home */
  KAPS_PAGE_SLOT_LEFT,  /* swipe right: sits left of Home */
  KAPS_PAGE_SLOT_RIGHT  /* swipe left: sits right of Home */
} kaps_page;

typedef enum { KAPS_SWIPE_UP, KAPS_SWIPE_DOWN, KAPS_SWIPE_LEFT, KAPS_SWIPE_RIGHT } kaps_swipe;

typedef enum { KAPS_EDGE_NONE, KAPS_EDGE_TOP, KAPS_EDGE_BOTTOM, KAPS_EDGE_LEFT, KAPS_EDGE_RIGHT } kaps_edge;

/* The page to show after a swipe. A swipe that leads nowhere returns `current`. */
kaps_page kaps_nav_swipe(kaps_page current, kaps_swipe swipe);

/* The page to show after the Home button. */
kaps_page kaps_nav_home(kaps_page current);

/* The screen edge a page slides in from. */
kaps_edge kaps_nav_edge(kaps_page page);

#endif
