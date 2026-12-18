#!/usr/bin/env node
// Privacy scan: fails when personal data or secrets would reach the public repo.
//
// It reads every file in the working tree that git would commit (tracked, or
// untracked and not ignored), every blob in history reachable from HEAD, every
// commit message, and every author, committer and configured email. Findings
// show a masked preview only, so the scan's own output (a public CI log, say)
// can't repeat the leak.
//
// Two optional files tune it:
//   .privacy/local-terms.txt  git-ignored. One personal term per line (your name,
//                             email, Wi-Fi name, hostname). Never committed, never scanned.
//   .privacy/allow.txt        tracked. `commit <sha>` exempts one commit from the
//                             identity check (and only from that).
//   .privacy/local-only.txt   tracked. .gitignore-style patterns for paths that hold
//                             device data or third-party tools. The scan fails if git
//                             would commit any file they match, even one forced past
//                             .gitignore with `git add -f`.
//
// Run: node tools/privacy-scan/scan.mjs [repo]. See docs/wiki/privacy.md.

import { execFileSync, spawnSync } from "node:child_process";
import { createHash } from "node:crypto";
import { existsSync, readFileSync, statSync } from "node:fs";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";

export const TERMS_FILE = ".privacy/local-terms.txt";
export const ALLOW_FILE = ".privacy/allow.txt";
export const LOCAL_ONLY_FILE = ".privacy/local-only.txt";
const MAX_BYTES = 2 * 1024 * 1024;

// --- rules ---------------------------------------------------------------

const EXAMPLE_DOMAIN = /(^|\.)(example\.(com|org|net)|[a-z0-9-]+\.(example|test|invalid|localhost))$/i;

export function isAllowedEmail(email) {
  const [local, domain = ""] = email.toLowerCase().split("@");
  if (/^(no-?reply|git)$/.test(local)) return true;
  if (domain === "users.noreply.github.com") return true;
  return EXAMPLE_DOMAIN.test(domain);
}

