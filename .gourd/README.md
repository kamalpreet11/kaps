# .gourd

This folder is the project's harness, installed by Bittergourd. It holds the engineering process for working with coding agents: branch, plan, tests first, docs, land. Coding agents read it through AGENTS.md; people can read it too.

| Path | What it holds |
| --- | --- |
| `manifest.yaml` | The project's settings, and the build and test commands `gourd verify` runs. The single source of truth. |
| `skills/` | The process, as skills: gourd-task, gourd-plan, gourd-tdd, gourd-docs, gourd-adr, gourd-land. |
| `external-skills.yaml` | Skills from other repos that those skills need (humanizer). They're installed with the skills CLI into `.agents/skills/` and pinned in `skills-lock.json`. |
| `guides/` | Standards: writing, testing, git, docs. |
| `templates/` | Plan, ADR, wiki page and architecture templates. |
| `bin/` | The `gourd` CLI and its gates. |
| `hooks/` | Git hooks, active through `core.hooksPath`. |

Everything here is rewritten by `gourd upgrade` and `gourd sync`, except the `commands` in the manifest. Skills of your own go in your agent's folder (`.claude/skills/`, `.agents/skills/`); gourd leaves them alone.
