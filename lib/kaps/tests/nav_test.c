/* The page rules: which swipe opens which page, and how to get back to Home. */
#include "check.h"
#include "nav.h"

int main(void) {
  expect_int("swipe up from Home opens Input", kaps_nav_swipe(KAPS_PAGE_HOME, KAPS_SWIPE_UP), KAPS_PAGE_INPUT);
  expect_int("swipe down from Home opens System", kaps_nav_swipe(KAPS_PAGE_HOME, KAPS_SWIPE_DOWN), KAPS_PAGE_SYSTEM);
  expect_int("swipe left from Home opens the right slot",
             kaps_nav_swipe(KAPS_PAGE_HOME, KAPS_SWIPE_LEFT), KAPS_PAGE_SLOT_RIGHT);
  expect_int("swipe right from Home opens the left slot",
             kaps_nav_swipe(KAPS_PAGE_HOME, KAPS_SWIPE_RIGHT), KAPS_PAGE_SLOT_LEFT);

  expect_int("swipe down from Input returns Home", kaps_nav_swipe(KAPS_PAGE_INPUT, KAPS_SWIPE_DOWN), KAPS_PAGE_HOME);
  expect_int("swipe up from System returns Home", kaps_nav_swipe(KAPS_PAGE_SYSTEM, KAPS_SWIPE_UP), KAPS_PAGE_HOME);
  expect_int("swipe right from the right slot returns Home",
             kaps_nav_swipe(KAPS_PAGE_SLOT_RIGHT, KAPS_SWIPE_RIGHT), KAPS_PAGE_HOME);
  expect_int("swipe left from the left slot returns Home",
             kaps_nav_swipe(KAPS_PAGE_SLOT_LEFT, KAPS_SWIPE_LEFT), KAPS_PAGE_HOME);

  expect_int("swipe left from the right slot stays put",
             kaps_nav_swipe(KAPS_PAGE_SLOT_RIGHT, KAPS_SWIPE_LEFT), KAPS_PAGE_SLOT_RIGHT);
  expect_int("swipe left from Input stays put", kaps_nav_swipe(KAPS_PAGE_INPUT, KAPS_SWIPE_LEFT), KAPS_PAGE_INPUT);
  expect_int("swipe down from System stays put", kaps_nav_swipe(KAPS_PAGE_SYSTEM, KAPS_SWIPE_DOWN), KAPS_PAGE_SYSTEM);
  expect_int("swipe up from Input stays put", kaps_nav_swipe(KAPS_PAGE_INPUT, KAPS_SWIPE_UP), KAPS_PAGE_INPUT);

  expect_int("Home from System returns Home", kaps_nav_home(KAPS_PAGE_SYSTEM), KAPS_PAGE_HOME);
  expect_int("Home from Home stays Home", kaps_nav_home(KAPS_PAGE_HOME), KAPS_PAGE_HOME);

  expect_int("Home's page sits in the middle", kaps_nav_edge(KAPS_PAGE_HOME), KAPS_EDGE_NONE);
  expect_int("Input slides in from the bottom", kaps_nav_edge(KAPS_PAGE_INPUT), KAPS_EDGE_BOTTOM);
  expect_int("System slides in from the top", kaps_nav_edge(KAPS_PAGE_SYSTEM), KAPS_EDGE_TOP);
  expect_int("the right slot slides in from the right", kaps_nav_edge(KAPS_PAGE_SLOT_RIGHT), KAPS_EDGE_RIGHT);
  expect_int("the left slot slides in from the left", kaps_nav_edge(KAPS_PAGE_SLOT_LEFT), KAPS_EDGE_LEFT);
  /* Left alone, Kaps moves between the wallpaper and Glance by itself. */
  expect_int("Home stays 2 minutes", kaps_nav_stay(KAPS_PAGE_HOME, 1), 120);
  expect_int("then Glance comes", kaps_nav_after_stay(KAPS_PAGE_HOME, 1), KAPS_PAGE_SLOT_RIGHT);
  expect_int("Glance stays 1 minute", kaps_nav_stay(KAPS_PAGE_SLOT_RIGHT, 1), 60);
  expect_int("then Home comes back", kaps_nav_after_stay(KAPS_PAGE_SLOT_RIGHT, 1), KAPS_PAGE_HOME);
  expect_int("Summon goes back to Home after 2 minutes", kaps_nav_stay(KAPS_PAGE_SLOT_LEFT, 1), 120);
  expect_int("to Home", kaps_nav_after_stay(KAPS_PAGE_SLOT_LEFT, 1), KAPS_PAGE_HOME);
  expect_int("System goes back to Home after 2 minutes", kaps_nav_stay(KAPS_PAGE_SYSTEM, 1), 120);
  expect_int("to Home too", kaps_nav_after_stay(KAPS_PAGE_SYSTEM, 1), KAPS_PAGE_HOME);
  expect_int("the chat is never left", kaps_nav_stay(KAPS_PAGE_INPUT, 1), 0);
  expect_int("and leads nowhere", kaps_nav_after_stay(KAPS_PAGE_INPUT, 1), KAPS_PAGE_INPUT);
  expect_int("without Glance in the right slot, Home is never left", kaps_nav_stay(KAPS_PAGE_HOME, 0), 0);
  expect_int("and leads nowhere", kaps_nav_after_stay(KAPS_PAGE_HOME, 0), KAPS_PAGE_HOME);
  expect_int("another app in the right slot goes back to Home after 2 minutes", kaps_nav_stay(KAPS_PAGE_SLOT_RIGHT, 0), 120);
  return check_done();
}
