// Tests for the armv6 build: `make build`, `make doctor` and `make install`.
// The build tests need the iOS 5.1 SDK and the cctools-port linker in
// tools/sdk/ (see docs/wiki/building-and-installing.md). Without them they are
// skipped with a reason; the doctor, ignore and install tests always run.
import { test } from "node:test";
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";

const root = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
const run = (cmd, args) => spawnSync(cmd, args, { cwd: root, encoding: "utf8" });
const make = (...args) => run("make", args);

const SDK = join(root, "tools/sdk/iPhoneOS5.1.sdk");
const LD = join(root, "tools/sdk/toolchain/bin/arm-apple-darwin11-ld");
const toolchain = existsSync(SDK) && existsSync(LD) ? {} : { skip: "no SDK or linker in tools/sdk: see `make doctor`" };

const APP = join(root, "build/Kaps.app");
const EXE = join(APP, "Kaps");
const DYLIB = join(root, "build/KapsTweak.dylib");
const FILTER = join(root, "build/KapsTweak.plist");
const WALLPAPER = join(APP, "Wallpaper.png");
const NOTIFY = join(root, "build/kaps-notify");

let built;
function build() {
  built ??= make("build");
  assert.equal(built.status, 0, `make build failed:\n${built.stdout}\n${built.stderr}`);
}

const archs = (file) => run("lipo", ["-archs", file]).stdout.trim();
const loadCommands = (file) => run("otool", ["-l", file]).stdout;
const plist = (key) => run("plutil", ["-extract", key, "raw", "-o", "-", join(APP, "Info.plist")]).stdout.trim();

test("build produces an armv6 executable with min iOS <= 4.2", toolchain, () => {
  build();
  assert.ok(existsSync(EXE), "build/Kaps.app/Kaps is missing");
  assert.equal(archs(EXE), "armv6");
  const m = loadCommands(EXE).match(/LC_VERSION_MIN_IPHONEOS\s+cmdsize \d+\s+version (\d+)\.(\d+)/);
  assert.ok(m, "no LC_VERSION_MIN_IPHONEOS load command");
  const [major, minor] = [Number(m[1]), Number(m[2])];
  assert.ok(major < 4 || (major === 4 && minor <= 2), `minimum iOS is ${major}.${minor}`);
});

test("build output carries a code signature and a valid Info.plist", toolchain, () => {
  build();
  assert.match(loadCommands(EXE), /LC_CODE_SIGNATURE/, "the executable is not signed");
  assert.equal(run("plutil", ["-lint", join(APP, "Info.plist")]).status, 0, "Info.plist does not lint");
  assert.equal(plist("CFBundleExecutable"), "Kaps");
  assert.equal(plist("CFBundleIdentifier"), "dev.kaps.app");
  assert.equal(plist("MinimumOSVersion"), "4.2");
  assert.equal(plist("UIStatusBarHidden"), "true");
});

test("build links an armv6 dylib", toolchain, () => {
  build();
  assert.ok(existsSync(DYLIB), "build/KapsTweak.dylib is missing");
  assert.equal(archs(DYLIB), "armv6");
  assert.match(run("otool", ["-hv", DYLIB]).stdout, /\bDYLIB\b/);
});

test("the tweak ships with a filter that loads it only into SpringBoard", toolchain, () => {
  build();
  assert.ok(existsSync(FILTER), "build/KapsTweak.plist is missing");
  assert.equal(run("plutil", ["-lint", FILTER]).status, 0, "KapsTweak.plist does not lint");
  const bundles = JSON.parse(run("plutil", ["-extract", "Filter.Bundles", "json", "-o", "-", FILTER]).stdout);
  assert.deepEqual(bundles, ["com.apple.springboard"]);
});

test("the tweak is a signed armv6 dylib that uses the Objective-C runtime", toolchain, () => {
  build();
  assert.match(loadCommands(DYLIB), /LC_CODE_SIGNATURE/, "the tweak is not signed");
  assert.match(run("otool", ["-L", DYLIB]).stdout, /libobjc/, "the tweak does not link libobjc");
});

test("the app bundle carries a full-screen wallpaper image", toolchain, () => {
  build();
  assert.ok(existsSync(WALLPAPER), "build/Kaps.app/Wallpaper.png is missing");
  const out = run("sips", ["-g", "pixelWidth", "-g", "pixelHeight", WALLPAPER]).stdout;
  assert.match(out, /pixelWidth: 320/);
  assert.match(out, /pixelHeight: 480/);
});

