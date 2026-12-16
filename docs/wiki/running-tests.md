# Running tests

`.gourd/bin/gourd verify` runs the build and test commands in `.gourd/manifest.yaml` (`commands.build`, `commands.test`), then the plan, tests and docs checks. The pre-push hook runs it with `--fast`. There is no CI, so run the full `gourd verify` before you merge.

Until the project has code, the commands are empty and `gourd verify` skips them. The task that adds the first code sets them.
