/* The chat with the agent: its messages, and which of them go out when.
 * One turn is out at a time. Messages sent meanwhile wait and leave together
 * as the next turn. A turn keeps its ID through every retry, so the agent runs
 * once however often it is sent. Nothing here touches the network. */
#ifndef KAPS_CHAT_QUEUE_H
#define KAPS_CHAT_QUEUE_H

#include <stddef.h>

#define KAPS_CHAT_MAX 200          /* messages kept */
#define KAPS_CHAT_TEXT_MAX 4000    /* characters in one message */
#define KAPS_CHAT_TURN_MAX 8000    /* characters in one turn, as the agent allows */
#define KAPS_CHAT_TURN_MESSAGES 50 /* messages in one turn, as the agent allows */

typedef enum { KAPS_CHAT_ME, KAPS_CHAT_AGENT, KAPS_CHAT_NOTE } kaps_chat_from;
typedef enum { KAPS_CHAT_WAITING, KAPS_CHAT_SENDING, KAPS_CHAT_SENT, KAPS_CHAT_FAILED } kaps_chat_state;

typedef struct {
  kaps_chat_from from;
  kaps_chat_state state; /* SENT for everything not from me */
  char *text;
} kaps_chat_message;

typedef struct {
  char conversation[33]; /* 32 lowercase hex characters */
  char turn[33];         /* the turn that is out or failed, or "" */
  int attempts;          /* connection failures of this turn in a row */
  char *draft;           /* typed but not sent, or NULL */
  kaps_chat_message messages[KAPS_CHAT_MAX];
  size_t count;
} kaps_chat;

/* 16 random bytes as an ID. */
void kaps_chat_make_id(const unsigned char random[16], char id[33]);
int kaps_chat_valid_id(const char *id);

void kaps_chat_init(kaps_chat *chat, const char *conversation);
void kaps_chat_free(kaps_chat *chat);

/* Adds a message of any kind; the oldest finished one goes when the chat is
 * full. Returns 0, or -1 if it couldn't be added. */
int kaps_chat_append(kaps_chat *chat, kaps_chat_from from, kaps_chat_state state, const char *text);
/* Adds what I typed, waiting to go. Returns -1 for blank or too long text, or
 * when the chat is full of messages still waiting. */
int kaps_chat_send(kaps_chat *chat, const char *text);
void kaps_chat_set_draft(kaps_chat *chat, const char *text);

/* Gathers the waiting messages into a new turn. Returns 1 if there is one to send. */
int kaps_chat_begin_turn(kaps_chat *chat, const char *turn);
/* A turn is out: it has an ID and hasn't been given up on. */
int kaps_chat_in_flight(const kaps_chat *chat);
int kaps_chat_has_failed(const kaps_chat *chat);

/* The turn was answered. The remembered lines are shown after the reply. */
void kaps_chat_finish(kaps_chat *chat, const char *reply, const char *const *remembered, size_t remembered_count);
/* The connection failed. Returns the seconds to wait before trying again, or
 * -1 when the turn is given up on until it is retried by hand. */
int kaps_chat_connection_failed(kaps_chat *chat);
/* The agent refused or failed: no automatic retry. */
void kaps_chat_give_up(kaps_chat *chat);
/* Puts a failed turn back in flight, with the same ID. Returns 1 if there was one. */
int kaps_chat_retry(kaps_chat *chat);

#endif
