---
status: accepted
date: 2026-12-22
supersedes:
---

# 0009. The chat reaches the agent over an n8n webhook, and queues on the iPod

## Context

Kaps gets a chat with an AI agent that runs in the platform's n8n. An answer can take anywhere from a few seconds to over a minute. The iPod locks and loses Wi-Fi while an answer is on its way, and the user types follow-ups before the last answer arrives. The iPod has an HTTPS client that takes 1.3 to 1.9 seconds to connect, and no MQTT client. The agent runs on free models with a small daily allowance, so running it twice for one message is a real cost.

## Options

1. **Wait on the webhook.** Kaps posts a turn and the answer comes back on the same connection. It uses the HTTPS client Kaps has. It doesn't suit jobs that take many minutes, and the agent can't speak first.
2. **Return at once and poll.** It handles long jobs, but every check is another slow connection.
3. **Return at once and answer over MQTT.** It handles long jobs and lets the agent speak first, but the iPod needs an MQTT client, and answers have to be matched to messages.

Overlapping messages are a separate problem that all three share. If two turns of one conversation run at once, the second can't see the first one's answer. Only one can run at a time, and the queue that ensures it can sit on the iPod or in n8n. n8n's own limit covers the whole instance, so a queue there would have to be built.

## Decision

Option 1, with the queue on the iPod: one turn out at a time, and everything typed meanwhile goes out together as the next turn. Each turn carries a random ID that the agent runs once, however often it's sent.

## Consequences

- A lost connection is harmless. Kaps sends the turn again and gets the saved answer.
- The ID also stops a replayed request from running the agent again.
- Waiting messages leave only while Kaps is in front and unlocked.
- Each device handles its own queue. Two devices sharing one conversation would need the queue on the server.
- Jobs longer than two minutes, and messages the agent starts, need option 3. The chat page and the agent can stay as they are when it comes.
