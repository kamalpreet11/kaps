#include "chat_queue.h"

#include <stdlib.h>
#include <string.h>

void kaps_chat_make_id(const unsigned char random[16], char id[33]) {
  static const char hex[] = "0123456789abcdef";
  for (int i = 0; i < 16; i++) {
    id[2 * i] = hex[random[i] >> 4];
    id[2 * i + 1] = hex[random[i] & 15];
  }
  id[32] = '\0';
}

int kaps_chat_valid_id(const char *id) {
  return id != NULL && strlen(id) == 32 && strspn(id, "0123456789abcdef") == 32;
}

void kaps_chat_init(kaps_chat *chat, const char *conversation) {
  memset(chat, 0, sizeof *chat);
  if (kaps_chat_valid_id(conversation)) strcpy(chat->conversation, conversation);
}

void kaps_chat_free(kaps_chat *chat) {
  for (size_t i = 0; i < chat->count; i++) free(chat->messages[i].text);
  free(chat->draft);
  memset(chat, 0, sizeof *chat);
}

static int unfinished(const kaps_chat_message *m) { return m->state != KAPS_CHAT_SENT; }

int kaps_chat_append(kaps_chat *chat, kaps_chat_from from, kaps_chat_state state, const char *text) {
  if (chat->count == KAPS_CHAT_MAX) {
    size_t old = 0;
    while (old < chat->count && unfinished(&chat->messages[old])) old++;
    if (old == chat->count) return -1;
    free(chat->messages[old].text);
    memmove(&chat->messages[old], &chat->messages[old + 1], (chat->count - old - 1) * sizeof chat->messages[0]);
    chat->count--;
  }
  char *copy = strdup(text ? text : "");
  if (copy == NULL) return -1;
  chat->messages[chat->count++] = (kaps_chat_message){from, state, copy};
  return 0;
}

/* Characters, not bytes: UTF-8 continuation bytes don't count. */
static size_t characters(const char *text) {
  size_t n = 0;
  for (; *text; text++) n += ((unsigned char)*text & 0xC0) != 0x80;
  return n;
}

int kaps_chat_send(kaps_chat *chat, const char *text) {
  if (text == NULL || text[strspn(text, " \t\r\n")] == '\0' || characters(text) > KAPS_CHAT_TEXT_MAX) return -1;
  return kaps_chat_append(chat, KAPS_CHAT_ME, KAPS_CHAT_WAITING, text);
}

void kaps_chat_set_draft(kaps_chat *chat, const char *text) {
  char *copy = text && text[0] ? strdup(text) : NULL;
  free(chat->draft);
  chat->draft = copy;
}

int kaps_chat_begin_turn(kaps_chat *chat, const char *turn) {
  if (chat->turn[0] || !kaps_chat_valid_id(turn)) return 0;
  size_t taken = 0, length = 0;
  for (size_t i = 0; i < chat->count; i++) {
    kaps_chat_message *m = &chat->messages[i];
    if (m->state != KAPS_CHAT_WAITING) continue;
    size_t with_newline = characters(m->text) + 1;
    if (taken == KAPS_CHAT_TURN_MESSAGES || length + with_newline > KAPS_CHAT_TURN_MAX) break;
    m->state = KAPS_CHAT_SENDING;
    length += with_newline;
    taken++;
  }
  if (taken == 0) return 0;
  strcpy(chat->turn, turn);
  chat->attempts = 0;
  return 1;
}

static int any(const kaps_chat *chat, kaps_chat_state state) {
  for (size_t i = 0; i < chat->count; i++) {
    if (chat->messages[i].state == state) return 1;
  }
  return 0;
}

static void change(kaps_chat *chat, kaps_chat_state from, kaps_chat_state to) {
  for (size_t i = 0; i < chat->count; i++) {
    if (chat->messages[i].state == from) chat->messages[i].state = to;
  }
}

int kaps_chat_in_flight(const kaps_chat *chat) { return chat->turn[0] && any(chat, KAPS_CHAT_SENDING); }

int kaps_chat_has_failed(const kaps_chat *chat) { return chat->turn[0] && any(chat, KAPS_CHAT_FAILED); }

void kaps_chat_finish(kaps_chat *chat, const char *reply, const char *const *remembered, size_t remembered_count) {
  change(chat, KAPS_CHAT_SENDING, KAPS_CHAT_SENT);
  chat->turn[0] = '\0';
  chat->attempts = 0;
  /* The reply belongs above anything typed while it was on its way. */
  size_t at = chat->count;
  while (at > 0 && chat->messages[at - 1].state == KAPS_CHAT_WAITING) at--;
  for (size_t i = 0; i <= remembered_count; i++) {
    size_t before = chat->count;
    int added = i == 0 ? kaps_chat_append(chat, KAPS_CHAT_AGENT, KAPS_CHAT_SENT, reply)
                       : kaps_chat_append(chat, KAPS_CHAT_NOTE, KAPS_CHAT_SENT, remembered[i - 1]);
    if (added != 0) continue;
    if (chat->count == before && at > 0) at--; /* the chat was full: the oldest went */
    kaps_chat_message m = chat->messages[chat->count - 1];
    memmove(&chat->messages[at + 1], &chat->messages[at], (chat->count - 1 - at) * sizeof m);
    chat->messages[at++] = m;
  }
}

int kaps_chat_connection_failed(kaps_chat *chat) {
  static const int waits[] = {3, 10, 30};
  if (chat->attempts < (int)(sizeof waits / sizeof waits[0])) return waits[chat->attempts++];
  kaps_chat_give_up(chat);
  return -1;
}

void kaps_chat_give_up(kaps_chat *chat) { change(chat, KAPS_CHAT_SENDING, KAPS_CHAT_FAILED); }

int kaps_chat_retry(kaps_chat *chat) {
  if (!kaps_chat_has_failed(chat)) return 0;
  change(chat, KAPS_CHAT_FAILED, KAPS_CHAT_SENDING);
  chat->attempts = 0;
  return 1;
}
