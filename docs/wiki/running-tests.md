# Running tests

`.gourd/bin/gourd verify` runs the build and test commands in `.gourd/manifest.yaml` (`commands.build`, `commands.test`), then the plan, tests and docs checks. The pre-push hook runs it with `--fast`. There is no CI, so run the full `gourd verify` before you merge.

The test command runs the tool tests, the privacy scan, then the C library tests:

```bash
node --test "tools/**/*.test.mjs" && node tools/privacy-scan/scan.mjs && make -s test
```

The tool tests include `tools/toolchain/build.test.mjs`, which runs `make build` and checks the result: an armv6 executable with minimum iOS 4.2, a code signature, a valid `Info.plist` and an armv6 dylib. Those checks need the SDK and linker in `tools/sdk/` and are skipped, with a reason, on a machine that has neither. [Building and installing Kaps](building-and-installing.md) sets them up.

`make test` compiles the shared C library in `lib/kaps/` and its tests in `lib/kaps/tests/` for the Mac and runs them. Each module `lib/kaps/<module>.c` has its tests in `lib/kaps/tests/<module>_test.c`, built as a program of its own with the small harness in `check.h`. Each test prints `ok` or `FAIL` with its name.

A privacy finding fails the tests like any other failure. [Keeping personal data out of the repo](privacy.md) explains the findings and how to fix them.
