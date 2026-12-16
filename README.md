# Kaps

A personal AI assistant for an old iPod touch. Early days: the repository holds the project's tooling, and the assistant itself comes next.

## Privacy

This repository is public. Personal data and secrets stay out of it: a privacy scan runs with the tests and blocks any push that would leak an email, key, home path, hostname or device ID. Read [Keeping personal data out of the repo](docs/wiki/privacy.md) before your first commit.

## Working on this project

Every change follows the same loop: a branch, a plan, tests first, then code, then docs. Coding agents follow it through [AGENTS.md](AGENTS.md); the steps are in `.gourd/skills/gourd-task/SKILL.md`.

- Check your machine: `.gourd/bin/gourd doctor`
- Check the project: `.gourd/bin/gourd verify`

Guides for people are in [docs/wiki](docs/wiki/getting-started.md). The current design is in [docs/architecture](docs/architecture/overview.md), and the reasons behind it are in [docs/adr](docs/adr/).
