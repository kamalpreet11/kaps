# Kaps

Kaps turns an old iPod touch (2nd generation, iOS 4.2.1, jailbroken) into a small always-on screen with its own home screen: a clock over a live wallpaper, with wallpapers and apps that read shared core services. Today it shows the weather for any city, checks it can reach your servers over its own TLS 1.3, and dims itself in the dark. The longer aim is a personal assistant on the iPod.

Start with [Getting started](docs/wiki/getting-started.md): what Kaps does, how to get it on an iPod, and a map of every page.

## Privacy

This repository is public. Personal data and secrets stay out of it: a privacy scan runs with the tests and blocks any push that would leak an email, key, home path, hostname or device ID. The iPod's certificate and server list live only on the iPod. Read [Keeping personal data out of the repo](docs/wiki/privacy.md) before your first commit.

## Working on this project

Every change follows the same loop: a branch, a plan, tests first, then code, then docs, described in [Working on Kaps](docs/wiki/working-on-kaps.md). Coding agents follow it through [AGENTS.md](AGENTS.md).

- Check your machine: `.gourd/bin/gourd doctor`
- Check the project: `.gourd/bin/gourd verify`

The technical design is in [docs/architecture](docs/architecture/overview.md), and the reasons behind it are in [docs/adr](docs/adr/).
