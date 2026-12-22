---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: feat/agent-chat
tests: affected
---

# Chat with the Kaps agent

## Goal

Swipe up from Home to a chat with your own AI agent. The agent runs in the platform's n8n. It is one agent for every device: each device has its own chat, and all of them share what the agent has learned about you, which it saves only with your say-so.

Steps marked *(owner)* need the owner's eyes or hands on the iPod.

## Approaches

| Approach | Trade-off |
| --- | --- |
| **Wait on the webhook (chosen).** Kaps posts a message and the reply comes back on the same connection | Uses the HTTPS stack Kaps has. Doesn't suit jobs that take many minutes |
| Return at once, then poll for the reply | Handles long jobs, but every check is a new 1.3 to 1.9 second connection |
| Return at once, reply over MQTT | Handles long jobs and lets the agent speak first, but needs an MQTT client on the iPod |

MQTT can be added later for long jobs or messages the agent starts. The chat page and the agent stay the same.

## Design in brief

This is the master plan. The platform's part gets its own plan in `kamal-app-platform/docs/plans/`, naming this one, and lands first.

### The chat page

- It replaces the Input placeholder: a title bar with New chat, the messages as bubbles, and a text box with Send at the bottom that rises with the keyboard. There is no microphone button.
- Replies are plain text. "Thinking..." shows while the agent works.
- Dragging in the message list scrolls it. A swipe down on the title bar, or the Home button, closes the page.
- The chat and the unsent draft survive closing the page and relaunching. The iPod keeps the last 200 messages.

### Sending

- A new core service, `chat`, owns the conversation and the queue, and saves both in `services/chat/`. The page only shows them.
- One turn is in flight at a time. Messages sent meanwhile appear at once, marked as waiting, and go out together as the next turn when the reply arrives.
- Each turn gets a random 128-bit ID. A retry reuses the ID. A turn has a 120 second limit.
- After a lost connection, Kaps retries after 3, 10 and 30 seconds, then marks the message "Not sent. Tap to retry". Nothing starts while the iPod is locked; an unfinished turn is retried on unlock.
- Chat has its own network queue, so a slow reply never delays the weather. Two TLS connections can then run at once; the shared CA bundle cache already has a lock, and a test covers it.
- `kaps.conf` holds `agent.url`, `agent.secret`, `agent.cert` and `agent.key`. Without them the page says the agent isn't set up. The secret is never shown or logged.

### The request

`POST https://agent.<domain>/webhook/kaps`, with the secret in `X-Kaps-Secret`:

```json
{"id": "<turn id>", "conversation": "<conversation id>", "messages": ["Find me a laptop", "under $1000"]}
```

| Reply | Meaning | Kaps does |
| --- | --- | --- |
| 200 `{"id", "status": "done", "reply", "remembered": []}` | The answer, and anything saved in this turn | Shows both |
| 202 `{"id", "status": "working"}` | A retry arrived while the first run is still going | Asks again in 3 seconds with the same ID |
| 401 | Wrong or removed secret | Says this device isn't allowed; no retry |
| 429 | Kaps's or OpenRouter's daily limit reached | Says so; no retry |
| 5xx | The agent failed | Offers a retry |

### Access

- `agent.<domain>` is its own hostname. Caddy requires a client certificate from the platform's CA there and forwards only `/webhook/kaps`. It needs a new DNS record: the zone has none for it.
- Caddy refuses the agent's production and test paths on the open hooks hostname, so there is no way round the certificate.
- Every device on the platform's CA has a certificate, Glance's included, so the certificate alone isn't enough. Caddy passes the certificate's name to n8n, replacing any value the client sent, and n8n checks that the secret belongs to that device. n8n stores only a hash of each secret.
- Removing a device's row shuts it out at once.
- **Replays.** The turn ID is the nonce. n8n inserts it under a unique constraint, per device, before the agent runs. A repeat gets the saved reply or "working", and never runs the agent again. Turns are kept for 30 days. TLS already stops anyone on the network capturing a request. There is no timestamp check, because the iPod's clock can be wrong.
- At most 200 turns a day across all devices, as a guard against a runaway device. OpenRouter's free limit usually comes first.

