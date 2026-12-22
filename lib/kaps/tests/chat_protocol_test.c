/* The request to the agent, and every answer it can give. */
#include "chat_protocol.h"
#include "check.h"

#define ID_A "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
#define ID_C "cccccccccccccccccccccccccccccccc"

static kaps_reply_kind kind(int connected, int status, const char *body) {
  kaps_reply r;
  kaps_chat_read_reply(connected, status, body, body ? strlen(body) : 0, ID_A, &r);
  kaps_reply_kind k = r.kind;
  kaps_reply_free(&r);
  return k;
}

int main(void) {
  static kaps_chat c;
  kaps_chat_init(&c, ID_C);
  kaps_chat_append(&c, KAPS_CHAT_AGENT, KAPS_CHAT_SENT, "earlier");
  kaps_chat_send(&c, "say \"hi\"\nplease \\ \xF0\x9F\x98\x80");
  kaps_chat_send(&c, "two");
  kaps_chat_begin_turn(&c, ID_A);
  kaps_chat_send(&c, "later");
  kaps_buf out;
  kaps_buf_init(&out);
  kaps_chat_request(&c, &out);
  expect_str("the request holds this turn's messages only", kaps_buf_cstr(&out),
             "{\"id\":\"" ID_A "\",\"conversation\":\"" ID_C
             "\",\"messages\":[\"say \\\"hi\\\"\\nplease \\\\ \xF0\x9F\x98\x80\",\"two\"]}");
  kaps_buf_free(&out);
  kaps_chat_free(&c);

  const char *good = "{\"id\":\"" ID_A "\",\"status\":\"done\",\"reply\":\"4\\u00b0 \\ud83d\\ude00\\nok\",\"remembered\":[\"Home city: Springfield\",7]}";
  kaps_reply r;
  kaps_chat_read_reply(1, 200, good, strlen(good), ID_A, &r);
  expect_int("200 is an answer", r.kind, KAPS_REPLY_DONE);
  expect_str("its text is decoded", r.text, "4\xC2\xB0 \xF0\x9F\x98\x80\nok");
  expect_int("what was remembered is listed", (long)r.remembered_count, 1);
  expect_str("line by line", r.remembered[0], "Home city: Springfield");
  kaps_reply_free(&r);

  expect_int("an answer to another turn isn't ours", kind(1, 200, "{\"id\":\"" ID_C "\",\"reply\":\"x\"}"), KAPS_REPLY_FAILED);
  expect_int("an empty reply is a failure", kind(1, 200, "{\"id\":\"" ID_A "\",\"reply\":\"\"}"), KAPS_REPLY_FAILED);
  expect_int("a cut-off reply is a failure", kind(1, 200, "{\"id\":\"" ID_A), KAPS_REPLY_FAILED);
  expect_int("an empty body is a failure", kind(1, 200, NULL), KAPS_REPLY_FAILED);
  expect_int("202 means still working", kind(1, 202, "{}"), KAPS_REPLY_WORKING);
  expect_int("401 means not allowed", kind(1, 401, "{}"), KAPS_REPLY_DENIED);
  expect_int("429 means the limit", kind(1, 429, "{}"), KAPS_REPLY_LIMIT);
  expect_int("503 means the agent failed", kind(1, 503, "{}"), KAPS_REPLY_FAILED);
  expect_int("400 is a failure", kind(1, 400, "{}"), KAPS_REPLY_FAILED);
  expect_int("a restarting server is worth another try", kind(1, 502, ""), KAPS_REPLY_UNREACHABLE);
  expect_int("so is one whose workflows aren't up yet", kind(1, 404, "{}"), KAPS_REPLY_UNREACHABLE);
  expect_int("so is no connection", kind(0, 0, NULL), KAPS_REPLY_UNREACHABLE);

  expect_true("an answer has no problem text", !kaps_reply_problem(KAPS_REPLY_DONE) && !kaps_reply_problem(KAPS_REPLY_WORKING));
  const kaps_reply_kind bad[] = {KAPS_REPLY_UNREACHABLE, KAPS_REPLY_DENIED, KAPS_REPLY_LIMIT, KAPS_REPLY_FAILED};
  for (int i = 0; i < 4; i++) {
    for (int j = 0; j < i; j++)
      expect_true("each problem has its own words", strcmp(kaps_reply_problem(bad[i]), kaps_reply_problem(bad[j])) != 0);
  }
  return check_done();
}