test("build makes kaps-notify, a signed armv6 tool for posting notifications on the iPod", toolchain, () => {
  build();
  assert.ok(existsSync(NOTIFY), "build/kaps-notify is missing");
  assert.equal(archs(NOTIFY), "armv6");
  assert.match(run("otool", ["-hv", NOTIFY]).stdout, /\bEXECUTE\b/);
  assert.match(loadCommands(NOTIFY), /LC_CODE_SIGNATURE/, "kaps-notify is not signed");
});

test("make screenshot checks for a dev build and copies the picture from outside the USB-shared folder", () => {
  const r = make("-n", "screenshot");
  assert.equal(r.status, 0, r.stderr);
  for (const want of [
    "/var/kaps/Kaps.app/DevTools",
    "make install DEV=1",
    "kaps-notify dev.kaps.screenshot",
    "/var/mobile/Library/Caches/kaps-screenshot.png",
    "build/screenshot.png",
  ]) {
    assert.ok(r.stdout.includes(want), `screenshot does not mention ${want}:\n${r.stdout}`);
  }
  assert.ok(!r.stdout.includes("/var/mobile/Media"), "screenshots must not go to the USB-shared Media folder");
});

test("a normal build leaves the screenshot listener out", toolchain, () => {
  build();
  assert.ok(!readFileSync(EXE).includes("dev.kaps.screenshot"), "the screenshot listener is in a normal build");
  assert.ok(!existsSync(join(APP, "DevTools")), "a normal build carries the DevTools marker");
});

test("a DEV=1 build includes the screenshot listener and marks the bundle", toolchain, () => {
  const out = "build/dev-test";
  const r = make("build", "DEV=1", `BUILD=${out}`);
  assert.equal(r.status, 0, `make build DEV=1 failed:\n${r.stdout}\n${r.stderr}`);
  const exe = join(root, out, "Kaps.app/Kaps");
  assert.ok(readFileSync(exe).includes("dev.kaps.screenshot"), "the DEV=1 build has no screenshot listener");
  assert.ok(existsSync(join(root, out, "Kaps.app/DevTools")), "the DEV=1 build has no DevTools marker");
});

test("make doctor reports a missing SDK path", () => {
  const missing = "/nonexistent/iPhoneOS5.1.sdk";
  const r = make("doctor", `SDK=${missing}`);
  assert.notEqual(r.status, 0, "doctor passed with a missing SDK");
  const out = r.stdout + r.stderr;
  assert.ok(out.includes(missing), `doctor did not name the path:\n${out}`);
  assert.match(out, /Xcode 4\.4\.1/, "doctor did not say how to get the SDK");
});

test("git check-ignore covers build/, *.ipsw, toolchain.local.mk and the SDK folder", () => {
  for (const p of ["build/Kaps.app/Kaps", "x/stock.ipsw", "toolchain.local.mk", "tools/sdk/iPhoneOS5.1.sdk/SDKSettings.plist", "tools/sdk/toolchain/bin/arm-apple-darwin11-ld"]) {
    assert.equal(run("git", ["check-ignore", "-q", "--no-index", p]).status, 0, `${p} must be git-ignored`);
  }
});

test("make install dry run targets kaps-ipod and runs uicache", () => {
  const r = make("-n", "install");
  assert.equal(r.status, 0, r.stderr);
  for (const want of ["kaps-ipod", "scp -O", "/var/kaps/Kaps.app", "/Applications/Kaps.app", "uicache"]) {
    assert.ok(r.stdout.includes(want), `install does not mention ${want}:\n${r.stdout}`);
  }
});

test("make install links the tweak and its filter into Substrate and restarts SpringBoard", () => {
  const r = make("-n", "install");
  assert.equal(r.status, 0, r.stderr);
  for (const want of [
    "/var/kaps/tweak",
    "/Library/MobileSubstrate/DynamicLibraries/KapsTweak.dylib",
    "/Library/MobileSubstrate/DynamicLibraries/KapsTweak.plist",
    "sbreload",
  ]) {
    assert.ok(r.stdout.includes(want), `install does not mention ${want}:\n${r.stdout}`);
  }
});