### The agent

- One n8n workflow, kept in `kamal-app-platform/n8n/kaps/` without credentials. The model comes from OpenRouter (below).
- It loads every saved fact and instruction and the last 20 exchanges of this conversation before each reply. The history lets it tell a follow-up from a new request. Conversations are keyed by device and conversation ID, so no device sees another's chat.
- Its first tools are weather (Open-Meteo) and memory. With no place named, weather uses the saved home city, or asks if there is none.
- Turns, long-term memory and history live in a separate `kaps` database, with its own user, on the platform's n8n Postgres.

### The model: OpenRouter, free models only

- n8n's OpenRouter node names a preset, `@preset/free-llms`, instead of a model. The preset lives in the owner's OpenRouter account and holds an ordered list of `:free` models that support tool calls, with fallback from one to the next. Changing models means editing the preset, not n8n.
- The node's model list doesn't offer presets, so the name is entered as an expression. This is the first thing to prove.
- The preset holds models and routing only. The system prompt stays in the n8n workflow, in git.
- Free models allow 20 requests a minute, and 50 a day until the account has bought 10 credits in total, then 1000 a day. A plain answer is one request and one that uses a tool is at least two, so 50 a day is roughly 25 to 50 turns. When it runs out, Kaps says the free limit for today is used up.
- Some free providers may train on prompts, which here include saved facts. OpenRouter's account setting for free models that may train starts off; turning it on is the owner's choice if too few good models are left.
- Free models come and go. If every model in the preset fails, Kaps offers a retry.
- The candidates are tried against the scripted conversation in the test list, and the ones that handle tools and memory best go in the preset.

### What it remembers

Long-term memory is one table shared by every device. Each entry has a type, a date and the device it came from:

| Type | Example | How the agent gets it |
| --- | --- | --- |
| Fact | "Home city: Springfield" | In every message |
| Instruction | "Keep answers short" | In every message |
| Event | "Dec 22: chose the ThinkPad over the MacBook" | Searched when a question needs it, with Postgres text search |

The current chat is separate short-term memory: the last 20 exchanges, never shared between devices. Chats are never summarized into events automatically. Searching costs an extra model request.

- "Remember I'm vegetarian" saves at once, and so does "remember we picked the ThinkPad".
- Otherwise it answers first, then may suggest one entry: "Want me to remember Springfield as your home city?" It saves only after a yes. A no is recorded and that entry isn't suggested again.
- Worth suggesting: lasting things that help later, such as home city, preferences, routines, important people and decisions made. Not worth it: one-off questions, temporary plans and guesses. Never saved: passwords, card numbers and other secrets.
- "What do you know about me?" lists the entries, "forget my home city" deletes one, and a new value for a fact or instruction replaces the old one. Events are added, not replaced.
- A prompt can't guarantee that the model always asks first. So the workflow, not the model, reports every saved entry in `remembered`, and Kaps shows it as "Remembered: ...". Nothing is saved without you seeing it.
- Facts and instructions go to the AI provider with every message; events only when a search finds them.

## Acceptance criteria

Tick each box once it is met. The plan can only be marked implemented when every box is ticked.

**The chat page**
- [x] Swiping up opens the chat; the text box sits at the bottom and stays visible above the keyboard *(owner)*.
- [x] Dragging in the messages scrolls them without closing the page; a swipe down on the title bar and the Home button close it *(owner)*.
- [x] Typing, scrolling and swiping stay smooth while a reply is pending *(owner)*.
- [x] The chat, the draft and waiting messages survive a relaunch.
- [x] New chat clears the page and starts a new conversation ID; saved facts still apply.

**Sending**
- [x] Messages sent during a turn show as waiting, then go out in order as one turn.
- [x] A dropped connection or a lock mid-reply ends with the reply shown once, from one run of the agent.
- [x] Each error in the reply table shows its own plain message, and 401 and 429 aren't retried.

**Access**
- [x] Without a platform certificate the TLS handshake fails; with one but a wrong secret, or another device's secret, the answer is 401 and the agent doesn't run.
- [x] The agent's paths answer 404 on the hooks hostname, percent-encoded spellings included.
- [x] Sending the same turn ID twice, one after the other or at the same time, runs the agent once.
- [x] Turn 201 in a day answers 429, and so does a turn after OpenRouter's free daily limit.

