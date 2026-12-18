# Keeping personal data out of the repo

Kaps is public. Read this before your first commit, and again when the privacy scan fails. The reasons behind the scan are in [ADR 0003](../adr/0003-privacy-scan.md).

## What never goes in

- Real names, email addresses and phone numbers, yours or anyone else's.
- Home paths with a username (`/Users/<name>/...`). Write `/Users/you/...`.
- Hostnames and addresses from your network: Tailscale `*.ts.net` names, IP and MAC addresses, Wi-Fi names.
- Device identifiers: the iPod's UDID, ECID, serial number and device name, and iOS provisioning profiles, which carry UDIDs and team IDs.
- Third-party tools and device data kept in the project folder: the Legacy iOS Kit folder in `tools/`, restore images (`*.ipsw`) and SHSH blobs (`*.shsh`, `*.shsh2`). Git ignores them.
- API keys, tokens, passwords and private keys. Keep them in `.env`, which git ignores, and commit a `.env.example` with placeholders.
- Real assistant data in fixtures, logs or screenshots: messages, contacts, calendar entries, voice recordings. Make up test data.

When an example needs a value, use one made for documentation: `jane@example.com`, `192.0.2.10` (or the `198.51.100.0/24` and `203.0.113.0/24` ranges), `example.ts.net`, `<your-api-key>`.

## Set up a clone

1. Run `.gourd/bin/gourd sync` so the git hooks run. The pre-push hook runs the scan.
2. Commit with your GitHub noreply email, set for this repo only:

   ```bash
   git config user.email "<id>+<username>@users.noreply.github.com"
   ```

   Your address is on GitHub under Settings → Emails. Turn on "Keep my email addresses private" and "Block command line pushes that expose my email" there too.
3. List your own personal terms in `.privacy/local-terms.txt`, one per line: your name, your email, your Wi-Fi name, your home hostnames, and your iPod's UDID, ECID (in hex and in decimal), serial number and device name. `ideviceinfo -k UniqueDeviceID`, `-k SerialNumber` and `-k DeviceName` print three of them, and `irecovery -q` shows the ECID while the iPod is in DFU mode. Matching ignores case, and lines starting with `#` are comments. Git ignores the file, so it never leaves your machine, and the scan fails if it ever becomes committable.

## Run the scan

```bash
node tools/privacy-scan/scan.mjs
```

It reads every file git would commit (tracked, or untracked and not ignored), every file in history reachable from `HEAD`, every commit message, and the author, committer and configured emails. `.gourd/bin/gourd verify` runs it as part of the test command, and so does the pre-push hook.

## When it goes wrong

- **A finding in a file.** The line shows the rule, `path:line` and a masked preview. Replace the value with a documentation value, or move it to `.env`.
- **A finding marked `(history abc1234)`.** The value was committed earlier and deleted since, so it would still be pushed. Rewrite your unpushed commits (`git rebase -i`) to drop it. If it's already on GitHub, treat it as leaked: rotate the key, and ask the maintainer about removing it.
- **`identity` on a commit.** That commit's author or committer email isn't a noreply address. Set the noreply email (step 2 above) and rewrite the commit with `git commit --amend --reset-author`, or a rebase for older ones.
- **`identity` on `git config user.email`.** Your configured email would leak on your next commit. Set the noreply address.
- **`terms-file`.** `.privacy/local-terms.txt` is tracked or not ignored. Make sure `.gitignore` lists it, and run `git rm --cached .privacy/local-terms.txt` if it was added.
- **`local-only`.** Git would commit a file that matches a pattern in `.privacy/local-only.txt`, such as something inside the Legacy iOS Kit folder or a restore image. Add the pattern to `.gitignore`, and run `git rm --cached <path>` if the file was added. To keep a new tool or device file in the project folder, list it in both `.gitignore` and `.privacy/local-only.txt`.
- **A false positive.** Rewrite the line with a documentation value. If the rule itself is wrong, fix it in `tools/privacy-scan/scan.mjs` with a test in `scan.test.mjs`. `.privacy/allow.txt` exempts a commit from the identity check only, and holds the scaffold commit, which predates the scan.
