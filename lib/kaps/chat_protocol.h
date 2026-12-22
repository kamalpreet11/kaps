/* What goes to the agent and what its answers mean (the table in
 * docs/architecture/agent-chat.md). */
#ifndef KAPS_CHAT_PROTOCOL_H
#define KAPS_CHAT_PROTOCOL_H

#include "buf.h"
#include "chat_queue.h"

typedef enum {
  KAPS_REPLY_DONE,
  KAPS_REPLY_WORKING,     /* still on it: ask again with the same ID */
  KAPS_REPLY_UNREACHABLE, /* worth another try by itself */
  KAPS_REPLY_DENIED,
  KAPS_REPLY_LIMIT,
  KAPS_REPLY_FAILED,
} kaps_reply_kind;

#define KAPS_REMEMBERED_MAX 8

typedef struct {
  kaps_reply_kind kind;
  char *text; /* the reply, for DONE */
  char *remembered[KAPS_REMEMBERED_MAX];
  size_t remembered_count;
} kaps_reply;

/* The request's JSON: the turn that is in flight. */
void kaps_chat_request(const kaps_chat *chat, kaps_buf *out);

/* Reads an answer to `turn`. Pass connected = 0 when there was no HTTP reply. */
void kaps_chat_read_reply(int connected, int status, const char *body, size_t len, const char *turn, kaps_reply *reply);
void kaps_reply_free(kaps_reply *reply);

/* One plain sentence for a turn that didn't work; NULL for DONE and WORKING. */
const char *kaps_reply_problem(kaps_reply_kind kind);

#endif
