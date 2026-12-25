// Tests for the city wallpaper's look builder: Blender scripts that build one
// city block and render it as the layers the iPod mixes (docs/plans/city-wallpaper-look.md).
// They need Blender; without it they are skipped with a reason.
import { test } from "node:test";
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { existsSync, mkdtempSync, readFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join, dirname } from "node:path";
import { fileURLToPath } from "node:url";

const root = join(dirname(fileURLToPath(import.meta.url)), "..", "..");
const BLENDER = process.env.BLENDER || "/Applications/Blender.app/Contents/MacOS/Blender";
const SCRIPT = join(root, "tools/wallpaper/city/build_look.py");
const blender = existsSync(BLENDER) ? {} : { skip: `no Blender at ${BLENDER}: install it or set BLENDER` };

function build(...args) {
  const out = mkdtempSync(join(tmpdir(), "kaps-city-look-"));
  const run = spawnSync(
    BLENDER,
    ["-b", "--factory-startup", "--python-exit-code", "1", "--python", SCRIPT, "--", "--out", out, ...args],
    { cwd: root, encoding: "utf8", env: { ...process.env, KAPS_CITY_REFERENCE: join(out, "no-reference") } },
  );
  assert.equal(run.status, 0, `the look build failed:\n${run.stdout.slice(-3000)}\n${run.stderr.slice(-3000)}`);
  return { out, manifest: JSON.parse(readFileSync(join(out, "manifest.json"), "utf8")) };
}

// A PNG's width and height are the two big-endian integers after its IHDR tag.
function pngSize(file) {
  const png = readFileSync(file);
  assert.equal(png.toString("latin1", 1, 4), "PNG", `${file} is not a PNG`);
  return [png.readUInt32BE(16), png.readUInt32BE(20)];
}

test("city look: the same seed lists the same objects", blender, () => {
  const first = build("--list-only", "--seed", "7").manifest;
  const second = build("--list-only", "--seed", "7").manifest;
  assert.ok(first.objects.length > 20, "the block has buildings, a street and props");
  assert.deepEqual(first.objects, second.objects);
});

test("city look: a quick build writes every layer and preview at the size asked for", blender, () => {
  const { out, manifest } = build("--quick", "--size", "80x120");
  assert.deepEqual(manifest.size, [80, 120]);
  const layers = Object.keys(manifest.layers).sort();
  assert.deepEqual(layers, ["colour", "distance", "lights", "sky", "sun-day", "sun-golden"]);
  for (const file of [...Object.values(manifest.layers), ...Object.values(manifest.previews)]) {
    assert.deepEqual(pngSize(join(out, file)), [80, 120], file);
  }
  assert.deepEqual(Object.keys(manifest.previews).sort(), ["blue", "day", "golden", "night"]);
});

test("city look: a painted picture replaces the flat colours", blender, () => {
  const first = build("--quick", "--size", "40x60");
  assert.deepEqual(pngSize(join(first.out, "paint-base.png")), [40, 60]);
  // A picture of one flat colour stands in for the painted one: bigger than the layers, as a real one is.
  const painted = join(first.out, "painted.png");
  const paint = spawnSync(BLENDER, ["-b", "--factory-startup", "--python-exit-code", "1", "--python-expr",
    `import bpy; i = bpy.data.images.new("p", 80, 120); i.pixels = [0.2, 0.6, 0.2, 1.0] * (80 * 120); i.filepath_raw = r"${painted}"; i.file_format = "PNG"; i.save()`],
    { encoding: "utf8" });
  assert.equal(paint.status, 0, paint.stderr);
  const second = build("--quick", "--size", "40x60", "--paint", painted);
  const flat = readFileSync(join(first.out, "colour.png"));
  const used = readFileSync(join(second.out, "colour.png"));
  assert.deepEqual(pngSize(join(second.out, "colour.png")), [40, 60]);
  assert.notDeepEqual(used, flat, "the colour layer changed");
  assert.ok(!existsSync(join(second.out, "paint-base.png")), "a painted build writes no new base");
});

test("city look: the build succeeds without reference pictures and writes no sheet", blender, () => {
  const { out, manifest } = build("--quick", "--size", "40x60");
  assert.equal(manifest.sheet, null);
  assert.ok(!existsSync(join(out, "sheet.png")));
});

test("city look: the preview mix is tinted multiplies and adds on 8-bit layers", blender, () => {
  const run = spawnSync(
    BLENDER,
    ["-b", "--factory-startup", "--python-exit-code", "1", "--python", SCRIPT, "--", "--selftest"],
    { cwd: root, encoding: "utf8" },
  );
  assert.equal(run.status, 0, `${run.stdout.slice(-2000)}\n${run.stderr.slice(-2000)}`);
  assert.match(run.stdout, /mix self-test passed/);
});

// --- plates: the owner's picture as the art ---------------------------------

const PLATES = join(root, "tools/wallpaper/city/build_plates.py");
const plates = (...args) => spawnSync(
  BLENDER, ["-b", "--factory-startup", "--python-exit-code", "1", "--python", PLATES, "--", ...args],
  { cwd: root, encoding: "utf8" });

test("city plates: an edited picture that came back shifted and stretched is lined up with the master", blender, () => {
  const run = plates("--selftest");
  assert.equal(run.status, 0, `${run.stdout.slice(-2000)}\n${run.stderr.slice(-2000)}`);
  assert.match(run.stdout, /line-up self-test passed/);
});

test("city plates: layers and previews are written at the size asked for, with nothing cropped", blender, () => {
  const out = mkdtempSync(join(tmpdir(), "kaps-city-plates-"));
  const run = plates("--demo", "--size", "40x60", "--out", out);
  assert.equal(run.status, 0, `${run.stdout.slice(-2000)}\n${run.stderr.slice(-2000)}`);
  const manifest = JSON.parse(readFileSync(join(out, "manifest.json"), "utf8"));
  assert.deepEqual(Object.keys(manifest.layers).sort(), ["colour", "distance", "front", "lights", "road", "sky", "snow", "snow-night", "strings"]);
  assert.ok(manifest.movers.length >= 1, "what the emptied plate lost is found as a mover");
  assert.ok(existsSync(join(out, manifest.pieces.movers)) && existsSync(join(out, manifest.pieces.clouds)));
  for (const file of [...Object.values(manifest.layers), ...Object.values(manifest.previews)]) {
    assert.deepEqual(pngSize(join(out, file)), [40, 60], file);
  }
  assert.deepEqual(Object.keys(manifest.previews).sort(), ["blue", "day", "golden", "night"]);
  for (const plate of Object.values(manifest.plates)) {
    assert.ok(plate.residual_px < 1, `a plate is within a pixel of the master: ${JSON.stringify(plate)}`);
  }
});