**Memory**
- [x] A fact saved from one device is used on another, and neither sees the other's chat.
- [x] An event saved from one device, with its date, is found from another when a question needs it, and isn't sent with unrelated messages.
- [x] A follow-up such as "and tomorrow?" is answered from the chat's history.
- [x] Listing, replacing and forgetting a fact work, and every save shows as "Remembered: ...".

## Not verified

Built, and covered by the tests below where they can reach it, but not seen working on the iPod or with the real models. The owner chose to ship without checking these.

- With no agent settings, the page says the agent isn't set up.
- A weather refresh completes while a chat reply is pending.
- A reply that takes 90 seconds arrives.
- Every model in the preset is free, and the agent falls back when the first one is unavailable.
- A suggested fact is saved only after a yes, and isn't suggested again after a no.

## Test list

Logic lives in plain C under `lib/kaps/` and runs on the Mac with `make test`.

- Unit: `chat_queue_test` proves one turn at a time, held messages joined in order, ID reuse on retry, the retry delays, nothing sent while locked, and the 200 message limit.
- Unit: `chat_protocol_test` proves the request JSON (quotes, newlines, emoji) and every row of the reply table, malformed replies included.
- Unit: `chat_store_test` proves the chat, draft and queue survive a save and load, and a damaged file starts empty.
- Unit: `config_test` proves the agent settings are read and missing ones are reported.
- Unit: `nav_test` proves the chat page's way in and out.
- Unit: `services_test` proves the chat service is registered.
- Integration: `tls_test` proves requests at once share the CA bundle safely.
- Integration: `build.test.mjs` proves the new modules are in the app and have host tests.
- Integration, in the platform: `bin/smoke` proves the certificate check, the wrong-secret 401 and the blocked hooks paths.
- Integration, in the platform: an agent check script, run with test devices and a stub model, proves replays, both daily limits, shared facts and events, event search, separate chats and a 90 second reply.
- Integration, in the platform: a check of the preset proves every model in it is free, supports tools, and is reached through n8n's OpenRouter node, fallback included.
- End-to-end, with the preset's models: a short scripted conversation proves follow-ups, suggesting, declining, listing, replacing and forgetting.
- Owner, on the iPod: send, send twice quickly, lock mid-reply, turn Wi-Fi off and on, scroll a long chat while a reply is pending.

## Wiki

- create `docs/wiki/chatting-with-the-agent.md`: using the chat, what the agent remembers and how to change it.
- create `docs/architecture/agent-chat.md`: the page, the queue, the request and memory.
- update `docs/architecture/overview.md`: the chat service and the agent.
- update `docs/architecture/page-shell.md`: Input becomes the chat page, and how it closes.
- update `docs/architecture/core-services.md`: the chat service, its state and the agent settings.
- update `docs/architecture/network-and-tls.md`: the chat's own queue and the shared CA bundle.
- update `docs/wiki/connecting-to-the-platform.md`: the agent's address, secret and certificate.
- update `docs/wiki/using-kaps.md`: swiping up opens the chat.
- update `docs/wiki/how-kaps-works.md`: the chat service and the agent.
- update `docs/wiki/getting-started.md`: the chat works, and links to its page.
- update `docs/wiki/building-on-kaps.md`: `+fetchAlongside:` for slow requests.
- keep `docs/architecture/build-and-install.md`: the Makefile only lists the new files and lets `make reload` rebuild them, which is what the page says it does.
- keep `docs/wiki/building-and-installing.md`: the commands and what they do are the same.

The decision is in [ADR 0009](../adr/0009-agent-chat-over-an-n8n-webhook.md).

## Out of scope

- Voice: the 2nd generation iPod touch has no built-in microphone.
- MQTT, messages the agent starts, and jobs longer than two minutes.
- Carrying one conversation across devices.
- Apps for other devices; the webhook is ready for them.
- Agent tools beyond weather and memory.
- Vector search over memory, and automatic summaries of chats.
- Images, links and formatted text in replies.
