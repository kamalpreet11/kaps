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

test("the app bundle carries the home screen icon", toolchain, () => {
  build();
  const icon = join(APP, "Icon.png");
  assert.ok(existsSync(icon), "build/Kaps.app/Icon.png is missing");
  const out = run("sips", ["-g", "pixelWidth", "-g", "pixelHeight", icon]).stdout;
  assert.match(out, /pixelWidth: 57/);
  assert.match(out, /pixelHeight: 57/);
  assert.equal(plist("CFBundleIconFile"), "Icon.png");
});

test("the app bundle carries the city wallpaper's layers, and the app links OpenGL ES to draw them", toolchain, () => {
  build();
  const city = join(APP, "wallpapers/city/portrait");
  for (const layer of ["colour.png", "lights.png"]) {
    assert.ok(existsSync(join(city, layer)), `build/Kaps.app/wallpapers/city/portrait/${layer} is missing`);
    const out = run("sips", ["-g", "pixelWidth", "-g", "pixelHeight", join(city, layer)]).stdout;
    assert.match(out, /pixelWidth: 320/, `${layer} is the screen's width`);
    assert.match(out, /pixelHeight: 480/, `${layer} is the screen's height`);
  }
  const scene = JSON.parse(readFileSync(join(city, "scene.json"), "utf8"));
  assert.deepEqual(scene.size, [320, 480]);
  assert.deepEqual(Object.keys(scene.times).sort(), ["blue", "day", "golden", "night"]);
  const wide = JSON.parse(readFileSync(join(APP, "wallpapers/city/landscape/scene.json"), "utf8"));
  assert.deepEqual(wide.size, [480, 320], "the landscape view is the screen turned");
  for (const view of [scene, wide]) {
    assert.ok(view.train && view.cars.length > 0 && view.clouds.length > 0, "a view says where its movers and clouds go");
    assert.deepEqual(Object.keys(view.pets).sort(), ["beagle", "cat"], "both pets have their poses");
    assert.equal(view.billboards.length, 2);
  }
  for (const sheet of ["movers.png", "clouds.png", "sky.png", "cat.png", "beagle.png", "front.png", "road.png", "strings.png"]) {
    assert.ok(existsSync(join(city, sheet)), `build/Kaps.app/wallpapers/city/portrait/${sheet} is missing`);
  }
  for (const view of ["portrait", "landscape"]) {
    assert.ok(existsSync(join(APP, "wallpapers/city", view, "snow-night.png")), `the ${view} view has no snow lying on it at night`);
  }
  const linked = run("otool", ["-L", EXE]).stdout;
  assert.match(linked, /OpenGLES/, "the app does not link OpenGL ES");
  assert.match(linked, /QuartzCore/, "the app does not link QuartzCore");
});

test("build makes kaps-notify, a signed armv6 tool for posting notifications on the iPod", toolchain, () => {
  build();
  assert.ok(existsSync(NOTIFY), "build/kaps-notify is missing");
  assert.equal(archs(NOTIFY), "armv6");
  assert.match(run("otool", ["-hv", NOTIFY]).stdout, /\bEXECUTE\b/);
  assert.match(loadCommands(NOTIFY), /LC_CODE_SIGNATURE/, "kaps-notify is not signed");
});

