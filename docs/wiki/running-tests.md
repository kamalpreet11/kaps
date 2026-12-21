# Running tests

`.gourd/bin/gourd verify` runs the build and test commands in `.gourd/manifest.yaml` (`commands.build`, `commands.test`), then the plan, tests and docs checks. The pre-push hook runs it with `--fast`. There is no CI, so run the full `gourd verify` before you merge.

The test command runs the tool tests, the privacy scan, then the C library tests:

```bash
node --test "tools/**/*.test.mjs" && node tools/privacy-scan/scan.mjs && make -s test
```

| Tests | Where | What they cover |
| --- | --- | --- |
| C library | `lib/kaps/tests/` | All the logic shared with the iPod: navigation, clock, power, URLs, HTTP, TLS rules, JSON, config, services, Open-Meteo replies, weather rules, wallpapers |
| TLS | `tools/net/tls.test.mjs` | The real TLS stack, through the Mac's `kaps-fetch`, against local test servers |
| Build | `tools/toolchain/build.test.mjs` | The armv6 build and the `Makefile` |
| Privacy | `tools/privacy-scan/` | That nothing personal would be committed |

The tool tests include `tools/toolchain/build.test.mjs`, which runs `make build` and checks the result: an armv6 executable with minimum iOS 4.2, a code signature, a valid `Info.plist` and an armv6 dylib. Those checks need the SDK and linker in `tools/sdk/` and are skipped, with a reason, on a machine that has neither. [Building and installing Kaps](building-and-installing.md) sets them up.

`make test` compiles the shared C library in `lib/kaps/` and its tests in `lib/kaps/tests/` for the Mac and runs them. Each module `lib/kaps/<module>.c` has its tests in `lib/kaps/tests/<module>_test.c`, built as a program of its own with the small harness in `check.h`. Each test prints `ok` or `FAIL` with its name. Tests that read a server's reply use recorded replies in `lib/kaps/tests/fixtures/`, such as an Open-Meteo forecast for Tokyo, so they never touch the network. Record new ones for well-known places, never your own.

`tools/net/tls.test.mjs` makes its certificates with `openssl` for each run and starts TLS servers on `127.0.0.1`: TLS 1.2 and 1.3, an untrusted CA, a wrong host name, an expired certificate, a TLS 1.1-only server, a required client certificate, chunked replies and a server that never answers. It needs OpenSSL 3.4 or newer (`brew install openssl`).

To run one C test on its own, build it and run it from the repo root:

```bash
make -s build/host/weather_test && build/host/weather_test
```

A privacy finding fails the tests like any other failure. [Keeping personal data out of the repo](privacy.md) explains the findings and how to fix them.
