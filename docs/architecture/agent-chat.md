---
# The code this design describes. When it changes, gourd verify asks for this page too.
covers:
  - app/KapsChatService.*
  - app/KapsChatView.*
  - lib/kaps/chat_queue.*
  - lib/kaps/chat_protocol.*
  - lib/kaps/chat_store.*
---

# The chat with the agent

The chat page sends what you type to an AI agent in the platform's n8n and shows its answers. The hard parts are answers that take up to two minutes, an iPod that locks in the middle of one, and messages typed before the last answer arrives. A small C state machine handles all three by sending one turn at a time under an ID that the agent runs only once.

```mermaid
flowchart LR
  VIEW[KapsChatView] -- "send, retry, new chat" --> SVC[KapsChatService]
  SVC -- "KapsServiceDidChangeNotification" --> VIEW
  SVC --> Q[chat_queue.c]
  SVC --> P[chat_protocol.c]
  SVC --> S["chat_store.c: chat.json"]
  SVC -- "HTTPS, certificate and secret" --> AGENT[The agent in n8n]
```

## Pieces

| Piece | Responsibility | Code |
| --- | --- | --- |
| Queue | The messages and their states, one turn at a time, turn IDs, retry delays, the limits | `lib/kaps/chat_queue.c` |
| Protocol | The request's JSON, and what each answer means | `lib/kaps/chat_protocol.c` |
| Store | The chat as one JSON file; a damaged one is refused | `lib/kaps/chat_store.c` |
| Chat service | Sends turns in the background, sets the retry timer, saves after every change | `app/KapsChatService.m` |
| Chat page | The title bar, the messages, the text box above the keyboard | `app/KapsChatView.m` |

### Turns

A message starts as waiting. When no turn is out, every waiting message joins a new turn with a random 128-bit ID and becomes sending. The answer marks them sent and goes in above anything typed meanwhile, followed by a note for each thing the agent saved to its memory. Then the next turn leaves.

A turn holds at most 50 messages and 8000 characters, the agent's own limits. One message holds at most 4000 characters. The chat keeps the last 200 messages.

### When a turn doesn't work

| What happened | What Kaps does |
| --- | --- |
| No connection, or 404, 502 or 504 while the server restarts | Sends the turn again after 3, 10 and 30 seconds, then marks it not sent |
| 202: the agent is still working on this ID | Asks again after 3 seconds, as often as it takes |
| 401: the secret is wrong, or belongs to another device | Marks it not sent |
| 429: the day's limit is used up | Marks it not sent |
| Anything else | Marks it not sent |
| The iPod locks | Sends the turn again on unlock, since the old connection may be dead |

A turn marked not sent keeps its ID. Tapping it sends it again, and so does sending another message, which waits behind it. Every retry uses the same ID, so the agent answers from its record if it has already run.

### On the page

Each message is one view drawn in a single pass, and its measured size is kept, so a long chat scrolls well on the iPod. The text box grows with its text up to 90 points and then scrolls. Swipes count only on the title bar; anywhere else a drag scrolls the messages ([The page shell](page-shell.md)).

## Data

The request is a `POST` with the iPod's client certificate and its secret in `X-Kaps-Secret`:

```json
{"id": "<turn id>", "conversation": "<conversation id>", "messages": ["Find me a laptop", "under $1000"]}
```

A 200 answer is `{"id", "status": "done", "reply", "remembered": []}`. A request may take 120 seconds.

`services/chat/chat.json` holds the conversation's ID, the turn that is out, the draft and the messages, readable only by `mobile`. New chat empties it and makes a new conversation ID.

Everything else is on the platform: the agent, its history of each conversation, and what it remembers about you, which every device shares. The iPod's copy is only for showing and sending. The address, secret and certificate come from `kaps.conf` ([Core services and the iPod's config](core-services.md)). The log records each request's outcome and time, never its text or the secret.

## Decisions

- [ADR 0009](../adr/0009-agent-chat-over-an-n8n-webhook.md): the webhook instead of MQTT, and the queue on the iPod.
