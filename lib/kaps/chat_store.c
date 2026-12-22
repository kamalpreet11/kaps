#include "chat_store.h"

#include <string.h>

#include "json.h"

static const char *const FROM[] = {"me", "agent", "note"};
static const char *const STATE[] = {"waiting", "sending", "sent", "failed"};

static int index_of(const char *const *names, int count, const char *name) {
  for (int i = 0; name && i < count; i++) {
    if (strcmp(names[i], name) == 0) return i;
  }
  return -1;
}

void kaps_chat_save(const kaps_chat *chat, kaps_buf *out) {
  kaps_json_writer w;
  kaps_jw_init(&w, out);
  kaps_jw_begin_object(&w);
  kaps_jw_key(&w, "conversation");
  kaps_jw_string(&w, chat->conversation);
  kaps_jw_key(&w, "turn");
  kaps_jw_string(&w, chat->turn);
  kaps_jw_key(&w, "draft");
  kaps_jw_string(&w, chat->draft ? chat->draft : "");
  kaps_jw_key(&w, "messages");
  kaps_jw_begin_array(&w);
  for (size_t i = 0; i < chat->count; i++) {
    const kaps_chat_message *m = &chat->messages[i];
    kaps_jw_begin_array(&w);
    kaps_jw_string(&w, FROM[m->from]);
    kaps_jw_string(&w, STATE[m->state]);
    kaps_jw_string(&w, m->text);
    kaps_jw_end_array(&w);
  }
  kaps_jw_end_array(&w);
  kaps_jw_end_object(&w);
}

static int load(kaps_chat *chat, const kaps_json *root) {
  const char *conversation = kaps_json_string(kaps_json_get(root, "conversation"));
  const char *turn = kaps_json_string(kaps_json_get(root, "turn"));
  const kaps_json *messages = kaps_json_get(root, "messages");
  if (!kaps_chat_valid_id(conversation) || turn == NULL || (turn[0] && !kaps_chat_valid_id(turn))) return -1;
  strcpy(chat->conversation, conversation);
  strcpy(chat->turn, turn);
  kaps_chat_set_draft(chat, kaps_json_string(kaps_json_get(root, "draft")));
  int unfinished = 0;
  for (size_t i = 0; i < kaps_json_count(messages); i++) {
    const kaps_json *m = kaps_json_at(messages, i);
    int from = index_of(FROM, 3, kaps_json_string(kaps_json_at(m, 0)));
    int state = index_of(STATE, 4, kaps_json_string(kaps_json_at(m, 1)));
    const char *text = kaps_json_string(kaps_json_at(m, 2));
    if (from < 0 || state < 0 || text == NULL) return -1;
    if (kaps_chat_append(chat, (kaps_chat_from)from, (kaps_chat_state)state, text) != 0) return -1;
    if (state == KAPS_CHAT_SENDING || state == KAPS_CHAT_FAILED) unfinished = 1;
  }
  return unfinished == (chat->turn[0] != '\0') ? 0 : -1;
}

int kaps_chat_load(kaps_chat *chat, const char *text, size_t len) {
  char err[80];
  kaps_chat_init(chat, NULL);
  kaps_json *root = text ? kaps_json_parse(text, len, err, sizeof err) : NULL;
  int result = root ? load(chat, root) : -1;
  kaps_json_free(root);
  if (result != 0) kaps_chat_free(chat);
  return result;
}
