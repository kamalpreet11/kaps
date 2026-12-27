/* The summon rule and its payloads. */
#include <stdlib.h>

#include "check.h"
#include "summon.h"

#define A "0123456789abcdef0123456789abcdef"
#define B "ffffffffffffffffffffffffffffffff"

static int owner_of(const char *json, char owner[KAPS_OWNER_SIZE]) { return kaps_summon_read_owner(json, strlen(json), owner); }
static int id_of(const char *json, char id[KAPS_SUMMON_ID_SIZE]) { return kaps_summon_read_id(json, strlen(json), id); }

int main(void) {
  kaps_summon s;
  char text[160];
  kaps_summon_init(&s);
  expect_int("nothing at first", kaps_summon_state_of(&s), KAPS_SUMMON_IDLE);
  kaps_summon_title(&s, "Sam", text, sizeof text);
  expect_str("the title at rest", text, "Summon Sam");
  kaps_summon_detail(&s, text, sizeof text);
  expect_str("the line at rest", text, "Press and hold");
  kaps_summon_meeting_line(&s, "Sam", text, sizeof text);
  expect_str("the meeting screen's line at rest names the owner", text, "Press and hold to summon Sam");

  expect_int("a hold starts a summon", kaps_summon_begin(&s, A), 1);
  expect_int("it is on its way", kaps_summon_state_of(&s), KAPS_SUMMON_SENDING);
  kaps_summon_title(&s, "Sam", text, sizeof text);
  expect_str("the title says so", text, "Calling Sam");
  kaps_summon_meeting_line(&s, "Sam", text, sizeof text);
  expect_str("the meeting screen says it is calling", text, "Calling Sam");
  expect_int("a second hold does nothing", kaps_summon_begin(&s, B), 0);
  kaps_summon_confirmed(&s, B);
  expect_int("another id confirms nothing", kaps_summon_state_of(&s), KAPS_SUMMON_SENDING);
  kaps_summon_confirmed(&s, A);
  expect_int("the broker has it", kaps_summon_state_of(&s), KAPS_SUMMON_ACTIVE);
  kaps_summon_title(&s, "Sam", text, sizeof text);
  expect_str("the title and banner", text, "Sam has been summoned");
  kaps_summon_meeting_line(&s, "Sam", text, sizeof text);
  expect_str("the meeting screen says the owner was summoned", text, "Sam has been summoned");
  expect_int("a hold while summoned does nothing", kaps_summon_begin(&s, B), 0);

  kaps_summon_heard_clear(&s, B);
  expect_int("an old clear leaves it", kaps_summon_state_of(&s), KAPS_SUMMON_ACTIVE);
  kaps_summon_heard_clear(&s, A);
  expect_int("its own clear ends it", kaps_summon_state_of(&s), KAPS_SUMMON_IDLE);
  kaps_summon_heard(&s, A);
  expect_int("hearing it again doesn't bring it back", kaps_summon_state_of(&s), KAPS_SUMMON_IDLE);

  kaps_summon_begin(&s, B);
  kaps_summon_give_up(&s);
  expect_int("a summon that couldn't go has failed", kaps_summon_state_of(&s), KAPS_SUMMON_FAILED);
  kaps_summon_title(&s, "Sam", text, sizeof text);
  expect_str("the title says who", text, "Couldn't reach Sam");
  kaps_summon_detail(&s, text, sizeof text);
  expect_str("the line says what to do", text, "Try again.");
  kaps_summon_meeting_line(&s, "Sam", text, sizeof text);
  expect_str("the meeting screen says it failed, in one line", text, "Couldn't reach Sam. Try again.");
  kaps_summon_confirmed(&s, B);
  expect_int("a confirmation after that is ignored", kaps_summon_state_of(&s), KAPS_SUMMON_FAILED);
  kaps_summon_heard(&s, B);
  expect_int("but the broker's own word counts", kaps_summon_state_of(&s), KAPS_SUMMON_ACTIVE);

  kaps_summon_init(&s);
  kaps_summon_begin(&s, A);
  kaps_summon_heard(&s, A);
  expect_int("hearing the one on its way settles it", kaps_summon_state_of(&s), KAPS_SUMMON_ACTIVE);
  kaps_summon_init(&s);
  kaps_summon_begin(&s, B);
  kaps_summon_heard(&s, A);
  expect_int("hearing an older one leaves the new one on its way", kaps_summon_state_of(&s), KAPS_SUMMON_SENDING);
  kaps_summon_init(&s);
  kaps_summon_heard_clear(&s, A);
  kaps_summon_heard(&s, A);
  expect_int("a clear may arrive before its summon", kaps_summon_state_of(&s), KAPS_SUMMON_IDLE);
  kaps_summon_begin(&s, B);
  kaps_summon_give_up(&s);
  expect_int("a failure can be tried again", kaps_summon_begin(&s, A), 1);
  kaps_summon_give_up(&s);
  kaps_summon_forget_failure(&s);
  expect_int("leaving the page forgets it", kaps_summon_state_of(&s), KAPS_SUMMON_IDLE);

  kaps_buf b;
  kaps_buf_init(&b);
  kaps_summon_write(&b, A, 1798200000);
  expect_str("a summon's payload", kaps_buf_cstr(&b), "{\"id\":\"" A "\",\"at\":1798200000}");
  char id[KAPS_SUMMON_ID_SIZE];
  expect_int("an id is read", id_of("{\"at\":1,\"id\":\"" A "\"}", id), 1);
  expect_str("as sent", id, A);
  expect_int("a short id is refused", id_of("{\"id\":\"abc\"}", id), 0);
  expect_int("other characters are refused", id_of("{\"id\":\"0123456789abcdef0123456789abcdeG\"}", id), 0);
  expect_int("no JSON is refused", id_of("", id), 0);
  expect_int("a list is refused", id_of("[]", id), 0);

  char owner[KAPS_OWNER_SIZE];
  expect_int("a name is read", owner_of("{\"owner\":\"  Sam \"}", owner), 1);
  expect_str("without spaces around it", owner, "Sam");
  expect_int("a blank name is refused", owner_of("{\"owner\":\"  \"}", owner), 0);
  expect_int("a missing name is refused", owner_of("{}", owner), 0);
  expect_int("24 characters fit", owner_of("{\"owner\":\"" "éééééééééééééééééééééééé" "\"}", owner), 1);
  expect_int("in 48 bytes", (long)strlen(owner), 48);
  expect_int("25 don't", owner_of("{\"owner\":\"aaaaaaaaaaaaaaaaaaaaaaaaa\"}", owner), 0);
  expect_int("a line break is refused", owner_of("{\"owner\":\"a\\nb\"}", owner), 0);

  char initial[8];
  kaps_summon_initial("Émile", initial);
  expect_str("the initial is a whole character", initial, "É");
  kaps_summon_initial("sam", initial);
  expect_str("and a capital", initial, "S");
  kaps_summon_initial("", initial);
  expect_str("no name has none", initial, "");

  expect_int("a JPEG is a picture", kaps_summon_is_picture("\xff\xd8\xff\xe0", 4), 1);
  expect_int("other bytes aren't", kaps_summon_is_picture("\x89PNG", 4), 0);
  char *big = calloc(1, KAPS_AVATAR_MAX + 1);
  memcpy(big, "\xff\xd8\xff", 3);
  expect_int("64 KB is allowed", kaps_summon_is_picture(big, KAPS_AVATAR_MAX), 1);
  expect_int("more isn't", kaps_summon_is_picture(big, KAPS_AVATAR_MAX + 1), 0);
  free(big);
  kaps_buf_free(&b);
  return check_done();
}
