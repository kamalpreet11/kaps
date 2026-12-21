# Working on Kaps

How a change gets from an idea to `main`. Every change takes the same path, whether a person or a coding agent does the work, and the git hooks enforce most of it. The project uses Bittergourd for this; its tool is `.gourd/bin/gourd` and its rules are in `.gourd/`.

## Set up a clone

1. `.gourd/bin/gourd doctor` checks the tools Bittergourd itself needs (git, node, npx, gh), the hooks and agent wiring in this clone, and the outside skills such as humanizer. The tools that build Kaps are checked by `make doctor` instead.
2. `.gourd/bin/gourd sync` turns on the git hooks and links the agent skills. Do it once per clone, and again if `gourd doctor` says the wiring is out of date.
3. Set your commit email and personal terms as [Keeping personal data out of the repo](privacy.md) describes, before the first commit.
4. `.gourd/bin/gourd verify` runs the tests and every check. To build for the iPod as well, follow [Building and installing Kaps](building-and-installing.md).

## The loop

```mermaid
flowchart LR
  B[Branch] --> P[Plan] --> T[Tests first] --> C[Code] --> D[Docs] --> V[gourd verify] --> M[Commit, PR, merge]
```

1. **Branch.** Never work on `main`; the pre-commit hook refuses commits there. Name the branch `<type>/<slug>`: `feat/weather-service`, `fix/search-timeout`, `docs/wiki-audit`.
2. **Plan.** Write `docs/plans/<slug>.md` from `.gourd/templates/plan.md`: the goal, acceptance criteria as checkboxes, the test list, a `## Wiki` section naming the pages the change touches, and what's out of scope. A plan says `status: created` while the work is live. Older plans mark steps that need someone with the iPod in hand with *(owner)*.
3. **Tests first.** Write the tests from the plan's list, see them fail, then write the code that makes them pass. Logic lives in `lib/kaps/` so it can be tested on the Mac ([Running tests](running-tests.md)). A change with no behaviour to test, such as docs only, sets `tests: not-affected` and a one-sentence `tests_reason` in the plan.
4. **Try it on the iPod.** `make install DEV=1` installs a build with the screenshot listener, and `make screenshot` copies the screen to `build/screenshot.png`.
5. **Docs.** Bring the wiki and the [architecture pages](../architecture/overview.md) up to date with what the code now does, and list each page in the plan's `## Wiki` section (below). A big decision (a new dependency, a protocol, a security choice) gets an ADR in `docs/adr/`.
6. **Close the plan.** Tick each acceptance box once it's true, then set `status: implemented` in the same edit. After that the plan is locked, and coding agents can't edit it. A plan that's dropped is set to `rejected` with a `rejected_reason`, or `superseded` with `superseded_by`.
7. **Commit, PR, merge.** Commit with a Conventional Commit message, push the branch, open a PR on GitHub, and merge it with **Rebase and merge** so `main` stays linear. Then switch to `main` and pull.

## Checks

There's no CI. The checks run on your Mac:

| When | What runs |
| --- | --- |
| Every commit | Not on `main`. The subject is a Conventional Commit, `<type>(<scope>): summary`, with type `feat`, `fix`, `docs`, `style`, `refactor`, `perf`, `test`, `build`, `ci`, `chore` or `revert`, an optional `!` for a breaking change, and 72 characters at most. Merge, revert, `fixup!`, `squash!` and `amend!` subjects pass as they are |
| Every push | Not pushing to `main`, then the full `gourd verify` |
| Before merging | `.gourd/bin/gourd verify --land`: everything `verify` runs, and the branch's plan must be resolved |

`gourd verify` runs the test command from `.gourd/manifest.yaml` (tests, privacy scan and C tests), then four checks:

| Check | Fails when |
| --- | --- |
| `plan` | The branch changes code without a plan, a plan has no status or an unknown one, an `implemented` plan has an open box, or the branch changes a plan already resolved on `main` |
| `tests` | Code changed without a test changing, unless the plan says `tests: not-affected` with a reason |
| `docs` | The plan's `## Wiki` section is missing or doesn't match the pages the branch changed, a page covers changed code but neither changed nor is listed as `keep`, or a changed page has history phrasing, a broken link, malformed Mermaid, or a new wiki page the front page can't reach |
| `wiring` | The hooks, agent instructions or skill links are out of sync; `gourd sync` fixes it |

Coding agents also run `gourd guard` before each file edit, which refuses edits on `main` and edits to a resolved plan.

## Docs

Wiki and architecture pages describe how things are now, in the present tense; history lives in ADRs and git. Pages for people go through the humanizer skill (`.agents/skills/humanizer/`) so they read like a person wrote them. The house rules are in `.gourd/guides/docs.md` and `.gourd/guides/writing.md`.

The wiki starts at [docs/wiki/README.md](README.md), and every wiki page must be reachable from it. A page that explains code names that code in its frontmatter:

```yaml
---
covers:
  - lib/kaps/weather.*
  - app/KapsWeatherService.*
---
```

When a branch changes covered code, the docs check asks for that page too. Every plan says which pages its change touches:

```markdown
## Wiki

- create `docs/wiki/mqtt.md`: how Kaps connects to the broker.
- update `docs/architecture/core-services.md`: the new service.
- keep `docs/wiki/using-kaps.md`: the screens don't change.
- remove `docs/wiki/old-page.md`: the feature is gone.
```

A change no page describes says `- none: <why>` instead. `.gourd/bin/gourd docs-audit` checks the whole wiki and architecture at once, and lists code no page covers.

## When it goes wrong

- **`commit blocked: subject is N characters`.** Shorten the first line to 72 characters and put the rest in the body.
- **`commit blocked: subject must follow Conventional Commits`.** Start the subject with a type from the table above, such as `fix(weather): ...`.
- **`verify` fails on `tests`.** Code changed without a test change. Add the test, or set `tests: not-affected` with a `tests_reason` if nothing testable changed.
- **`verify` fails on `docs`.** The plan's `## Wiki` section doesn't match the branch. Update the page that describes the code and list it, or list it as `keep` with why it's still true, or write `- none: <why>`.
- **`verify --land` fails on `plan`.** The plan still says `created`. Tick every box and set `status: implemented`.
- **An agent can't edit a plan.** The plan is already resolved. Ask the person to set it back to `status: created` if it hasn't reached `main`; otherwise write a new plan.
