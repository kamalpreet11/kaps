---
# The code this page explains. When it changes, gourd verify asks for this page too.
covers:
  - app/KapsChatView.*
  - lib/kaps/chat_protocol.c
---

# Chatting with the agent

Swipe up from Home to chat with your own AI agent. It runs in n8n on your platform, answers questions, searches the web, knows the weather for any city, and remembers what you ask it to.

## Using it

Tap the box at the bottom, type, and tap **Send**. "Thinking…" shows until the answer arrives, usually within 20 seconds. You can keep typing and sending in the meantime: those messages say "Waiting" and go out together once the answer is in.

To leave, swipe down on the title bar or press Home. Dragging the messages scrolls them. The chat, and anything half typed, is still there next time, even after a restart.

**New chat** clears the page and starts a fresh conversation. What the agent remembers about you stays.

For anything current, such as news or a match result, the agent searches the web and names the site its answer came from. A search can take half a minute, and a live score can be some minutes behind. Putting the date in your question helps it find the right page first time.

## What it remembers

The agent has one memory, shared by every device that talks to it. Each device has its own chat.

- Tell it to remember something: "Remember that my home city is Springfield, Illinois."
- It may suggest something itself, and saves it only if you say yes.
- Whenever it saves something, a small "Remembered: …" line appears under its answer. That line comes from the server and not from the AI, so nothing is saved without you seeing it.
- In a message where it searched the web, it can't change its memory at all, so a web page can't plant or delete anything. Ask it to remember in your next message.
- Ask "What do you know about me?" to see it all, and say "Forget my home city" to delete something.

With a home city saved, "What's the weather?" is enough. It doesn't know the city chosen in Settings → Weather, which is only for the iPod.

It never keeps passwords or card numbers. Saved facts do go to the AI provider with each message, so don't have it remember anything you wouldn't share with them.

## Setting it up

The iPod needs four lines in `kaps.conf`. [Connecting Kaps to the platform](connecting-to-the-platform.md) has the steps. Until they're there, the page says the agent isn't set up.

## When it goes wrong

A message that didn't get through says "Not sent", with the reason at the bottom. Tap it to try again. Trying again never makes the agent do something twice.

| It says | What to do |
| --- | --- |
| Can't reach the agent | Check the iPod's Wi-Fi. Kaps has already tried four times |
| The agent doesn't allow this device | The secret in `kaps.conf` is wrong or was replaced. Make a new one on the platform |
| The free limit for today is used up | The AI models are free up to a daily limit, and a web search uses more of it than a plain question. Try again tomorrow |
| The agent couldn't answer | The AI model failed. Try again; if it keeps failing, check the models in OpenRouter |

## Design

[The chat with the agent](../architecture/agent-chat.md) has the queue, the retries and the request.
