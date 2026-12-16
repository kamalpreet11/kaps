# Running tests

`.gourd/bin/gourd verify` runs the build and test commands in `.gourd/manifest.yaml` (`commands.build`, `commands.test`), then the plan, tests and docs checks. The pre-push hook runs it with `--fast`. There is no CI, so run the full `gourd verify` before you merge.

The test command runs the tool tests, then the privacy scan:

```bash
node --test "tools/**/*.test.mjs" && node tools/privacy-scan/scan.mjs
```

A privacy finding fails the tests like any other failure. [Keeping personal data out of the repo](privacy.md) explains the findings and how to fix them.
