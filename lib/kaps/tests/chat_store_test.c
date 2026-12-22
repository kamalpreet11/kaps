/* The chat survives a relaunch, and a damaged file doesn't stop Kaps. */
#include "chat_store.h"
#include "check.h"

#define ID_A "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
#define ID_C "cccccccccccccccccccccccccccccccc"

int main(void) {
  static kaps_chat c, back;
  kaps_chat_init(&c, ID_C);
  kaps_chat_append(&c, KAPS_CHAT_ME, KAPS_CHAT_SENT, "hi \"you\"\n\xF0\x9F\x98\x80");
  kaps_chat_append(&c, KAPS_CHAT_AGENT, KAPS_CHAT_SENT, "hello");
  kaps_chat_append(&c, KAPS_CHAT_NOTE, KAPS_CHAT_SENT, "Home city: Springfield");
  kaps_chat_send(&c, "out");
  kaps_chat_begin_turn(&c, ID_A);
  kaps_chat_send(&c, "waiting");
  kaps_chat_set_draft(&c, "half");
  kaps_buf out;
  kaps_buf_init(&out);
  kaps_chat_save(&c, &out);

  expect_int("a saved chat loads", kaps_chat_load(&back, out.data, out.len), 0);
  expect_str("the conversation", back.conversation, ID_C);
  expect_str("the turn that was out", back.turn, ID_A);
  expect_true("still in flight", kaps_chat_in_flight(&back));
  expect_str("the draft", back.draft, "half");
  expect_int("every message", (long)back.count, 5);
  for (size_t i = 0; i < back.count; i++) {
    expect_str("its text", back.messages[i].text, c.messages[i].text);
    expect_true("its sender and state", back.messages[i].from == c.messages[i].from && back.messages[i].state == c.messages[i].state);
  }
  kaps_chat_free(&back);

  expect_int("a cut-off file is refused", kaps_chat_load(&back, out.data, out.len - 20), -1);
  expect_int("and leaves nothing behind", (long)back.count, 0);
  expect_str("not even a conversation", back.conversation, "");
  expect_int("a missing file is refused", kaps_chat_load(&back, NULL, 0), -1);
  const char *bad[] = {
      "{}", "[]", "{\"conversation\":\"x\",\"turn\":\"\",\"messages\":[]}",
      "{\"conversation\":\"" ID_C "\",\"turn\":\"\",\"messages\":[[\"me\",\"sending\",\"lost its turn\"]]}",
      "{\"conversation\":\"" ID_C "\",\"turn\":\"" ID_A "\",\"messages\":[]}",
      "{\"conversation\":\"" ID_C "\",\"turn\":\"\",\"messages\":[[\"cat\",\"sent\",\"x\"]]}",
  };
  for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) expect_int("a wrong file is refused", kaps_chat_load(&back, bad[i], strlen(bad[i])), -1);
  kaps_buf_free(&out);
  kaps_chat_free(&c);
  return check_done();
}
