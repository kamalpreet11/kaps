/* The chat as one JSON file, so it survives a relaunch. */
#ifndef KAPS_CHAT_STORE_H
#define KAPS_CHAT_STORE_H

#include "buf.h"
#include "chat_queue.h"

void kaps_chat_save(const kaps_chat *chat, kaps_buf *out);
/* Returns 0, or -1 for a missing or damaged file, leaving the chat empty with
 * no conversation ID. A turn that was out comes back in flight. */
int kaps_chat_load(kaps_chat *chat, const char *text, size_t len);

#endif
