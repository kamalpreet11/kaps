# Working on Kaps

How a change gets from an idea to `main`. Every change takes the same path, whether a person or a coding agent does the work, and the git hooks enforce most of it. The project uses Bittergourd for this; its tool is `.gourd/bin/gourd` and its rules are in `.gourd/`.

## Set up a clone

1. `.gourd/bin/gourd doctor` lists the tools the project needs and what's missing.
2. `.gourd/bin/gourd sync` turns on the git hooks. Do it once per clone.
3. Set your commit email and personal terms as [Keeping personal data out of the repo](privacy.md) describes, before the first commit.
4. `.gourd/bin/gourd verify` builds and tests everything. To build for the iPod as well, follow [Building and installing Kaps](building-and-installing.md).

## The loop

```mermaid
flowchart LR
  B[Branch] --> P[Plan] --> T[Tests first] --> C[Code] --> D[Docs] --> V[gourd verify] --> M[Commit, PR, merge]
```

1. **Branch.** Never work on `main`; the pre-commit hook refuses commits there. Name the branch `<type>/<slug>`: `feat/weather-service`, `fix/search-timeout`, `docs/wiki-overhaul`.
2. **Plan.** Write `docs/plans/<slug>.md` from the template: the goal, the design in brief, acceptance criteria as checkboxes, and the tests that will prove them. Steps marked *(owner)* need someone with the iPod in hand. A plan says `status: created` while the work is live.
3. **Tests first.** Write the tests from the plan's list, see them fail, then write the code that makes them pass. Logic lives in `lib/kaps/` so it can be tested on the Mac ([Running tests](running-tests.md)). `gourd verify` fails a code change that comes without a test change.
4. **Try it on the iPod.** `make install DEV=1` installs a build with the screenshot listener, and `make screenshot` copies the screen to `build/screenshot.png`.
5. **Docs.** Bring the wiki and the [architecture overview](../architecture/overview.md) up to date with what the code now does. A change that touches code without touching docs fails the docs check, unless the plan says `docs: not-affected`. A big decision (a new dependency, a protocol, a security choice) gets an ADR in `docs/adr/`.
6. **Close the plan.** Tick each acceptance box once it's true, then set `status: implemented` in the same edit. After that the plan is locked. `.gourd/bin/gourd verify --land` must pass: it refuses a plan with open boxes.
7. **Commit, PR, merge.** Commit with a Conventional Commit message (`feat(weather): ...`, subject 72 characters at most), push the branch, open a PR on GitHub, and merge it with **Rebase and merge** so `main` stays linear. Then switch to `main` and pull.

## Checks

There's no CI. The checks run on your Mac:

| When | What runs |
| --- | --- |
| Every commit | Not on `main`; the message is a Conventional Commit |
| Every push | Not pushing to `main`; `gourd verify --fast` |
| Before merging | The full `.gourd/bin/gourd verify --land`: build, tests, privacy scan, plan, docs |

## Docs

Wiki and architecture pages describe how things are now, in the present tense; history lives in ADRs and git. Pages for people go through the humanizer skill (`.agents/skills/humanizer/`) so they read like a person wrote them. The house rules are in `.gourd/guides/docs.md` and `.gourd/guides/writing.md`.

## When it goes wrong

- **`commit blocked: subject is N characters`.** Shorten the first line to 72 characters and put the rest in the body.
- **`verify` fails on `docs`.** Code changed without a docs change. Update the page that describes it, or set `docs: not-affected` in the plan if nothing a reader sees changed.
- **`verify --land` fails on `plan`.** A box is still open or the plan still says `created`.
