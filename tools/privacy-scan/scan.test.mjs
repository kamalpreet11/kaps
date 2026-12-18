// Tests for the privacy scan. Every fake leak below is assembled at runtime
// (join, concatenation) so this file itself never contains one: the scan reads
// this file too.
import { test } from "node:test";
import assert from "node:assert/strict";
import { mkdtempSync, writeFileSync, mkdirSync, rmSync, readFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, dirname } from "node:path";
import { execFileSync, spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { scanText, checkIdentity, mask, scanRepo } from "./scan.mjs";

const j = (...parts) => parts.join("");
const AT = "@";
const personalEmail = j("jane.doe", AT, "gmail", ".com");
const rules = (text, opts) => scanText(text, opts).map((f) => f.rule);

const leaks = {
  email: `contact: ${personalEmail}`,
  "private-key": j("-----BEGIN ", "RSA PRIVATE KEY", "-----"),
  "api-key": j("ANTHROPIC_API_KEY=", "sk-ant-", "api03-", "a1B2".repeat(8)),
  "home-path": j("see /Us", "ers/", "jdoe", "/projects/kaps"),
  tailnet: j("ssh pod.", "tail1a2b3c", ".ts", ".net"),
  ipv4: ["192", "168", "1", "20"].join("."),
  mac: ["a4", "83", "e7", "12", "34", "56"].join(":"),
  udid: j("UDID ", "00008030", "-", "001A2B3C4D5E802E"),
  "udid-legacy": j("udid: ", "3f".repeat(20)),
  ecid: j("ECID: 0x", "000002", "ab12c", "d34ef"),
  serial: j("Serial", " Number: ", "F4KJ8", "XYZQ1GH"),
  phone: j("call +", "4420", "79460018"),
};

for (const [rule, text] of Object.entries(leaks)) {
  test(`scanText flags ${rule}`, () => {
    const found = scanText(`line one\n${text}\n`);
    assert.ok(found.some((f) => f.rule === rule), `expected ${rule} in ${JSON.stringify(found.map((f) => f.rule))}`);
    assert.equal(found.find((f) => f.rule === rule).line, 2);
  });
}

test("scanText flags a 40-character UDID shown as a USB serial number", () => {
  assert.ok(rules(j("Serial Number: ", "3f".repeat(20))).includes("udid-legacy"));
});

test("scanText flags an ECID in hex or decimal", () => {
  assert.ok(rules(j("ecid=", "ab12cd", "34ef56")).includes("ecid"));
  assert.ok(rules(j("saved ECID ", "1234567", "890123", " blobs")).includes("ecid"));
  assert.deepEqual(rules("ECID support lands in a later version"), []);
});

test("scanText flags other key formats", () => {
  const keys = [
    j("AKIA", "IOSFODNN7", "EXAMPLE"),
    j("gh", "p_", "A".repeat(36)),
    j("xox", "b-", "1234567890-abcdefghij"),
    j("AI", "za", "Sy", "A".repeat(33)),
    j("bot", "123456789", ":", "AA".repeat(17), "x"),
    j("password", " = \"", "hunter2hunter2", "\""),
  ];
  for (const k of keys) assert.ok(rules(k).includes("api-key"), `expected api-key for ${mask(k)}`);
});

test("scanText passes documentation values", () => {
  const ok = [
    j("mail me at jane", AT, "example.com"),
    j("ops", AT, "example.org and x", AT, "example.net"),
    j("8794952+someone", AT, "users.noreply.github.com"),
    j("Co-Authored-By: Claude <noreply", AT, "anthropic.com>"),
    j("git", AT, "github.com:owner/repo.git"),
    "icon@2x.png and icon@3x.png",
    "listen on 127.0.0.1 or 0.0.0.0",
    j("docs use ", ["192", "0", "2", "10"].join("."), " and ", ["203", "0", "113", "5"].join(".")),
    "cd /Users/you/kaps && ls /home/user",
    j("commit ", "7e9f73bf346688ccb3dd09452d1efa91268b7902"),
    j("password", " = \"", "<your-password>", "\""),
    "no leaks on this line",
  ];
  for (const line of ok) assert.deepEqual(rules(line), [], `false positive on: ${line}`);
});

test("scanText flags local terms case-insensitively", () => {
  const found = scanText("Built by JANE Q. Doe at home", { terms: ["jane q. doe", "  ", "# comment"] });
  assert.deepEqual(found.map((f) => f.rule), ["local-term"]);
  assert.deepEqual(scanText("nothing here", { terms: ["jane q. doe"] }), []);
});

test("checkIdentity flags personal emails", () => {
  const found = checkIdentity([
    { sha: "a".repeat(40), role: "author", email: personalEmail },
    { sha: "b".repeat(40), role: "committer", email: j("1+x", AT, "users.noreply.github.com") },
  ]);
  assert.equal(found.length, 1);
  assert.equal(found[0].rule, "identity");
  assert.match(found[0].where, /^commit aaaaaaa author$/);
});

test("checkIdentity skips allowlisted commits", () => {
  const sha = "c".repeat(40);
  assert.deepEqual(checkIdentity([{ sha, role: "author", email: personalEmail }], { allow: [sha] }), []);
});

test("mask hides the matched value", () => {
  const m = mask(personalEmail);
  assert.notEqual(m, personalEmail);
  assert.ok(!m.includes("doe") && !m.includes("gmail"), m);
  assert.ok(m.length > 0);
  assert.ok(!mask("ab").includes("ab"));
});

// --- end to end, on throwaway repositories -------------------------------

function tempRepo() {
  const dir = mkdtempSync(join(tmpdir(), "kaps-privacy-"));
  const git = (...args) => execFileSync("git", args, { cwd: dir, encoding: "utf8", stdio: ["ignore", "pipe", "pipe"] });
  git("init", "-q", "-b", "work");
  git("config", "user.name", "tester");
  git("config", "user.email", j("1+tester", AT, "users.noreply.github.com"));
  git("config", "commit.gpgsign", "false");
  git("config", "core.hooksPath", join(dir, ".no-hooks"));
  const write = (path, text) => { mkdirSync(dirname(join(dir, path)), { recursive: true }); writeFileSync(join(dir, path), text); };
  const commit = (msg, ...extra) => { git("add", "-A"); git("commit", "-q", "-m", msg, ...extra); };
  return { dir, git, write, commit, done: () => rmSync(dir, { recursive: true, force: true }) };
}

test("scanRepo passes a clean repository", () => {
  const r = tempRepo();
  try {
    r.write("README.md", "hello\n");
    r.commit("init");
    const { findings } = scanRepo(r.dir);
    assert.deepEqual(findings, []);
  } finally { r.done(); }
});

test("scanRepo finds a leaked file, a leak deleted from history, and a personal author", () => {
  const r = tempRepo();
  try {
    r.write("notes.txt", `${leaks.tailnet}\n`);
    r.commit("add notes");
    r.write("notes.txt", "clean now\n");
    r.commit("scrub notes");
    r.write("config.txt", `${leaks.ipv4}\n`);
    r.commit("leaky author", `--author=Jane <${personalEmail}>`);
    r.write("draft.txt", `${leaks.mac}\n`); // untracked, not ignored
    const { findings } = scanRepo(r.dir);
    const by = (rule) => findings.filter((f) => f.rule === rule);
    assert.ok(by("tailnet").some((f) => f.where.startsWith("notes.txt:1") && f.where.includes("history")), JSON.stringify(findings));
    assert.ok(by("ipv4").some((f) => f.where === "config.txt:1"));
    assert.ok(by("mac").some((f) => f.where === "draft.txt:1"));
    assert.ok(by("identity").some((f) => f.where.endsWith("author")));
    for (const f of findings) assert.ok(!JSON.stringify(f).includes(personalEmail), "findings must not carry raw values");
  } finally { r.done(); }
});

test("scanRepo honours the allowlist and local terms, and never scans the terms file", () => {
  const r = tempRepo();
  try {
    r.write("README.md", "made by Jane Q. Doe\n");
    r.commit("old", `--author=Jane <${personalEmail}>`);
    const sha = r.git("rev-parse", "HEAD").trim();
    r.write(".privacy/allow.txt", `# exempt from the identity check\ncommit ${sha}\n`);
    r.write(".privacy/local-terms.txt", "jane q. doe\n");
    r.write(".gitignore", ".privacy/local-terms.txt\n");
    const { findings } = scanRepo(r.dir);
    assert.deepEqual(findings.map((f) => [f.rule, f.where]), [["local-term", "README.md:1"]]);
  } finally { r.done(); }
});

test("scanRepo fails when the local terms file is not ignored", () => {
  const r = tempRepo();
  try {
    r.write("README.md", "hi\n");
    r.commit("init");
    r.write(".privacy/local-terms.txt", "jane q. doe\n");
    const { findings } = scanRepo(r.dir);
    assert.deepEqual(findings.map((f) => [f.rule, f.where]), [["terms-file", ".privacy/local-terms.txt"]]);
    r.write(".gitignore", ".privacy/local-terms.txt\n");
    assert.deepEqual(scanRepo(r.dir).findings, []);
  } finally { r.done(); }
});

test("scanRepo fails when git would commit a local-only path", () => {
  const r = tempRepo();
  try {
    r.write("README.md", "hi\n");
    r.write(".privacy/local-only.txt", "# device data and third-party tools\ntools/Kit*/\n*.ipsw\n");
    r.commit("init");
    r.write("tools/Kit_v1/restore.sh", "echo hi\n");
    r.write("firmware/stock.ipsw", "not really\n");
    const local = (findings) => findings.filter((f) => f.rule === "local-only").map((f) => f.where).sort();
    assert.deepEqual(local(scanRepo(r.dir).findings), ["firmware/stock.ipsw", "tools/Kit_v1/restore.sh"]);
    r.write(".gitignore", "tools/Kit*/\n*.ipsw\n");
    assert.deepEqual(scanRepo(r.dir).findings, []);
    r.git("add", "-f", "firmware/stock.ipsw"); // forced past .gitignore
    assert.deepEqual(local(scanRepo(r.dir).findings), ["firmware/stock.ipsw"]);
  } finally { r.done(); }
});

test("scanRepo flags the configured identity", () => {
  const r = tempRepo();
  try {
    r.write("README.md", "hi\n");
    r.commit("init");
    r.git("config", "user.email", personalEmail);
    const { findings } = scanRepo(r.dir);
    assert.ok(findings.some((f) => f.rule === "identity" && f.where === "git config user.email"));
  } finally { r.done(); }
});

test("this repository keeps device data and the jailbreak kit out of git", () => {
  const root = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
  const paths = ["tools/Legacy-iOS-Kit_v26.12.32/restore.sh", "tools/Legacy-iOS-Kit_v27.1.1/saved/blob.shsh2", "x/stock.ipsw", "x/blob.shsh", "x/blob.shsh2", "tools/sdk/iPhoneOS5.1.sdk/SDKSettings.plist", "tools/sdk/Xcode_4.4.1.dmg", "x/Xcode.xip"];
  for (const p of paths) {
    const ignored = spawnSync("git", ["check-ignore", "-q", "--no-index", p], { cwd: root }).status === 0;
    assert.ok(ignored, `${p} must be git-ignored`);
  }
  const list = readFileSync(join(root, ".privacy/local-only.txt"), "utf8");
  for (const pattern of ["tools/Legacy-iOS-Kit*/", "*.ipsw", "*.shsh", "*.shsh2", "tools/sdk/", "*.dmg", "*.xip"]) {
    assert.ok(list.split(/\r?\n/).includes(pattern), `.privacy/local-only.txt must list ${pattern}`);
  }
});

test("scan of this repository passes", () => {
  const root = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
  const { findings } = scanRepo(root);
  assert.deepEqual(findings.map((f) => `${f.rule} ${f.where} ${f.preview}`), []);
});
