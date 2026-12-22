#include "chat_protocol.h"

#include <stdlib.h>
#include <string.h>

#include "json.h"

void kaps_chat_request(const kaps_chat *chat, kaps_buf *out) {
  kaps_json_writer w;
  kaps_jw_init(&w, out);
  kaps_jw_begin_object(&w);
  kaps_jw_key(&w, "id");
  kaps_jw_string(&w, chat->turn);
  kaps_jw_key(&w, "conversation");
  kaps_jw_string(&w, chat->conversation);
  kaps_jw_key(&w, "messages");
  kaps_jw_begin_array(&w);
  for (size_t i = 0; i < chat->count; i++) {
    if (chat->messages[i].state == KAPS_CHAT_SENDING) kaps_jw_string(&w, chat->messages[i].text);
  }
  kaps_jw_end_array(&w);
  kaps_jw_end_object(&w);
}

static void read_done(const char *body, size_t len, const char *turn, kaps_reply *reply) {
  char err[80];
  kaps_json *root = kaps_json_parse(body, len, err, sizeof err);
  const char *id = kaps_json_string(kaps_json_get(root, "id"));
  const char *text = kaps_json_string(kaps_json_get(root, "reply"));
  if (id && text && text[0] && strcmp(id, turn) == 0 && (reply->text = strdup(text)) != NULL) {
    reply->kind = KAPS_REPLY_DONE;
    const kaps_json *saved = kaps_json_get(root, "remembered");
    for (size_t i = 0; i < kaps_json_count(saved) && reply->remembered_count < KAPS_REMEMBERED_MAX; i++) {
      const char *line = kaps_json_string(kaps_json_at(saved, i));
      char *copy = line ? strdup(line) : NULL;
      if (copy) reply->remembered[reply->remembered_count++] = copy;
    }
  }
  kaps_json_free(root);
}

void kaps_chat_read_reply(int connected, int status, const char *body, size_t len, const char *turn, kaps_reply *reply) {
  memset(reply, 0, sizeof *reply);
  reply->kind = KAPS_REPLY_FAILED;
  if (!connected) {
    reply->kind = KAPS_REPLY_UNREACHABLE;
    return;
  }
  switch (status) {
    case 200: read_done(body ? body : "", len, turn, reply); break;
    case 202: reply->kind = KAPS_REPLY_WORKING; break;
    case 401: reply->kind = KAPS_REPLY_DENIED; break;
    case 429: reply->kind = KAPS_REPLY_LIMIT; break;
    /* The server is restarting: the proxy answers before n8n does, and n8n
     * before its workflows are up. */
    case 404:
    case 502:
    case 504: reply->kind = KAPS_REPLY_UNREACHABLE; break;
    default: break;
  }
}

void kaps_reply_free(kaps_reply *reply) {
  free(reply->text);
  for (size_t i = 0; i < reply->remembered_count; i++) free(reply->remembered[i]);
  memset(reply, 0, sizeof *reply);
}

const char *kaps_reply_problem(kaps_reply_kind kind) {
  switch (kind) {
    case KAPS_REPLY_UNREACHABLE: return "Can't reach the agent. Check the Wi-Fi.";
    case KAPS_REPLY_DENIED: return "The agent doesn't allow this device. Check its secret in kaps.conf.";
    case KAPS_REPLY_LIMIT: return "The free limit for today is used up. Try again tomorrow.";
    case KAPS_REPLY_FAILED: return "The agent couldn't answer. Try again.";
    default: return NULL;
  }
}
