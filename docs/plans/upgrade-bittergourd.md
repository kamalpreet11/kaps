---
# status: created while the work is live; implemented once every acceptance criterion is ticked;
# superseded (with superseded_by: <plan>) or rejected (with rejected_reason: <one sentence>) if it is dropped.
status: implemented
branch: chore/upgrade-bittergourd
tests: not-affected
tests_reason: Harness upgrade and a wiki index page; no Kaps code, build or test file changes.
---

# Upgrade Bittergourd to v0.4.0

## Goal

Move the repository's harness from Bittergourd v0.3.1 to v0.4.0, and make the wiki's new front page link every existing wiki page.

## Acceptance criteria

Tick each box once it is met. The plan can only be marked implemented when every box is ticked.

- [x] `.gourd/manifest.yaml` records v0.4.0 and `.gourd/bin/gourd verify` passes.
- [x] `docs/wiki/README.md` links every page in `docs/wiki/` and the architecture overview, so `gourd docs-audit` finds no page the front page can't reach.

## Test list

No Kaps code changes, so no new tests. `gourd verify` and `gourd docs-audit` prove both criteria.

## Wiki

- create `docs/wiki/README.md`: the wiki's front page, grouping every page by what the reader is doing.

## Out of scope

- Adding `covers` to wiki pages for the code `gourd docs-audit` reports as uncovered.
- Rewriting any existing wiki page.