const PLACEHOLDER_USERS = new Set(["you", "user", "username", "me", "example", "runner", "runneradmin", "shared"]);
const PLACEHOLDER_SECRET = /your|example|changeme|placeholder|dummy|redacted|xxxx|<|\$\{|\*\*\*/i;

function ipv4Allowed(ip) {
  const o = ip.split(".").map(Number);
  if (o.some((n) => n > 255)) return true; // not an address (a version string, say)
  if (ip === "127.0.0.1" || ip === "0.0.0.0" || o[0] === 255) return true;
  const doc = [[192, 0, 2], [198, 51, 100], [203, 0, 113]];
  return doc.some(([a, b, c]) => o[0] === a && o[1] === b && o[2] === c);
}

// Each rule: a global regex, and an optional test that lets a match through.
const RULES = [
  { rule: "private-key", re: /-----BEGIN (?:[A-Z0-9]+ )*PRIVATE KEY-----/g },
  { rule: "api-key", re: /sk-ant-[A-Za-z0-9_-]{20,}/g },
  { rule: "api-key", re: /\bsk-(?!ant-)(?:proj-)?[A-Za-z0-9_-]{20,}/g },
  { rule: "api-key", re: /\b(?:AKIA|ASIA)[0-9A-Z]{16}\b/g },
  { rule: "api-key", re: /\bgh[pousr]_[A-Za-z0-9]{36,}\b|\bgithub_pat_[A-Za-z0-9_]{22,}/g },
  { rule: "api-key", re: /\bxox[abprs]-[A-Za-z0-9-]{10,}/g },
  { rule: "api-key", re: /\bAIza[0-9A-Za-z_-]{35}\b/g },
  { rule: "api-key", re: /(?<![0-9])[0-9]{8,10}:[A-Za-z0-9_-]{35}\b/g }, // Telegram bot token
  {
    rule: "api-key",
    re: /(?:api[_-]?key|secret|token|password|passwd)[A-Za-z_]*\s*[:=]\s*["']([^"'\s]{8,})["']/gi,
    allow: (m) => PLACEHOLDER_SECRET.test(m[1]),
  },
  {
    rule: "email",
    re: /[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}/g,
    allow: (m) => /@\d+x\./i.test(m[0]) || isAllowedEmail(m[0]), // icon@2x.png is a file name
  },
  {
    rule: "home-path",
    re: /(?:\/Users\/|\/home\/|[A-Za-z]:\\Users\\)([A-Za-z0-9._-]+)/g,
    allow: (m) => PLACEHOLDER_USERS.has(m[1].toLowerCase()),
  },
  { rule: "tailnet", re: /\b[a-z0-9-]+\.ts\.net\b/gi, allow: (m) => /^example\./i.test(m[0]) },
  { rule: "ipv4", re: /\b(?:[0-9]{1,3}\.){3}[0-9]{1,3}\b/g, allow: (m) => ipv4Allowed(m[0]) },
  {
    rule: "mac",
    re: /\b(?:[0-9A-Fa-f]{2}[:-]){5}[0-9A-Fa-f]{2}\b/g,
    allow: (m) => /^(00[:-]){5}00$|^02([:-]00){5}$|^(ff[:-]){5}ff$/i.test(m[0]),
  },
  { rule: "udid", re: /\b[0-9A-F]{8}-[0-9A-F]{16}\b/gi },
  { rule: "udid-legacy", re: /\b[0-9a-f]{40}\b/gi, line: /udid|uniquedeviceid|serial/i }, // USB lists the UDID as a serial number
  { rule: "ecid", re: /\b(?:0x)?(?=[0-9a-f]*[0-9])[0-9a-f]{10,20}\b/gi, line: /ecid/i }, // chip ID, in hex or decimal
  {
    rule: "serial",
    re: /\bserial(?:[ _-]?(?:number|no))?\s*[:=]\s*["']?([A-Z0-9]{10,12})\b/gi,
    allow: (m) => !(/[0-9]/.test(m[1]) && /[A-Za-z]/.test(m[1])),
  },
  { rule: "phone", re: /(?<![\w+])\+[1-9][0-9]{9,14}\b/g, allow: (m) => /^\+1[0-9]{3}55501[0-9]{2}$/.test(m[0]) },
];

function cleanTerms(terms) {
  return terms.map((t) => t.trim()).filter((t) => t.length >= 3 && !t.startsWith("#")).map((t) => t.toLowerCase());
}

// Findings for one text: { rule, line, match }. `match` is the raw value; callers
// that print must mask it.
export function scanText(text, { terms = [] } = {}) {
  const local = cleanTerms(terms);
  const findings = [];
  text.split(/\r?\n/).forEach((line, i) => {
    for (const r of RULES) {
      if (r.line && !r.line.test(line)) continue;
      for (const m of line.matchAll(r.re)) {
        if (r.allow && r.allow(m)) continue;
        findings.push({ rule: r.rule, line: i + 1, match: m[0] });
      }
    }
    const lower = line.toLowerCase();
    for (const t of local) if (lower.includes(t)) findings.push({ rule: "local-term", line: i + 1, match: t });
  });
  return findings;
}

// Identity entries: { sha, role, email }. A commit listed in `allow` is exempt.
export function checkIdentity(entries, { allow = [] } = {}) {
  const exempt = new Set(allow.map((s) => s.toLowerCase()));
  return entries
    .filter((e) => e.email && !isAllowedEmail(e.email) && !(e.sha && exempt.has(e.sha.toLowerCase())))
    .map((e) => ({ rule: "identity", where: e.sha ? `commit ${e.sha.slice(0, 7)} ${e.role}` : e.role, preview: mask(e.email) }));
}

export function mask(value) {
  const v = String(value);
  if (v.length <= 4) return "****";
  return `${v.slice(0, 2)}${"*".repeat(Math.min(12, v.length - 2))} (${v.length} chars)`;
}

// --- repository ----------------------------------------------------------

function git(root, args, input) {
  const r = spawnSync("git", args, { cwd: root, input, maxBuffer: 1 << 30 });
  if (r.status !== 0) return null;
  return r.stdout;
}

function readLines(path) {
  return existsSync(path) ? readFileSync(path, "utf8").split(/\r?\n/) : [];
}

const isBinary = (buf) => buf.subarray(0, 8000).includes(0);
const blobSha = (buf) => createHash("sha1").update(`blob ${buf.length}\0`).update(buf).digest("hex");

// Every blob reachable from HEAD, with the first path it appeared under.
function historyBlobs(root) {
  const list = git(root, ["rev-list", "--objects", "HEAD"]);
  if (!list) return [];
  const paths = new Map();
  for (const line of list.toString("utf8").split("\n")) {
    const sp = line.indexOf(" ");
    if (sp > 0 && !paths.has(line.slice(0, sp))) paths.set(line.slice(0, sp), line.slice(sp + 1));
  }
  if (!paths.size) return [];
  const out = git(root, ["cat-file", "--batch"], [...paths.keys()].join("\n") + "\n");
  const blobs = [];
  let at = 0;
  while (at < out.length) {
    const nl = out.indexOf(10, at);
    const [sha, type, size] = out.subarray(at, nl).toString("utf8").split(" ");
    const start = nl + 1;
    const end = start + Number(size);
    if (type === "blob") blobs.push({ sha, path: paths.get(sha), buf: out.subarray(start, end) });
    at = end + 1;
  }
  return blobs;
}

export function scanRepo(root) {
  root = resolve(root);
  const terms = readLines(join(root, TERMS_FILE));
  const allow = readLines(join(root, ALLOW_FILE))
    .map((l) => l.trim().match(/^commit\s+([0-9a-f]{7,40})$/i))
    .filter(Boolean)
    .map((m) => m[1]);
  const findings = [];
  const seen = new Set();
  // `where(line)` names the place of a finding.
  const report = (where, buf) => {
    if (buf.length > MAX_BYTES || isBinary(buf)) return;
    for (const f of scanText(buf.toString("utf8"), { terms })) findings.push({ rule: f.rule, where: where(f.line), preview: mask(f.match) });
  };

  // What git would commit now: tracked files and untracked ones it doesn't ignore.
  const files = (git(root, ["ls-files", "-z", "--cached", "--others", "--exclude-standard"]) || Buffer.alloc(0))
    .toString("utf8").split("\0").filter(Boolean);
  // Files matching a local-only pattern, whether git ignores them or not.
  const localOnly = new Set(existsSync(join(root, LOCAL_ONLY_FILE))
    ? (git(root, ["ls-files", "-z", "--cached", "--others", "--ignored", `--exclude-from=${LOCAL_ONLY_FILE}`]) || Buffer.alloc(0))
      .toString("utf8").split("\0").filter(Boolean)
    : []);
  let fileCount = 0;
  for (const path of [...new Set(files)]) {
    if (localOnly.has(path)) {
      findings.push({ rule: "local-only", where: path, preview: `matches ${LOCAL_ONLY_FILE}: git-ignore it (and git rm --cached it if tracked)` });
      continue;
    }
    if (path === TERMS_FILE) {
      // Listed here means git would commit it: tracked, or not ignored.
      findings.push({ rule: "terms-file", where: TERMS_FILE, preview: "not git-ignored: add it to .gitignore (and git rm --cached it if tracked)" });
      continue;
    }
    const abs = join(root, path);
    if (!existsSync(abs) || !statSync(abs).isFile()) continue;
    const buf = readFileSync(abs);
    seen.add(blobSha(buf));
    fileCount++;
    report((n) => `${path}:${n}`, buf);
  }

  // History: blobs no longer in the working tree still get pushed.
  for (const b of historyBlobs(root)) {
    if (seen.has(b.sha) || b.path === TERMS_FILE) continue;
    seen.add(b.sha);
    report((n) => `${b.path}:${n} (history ${b.sha.slice(0, 7)})`, b.buf);
  }

  // Commits: identities and messages.
  const log = git(root, ["log", "-z", "--format=%H%x1f%ae%x1f%ce%x1f%B", "HEAD"]);
  const identities = [];
  let commitCount = 0;
  if (log) {
    for (const rec of log.toString("utf8").split("\0").filter((r) => r.trim())) {
      const [sha, ae, ce, body = ""] = rec.split("\x1f");
      commitCount++;
      identities.push({ sha, role: "author", email: ae }, { sha, role: "committer", email: ce });
      for (const f of scanText(body, { terms })) findings.push({ rule: f.rule, where: `commit ${sha.slice(0, 7)} message:${f.line}`, preview: mask(f.match) });
    }
  }
  const configured = (git(root, ["config", "user.email"]) || Buffer.alloc(0)).toString("utf8").trim();
  identities.push({ role: "git config user.email", email: configured });
  findings.push(...checkIdentity(identities, { allow }));

  return { findings, stats: { files: fileCount, commits: commitCount, terms: cleanTerms(terms).length } };
}

// --- command line --------------------------------------------------------

function main() {
  const target = process.argv[2] || ".";
  let root;
  try {
    root = execFileSync("git", ["rev-parse", "--show-toplevel"], { cwd: target, encoding: "utf8", stdio: ["ignore", "pipe", "ignore"] }).trim();
  } catch {
    console.error(`privacy scan: ${target} is not a git repository`);
    process.exit(2);
  }
  const { findings, stats } = scanRepo(root);
  const summary = `${stats.files} files, ${stats.commits} commits, ${stats.terms} local terms`;
  if (!findings.length) {
    console.log(`privacy scan: clean (${summary})`);
    return;
  }
  console.error(`privacy scan: ${findings.length} finding${findings.length > 1 ? "s" : ""} (${summary})`);
  for (const f of findings) console.error(`  ${f.rule.padEnd(12)} ${f.where}  ${f.preview}`);
  console.error("\nRemove the value, or replace it with a documentation value. See docs/wiki/privacy.md.");
  process.exit(1);
}

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) main();
