---
status: accepted
date: 2026-12-16
---

# 0002. Engineering process

## Context

The project was set up with Bittergourd, so coding agents and people work the same way from the first commit. The settings are in `.gourd/manifest.yaml`.

## Decision

- Work happens on a branch, never on `main`, and lands through a pull request.
- Each task has a plan in `docs/plans/`, tests are written before the code, and docs are updated with it.
- Every plan has a status: `created` while the work is live, then `implemented` once every acceptance criterion is ticked, or `superseded` or `rejected`. A branch lands only when its plan is resolved, and a resolved plan is never edited again.
- Commit messages follow Conventional Commits.
- CI: none; the checks run locally in the git hooks, and the gourd-land skill runs `gourd verify --land` before a branch is merged.
- Coding agents: claude.

## Consequences

The git hooks and `gourd verify` enforce the rules. The stack is chosen by the first tasks, each recorded in its own ADR.
