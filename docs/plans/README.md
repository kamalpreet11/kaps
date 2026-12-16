# Plans

One plan per task, named after the branch: `feat/notes-api` → `notes-api.md`. Start from `.gourd/templates/plan.md`; the gourd-plan skill writes it.

A plan holds the acceptance criteria and the test list, and a `status`: `created` while the work is live, `implemented` once every acceptance criterion is ticked, or `superseded` or `rejected` if it is dropped. A resolved plan is never edited again; new work gets a new plan.

`gourd verify` fails when a branch changes code and its plan is missing, when any plan has no status, or when a plan it touches lacks what its status needs. A pull request lands only when its plan is resolved (`gourd verify --land`).
