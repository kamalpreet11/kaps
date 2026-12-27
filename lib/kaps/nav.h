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

/* Left alone, Kaps moves by itself: between Home and Glance, and back to Home
 * from a page someone walked away from. `glance_right` says Glance is in the
 * right slot. */
#define KAPS_NAV_STAY_HOME 120   /* seconds: long enough to see a train leave and the next arrive */
#define KAPS_NAV_STAY_GLANCE 60
#define KAPS_NAV_STAY_IDLE 120

/* Seconds a page stays with no touch before Kaps moves: 0 for a page it never leaves. */
long kaps_nav_stay(kaps_page page, int glance_right);
/* The page Kaps goes to then; the same page if it never leaves. */
kaps_page kaps_nav_after_stay(kaps_page page, int glance_right);

/* The screen edge a page slides in from. */
kaps_edge kaps_nav_edge(kaps_page page);

#endif
