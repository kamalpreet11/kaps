/* One turn at a time, in order, with one ID per turn. */
#include "chat_queue.h"
#include "check.h"

#define ID_A "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
#define ID_B "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
#define ID_C "cccccccccccccccccccccccccccccccc"

int main(void) {
  unsigned char raw[16] = {0x00, 0x1f, 0xff};
  char id[33];
  kaps_chat_make_id(raw, id);
  expect_str("an ID is lowercase hex", id, "001fff00000000000000000000000000");
  expect_true("a made ID is valid", kaps_chat_valid_id(id));
  expect_true("a short, uppercase or missing ID isn't",
              !kaps_chat_valid_id("abc") && !kaps_chat_valid_id("AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA") && !kaps_chat_valid_id(NULL));

  static kaps_chat c;
  kaps_chat_init(&c, ID_C);
  expect_int("nothing to send in a new chat", kaps_chat_begin_turn(&c, ID_A), 0);
  expect_int("blank text isn't sent", kaps_chat_send(&c, " \n\t"), -1);

  expect_int("a message is added", kaps_chat_send(&c, "Find me a laptop"), 0);
  expect_int("it starts a turn", kaps_chat_begin_turn(&c, ID_A), 1);
  expect_true("the turn is in flight", kaps_chat_in_flight(&c));
  kaps_chat_send(&c, "under $1000");
  kaps_chat_send(&c, "and light");
  expect_int("no second turn while one is out", kaps_chat_begin_turn(&c, ID_B), 0);
  expect_int("later messages wait", c.messages[1].state, KAPS_CHAT_WAITING);

  const char *saved[] = {"Home city: Springfield"};
  kaps_chat_finish(&c, "Here are some", saved, 1);
  expect_int("the reply and the note are added", (long)c.count, 5);
  expect_int("the first message is sent", c.messages[0].state, KAPS_CHAT_SENT);
  expect_str("the reply follows the message it answers", c.messages[1].text, "Here are some");
  expect_int("the note follows the reply", c.messages[2].from, KAPS_CHAT_NOTE);
  expect_str("what was typed meanwhile comes after", c.messages[3].text, "under $1000");
  expect_int("the waiting messages leave together", kaps_chat_begin_turn(&c, ID_B), 1);
  expect_true("both of them", c.messages[3].state == KAPS_CHAT_SENDING && c.messages[4].state == KAPS_CHAT_SENDING);

  expect_int("first retry after 3 seconds", kaps_chat_connection_failed(&c), 3);
  expect_int("then 10", kaps_chat_connection_failed(&c), 10);
  expect_int("then 30", kaps_chat_connection_failed(&c), 30);
  expect_true("still in flight between retries", kaps_chat_in_flight(&c));
  expect_int("then it waits for a tap", kaps_chat_connection_failed(&c), -1);
  expect_true("the turn failed", kaps_chat_has_failed(&c) && !kaps_chat_in_flight(&c));
  expect_int("a new turn can't jump a failed one", (kaps_chat_send(&c, "hello?"), kaps_chat_begin_turn(&c, ID_C)), 0);
  expect_int("a retry puts it back", kaps_chat_retry(&c), 1);
  expect_str("with the same ID", c.turn, ID_B);
  expect_int("and a fresh set of tries", kaps_chat_connection_failed(&c), 3);
  expect_int("nothing to retry once it's in flight", kaps_chat_retry(&c), 0);
  kaps_chat_give_up(&c);
  expect_true("a refusal fails it at once", kaps_chat_has_failed(&c));

  kaps_chat_set_draft(&c, "half a tho");
  expect_str("the draft is kept", c.draft, "half a tho");
  kaps_chat_set_draft(&c, "");
  expect_true("an empty draft is none", c.draft == NULL);
  kaps_chat_free(&c);

  kaps_chat_init(&c, ID_C);
  for (int i = 0; i < KAPS_CHAT_MAX; i++) {
    char text[16];
    snprintf(text, sizeof text, "old %d", i);
    kaps_chat_append(&c, KAPS_CHAT_AGENT, KAPS_CHAT_SENT, text);
  }
  kaps_chat_send(&c, "new");
  expect_int("a full chat stays at its limit", (long)c.count, KAPS_CHAT_MAX);
  expect_str("the oldest goes", c.messages[0].text, "old 1");
  kaps_chat_begin_turn(&c, ID_A);
  kaps_chat_send(&c, "next");
  kaps_chat_finish(&c, "reply", saved, 1);
  expect_int("a reply to a full chat keeps the limit", (long)c.count, KAPS_CHAT_MAX);
  expect_str("in order: mine", c.messages[KAPS_CHAT_MAX - 4].text, "new");
  expect_str("the reply", c.messages[KAPS_CHAT_MAX - 3].text, "reply");
  expect_str("the note", c.messages[KAPS_CHAT_MAX - 2].text, saved[0]);
  expect_str("the waiting one", c.messages[KAPS_CHAT_MAX - 1].text, "next");
  kaps_chat_free(&c);

  kaps_chat_init(&c, ID_C);
  static char big[KAPS_CHAT_TEXT_MAX * 2 + 3];
  for (int i = 0; i < KAPS_CHAT_TEXT_MAX; i++) memcpy(big + 2 * i, "\xC3\xA9", 2);
  expect_int("length counts characters, not bytes", kaps_chat_send(&c, big), 0);
  strcat(big, "x");
  expect_int("one more character is too long", kaps_chat_send(&c, big), -1);
  big[KAPS_CHAT_TEXT_MAX * 2] = '\0';
  kaps_chat_send(&c, big);
  kaps_chat_begin_turn(&c, ID_A);
  expect_true("a turn never goes over the agent's limit",
              c.messages[0].state == KAPS_CHAT_SENDING && c.messages[1].state == KAPS_CHAT_WAITING);
  kaps_chat_free(&c);

  kaps_chat_init(&c, ID_C);
  for (int i = 0; i < KAPS_CHAT_MAX; i++) kaps_chat_send(&c, "w");
  expect_int("a chat full of waiting messages takes no more", kaps_chat_send(&c, "w"), -1);
  kaps_chat_begin_turn(&c, ID_A);
  expect_true("50 messages leave at once, the rest wait",
              c.messages[49].state == KAPS_CHAT_SENDING && c.messages[50].state == KAPS_CHAT_WAITING);
  kaps_chat_free(&c);
  return check_done();
}
