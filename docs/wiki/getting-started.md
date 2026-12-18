# Getting started

1. Clone the repo and run `.gourd/bin/gourd doctor`. It lists the tools this project needs and anything missing on your machine.
2. Run `.gourd/bin/gourd sync` once per clone. It turns on the git hooks.
3. Run `.gourd/bin/gourd verify`. It builds the code, runs the tests and checks the plan and docs.
4. To build for the iPod, follow [Building and installing Kaps](building-and-installing.md). [Using Kaps](using-kaps.md) shows how to get around it on the iPod. If the iPod needs a clean start, see [Recovering the iPod](recovery.md).

## How work happens

Work never happens on `main`. Each task gets a branch (`feat/<slug>`), a plan in `docs/plans/`, tests before code, and doc updates before it lands. A coding agent follows this loop on its own through `AGENTS.md`; you review and commit.

Pages in `docs/wiki/` and `docs/architecture/` are for people. The agent runs them through the humanizer skill (`.agents/skills/humanizer/`) before handing back, so they read like a person wrote them. Humanizer comes from its own repo, pinned in `skills-lock.json`; `.gourd/bin/gourd doctor` says when there's a newer version, and `npx skills update humanizer` brings it in.
