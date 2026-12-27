// Tests for the Kaps logo and the icons cut from it (docs/plans/app-icon.md):
// the master in assets/, the README's copy, the iPod's home screen icon and
// the Android launcher icon. docs/plans/square-logo.md took away the background.
import { test } from "node:test";
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";

const root = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
const read = (path) => readFileSync(join(root, path), "utf8");

// A picture's width and height in pixels, read by sips.
function size(path) {
  assert.ok(existsSync(join(root, path)), `${path} is missing`);
  const out = spawnSync("sips", ["-g", "pixelWidth", "-g", "pixelHeight", join(root, path)], { encoding: "utf8" }).stdout;
  return [Number(/pixelWidth: (\d+)/.exec(out)?.[1]), Number(/pixelHeight: (\d+)/.exec(out)?.[1])];
}

// Whether a picture has transparency, read by sips.
const hasAlpha = (path) =>
  /hasAlpha: yes/.test(spawnSync("sips", ["-g", "hasAlpha", join(root, path)], { encoding: "utf8" }).stdout);

const plist = (key) =>
  spawnSync("plutil", ["-extract", key, "raw", "-o", "-", join(root, "app/Info.plist")], { encoding: "utf8" }).stdout.trim();

test("the logo is a square picture and the README opens with it", () => {
  const [width, height] = size("assets/logo.png");
  assert.equal(width, height, "assets/logo.png is not square");
  assert.ok(width >= 512, `assets/logo.png is only ${width} pixels wide`);

  const firstPicture = /<img[^>]*src="([^"]+)"|!\[[^\]]*\]\(([^)]+)\)/.exec(read("README.md"));
  assert.equal(firstPicture?.[1] ?? firstPicture?.[2], "docs/logo.png", "the README's first picture is not the logo");
  const [w, h] = size("docs/logo.png");
  assert.equal(w, h, "docs/logo.png is not square");
  for (const path of ["assets/logo.png", "docs/logo.png"]) assert.ok(hasAlpha(path), `${path} has a background`);
});

test("the iPod icon is a 57-pixel picture that Info.plist names", () => {
  assert.deepEqual(size("app/Icon.png"), [57, 57]);
  assert.ok(!hasAlpha("app/Icon.png"), "app/Icon.png has transparent pixels, which iOS 4 may show as black");
  assert.equal(plist("CFBundleIconFile"), "Icon.png");
  // Without this iOS 4 lays its own glossy shine over the icon.
  assert.equal(plist("UIPrerenderedIcon"), "true");
});

test("the Android launcher icon is the logo picture on its own ground colour", () => {
  const res = "companion/app/src/main/res";
  const icon = read(`${res}/mipmap-anydpi-v26/ic_launcher.xml`);
  assert.match(icon, /<foreground android:drawable="@mipmap\/ic_launcher_foreground"/);
  assert.match(icon, /<background android:drawable="@color\/logo_ground"/);
  // 108dp at the densest bucket; Android scales it down for the others.
  assert.deepEqual(size(`${res}/mipmap-xxxhdpi/ic_launcher_foreground.png`), [432, 432]);
  assert.ok(hasAlpha(`${res}/mipmap-xxxhdpi/ic_launcher_foreground.png`), "the launcher picture has its own background");
  assert.match(read(`${res}/values/themes.xml`), /<color name="logo_ground">#[0-9A-Fa-f]{6}<\/color>/);
});