test("make reload swaps the app and reopens it without restarting SpringBoard", () => {
  const r = make("-n", "reload", "DEV=1");
  assert.equal(r.status, 0, r.stderr);
  for (const want of ["/var/kaps/Kaps.app/DevTools", "killall Kaps", "kaps-notify dev.kaps.open"]) {
    assert.ok(r.stdout.includes(want), `make reload does not mention ${want}`);
  }
  assert.ok(!r.stdout.includes("sbreload"), "make reload must not restart SpringBoard");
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

const FETCH = join(root, "build/kaps-fetch");
const makefile = () => readFileSync(join(root, "Makefile"), "utf8");

test("Mbed TLS and the CA bundle are pinned by version and checksum", () => {
  const mk = makefile();
  assert.match(mk, /^MBEDTLS_VERSION\s*:=\s*4\.1\.\d+$/m, "Mbed TLS is not pinned to the 4.1 LTS line");
  assert.match(mk, /^MBEDTLS_SHA256\s*:=\s*[0-9a-f]{64}$/m, "Mbed TLS has no pinned SHA-256");
  assert.match(mk, /^CA_BUNDLE_DATE\s*:=\s*\d{4}-\d{2}-\d{2}$/m, "the CA bundle has no pinned date");
  assert.match(mk, /^CA_BUNDLE_SHA256\s*:=\s*[0-9a-f]{64}$/m, "the CA bundle has no pinned SHA-256");
  assert.match(mk, /shasum -a 256 -c/, "downloads are not checked against their checksums");
  const r = make("-n", "vendor", "VENDOR=/nonexistent/vendor");
  assert.equal(r.status, 0, r.stderr);
  assert.match(r.stdout, /mbedtls-4\.1\.\d+\.tar\.bz2/);
  assert.match(r.stdout, /cacert-\d{4}-\d{2}-\d{2}\.pem/);
});

test("the app links Mbed TLS for armv6 and carries the CA bundle", toolchain, () => {
  build();
  const exe = readFileSync(EXE);
  assert.ok(exe.includes("TLS1-3-CHACHA20-POLY1305-SHA256"), "the app has no TLS 1.3 cipher suites");
  const ca = join(APP, "cacert.pem");
  assert.ok(existsSync(ca), "build/Kaps.app/cacert.pem is missing");
  const pems = readFileSync(ca, "utf8").match(/-----BEGIN CERTIFICATE-----/g) ?? [];
  assert.ok(pems.length > 100, `the CA bundle holds only ${pems.length} certificates`);
});

test("build makes kaps-fetch, a signed armv6 tool for checking TLS on the iPod", toolchain, () => {
  build();
  assert.ok(existsSync(FETCH), "build/kaps-fetch is missing");
  assert.equal(archs(FETCH), "armv6");
  assert.match(loadCommands(FETCH), /LC_CODE_SIGNATURE/, "kaps-fetch is not signed");
  assert.match(run("otool", ["-L", FETCH]).stdout, /libgcc_s\.1/, "kaps-fetch does not link libgcc_s for armv6 division");
});

test("every lib/kaps module has a host test", () => {
  const modules = makefile().match(/^LIB_MODULES\s*:=([\s\S]*?)\n(?!\s)/m)[1].replace(/\\\n/g, " ").trim().split(/\s+/);
  for (const m of modules) {
    assert.ok(existsSync(join(root, "lib/kaps", `${m}.c`)), `lib/kaps/${m}.c is missing`);
    assert.ok(existsSync(join(root, "lib/kaps/tests", `${m}_test.c`)), `lib/kaps/${m} has no host test`);
  }
  assert.ok(modules.includes("tls") && modules.includes("json"), "the TLS and JSON modules are not built");
});

test("make install copies kaps-fetch to the iPod", () => {
  const r = make("-n", "install");
  assert.equal(r.status, 0, r.stderr);
  assert.match(r.stdout, /kaps-fetch/, `install does not copy kaps-fetch:\n${r.stdout}`);
});

test("make doctor reports missing Mbed TLS sources and how to fetch them", () => {
  const r = make("doctor", "VENDOR=/nonexistent/vendor");
  assert.notEqual(r.status, 0, "doctor passed without Mbed TLS");
  assert.match(r.stdout + r.stderr, /make vendor/);
});

test("git ignores the fetched third-party sources", () => {
  for (const p of ["tools/vendor/mbedtls-4.1.2/library/ssl_tls.c", "tools/vendor/cacert-2026-12-03.pem"]) {
    assert.equal(run("git", ["check-ignore", "-q", "--no-index", p]).status, 0, `${p} must be git-ignored`);
  }
});
