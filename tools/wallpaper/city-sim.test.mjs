// Tests for the city wallpaper's scene rules: what the sky, the lights and the
// train do at a given moment. The Mac preview runs these rules; the iPod's C
// code will follow the same ones (docs/plans/city-wallpaper-look.md).
import { test } from "node:test";
import assert from "node:assert/strict";
import * as scene from "./city/sim/scene.mjs";

const day = { sunrise: 6 * 60, sunset: 20 * 60 }; // minutes after the city's midnight
const times = {
  day: { ambient: [1, 1, 1], lights: 0, sky_top: [0.3, 0.6, 0.9], sky_horizon: [0.8, 0.9, 1] },
  golden: { ambient: [1, 0.8, 0.6], lights: 0, sky_top: [0.6, 0.5, 0.6], sky_horizon: [1, 0.8, 0.5] },
  blue: { ambient: [0.3, 0.3, 0.45], lights: 0.55, sky_top: [0.2, 0.3, 0.6], sky_horizon: [0.8, 0.5, 0.5] },
  night: { ambient: [0, 0, 0], lights: 1, sky_top: [0.05, 0.06, 0.14], sky_horizon: [0.1, 0.1, 0.2] },
};

test("city scene: the sun is on the horizon at sunrise and sunset, highest at midday, below at night", () => {
  assert.ok(Math.abs(scene.sunHeight(day.sunrise, day)) < 0.01);
  assert.ok(Math.abs(scene.sunHeight(day.sunset, day)) < 0.01);
  assert.ok(scene.sunHeight(13 * 60, day) > scene.sunHeight(9 * 60, day));
  assert.ok(scene.sunHeight(13 * 60, day) > 45);
  assert.ok(scene.sunHeight(1 * 60, day) < -12);
  assert.ok(scene.sunHeight(23 * 60 + 59, day) < 0 && scene.sunHeight(0, day) < 0, "midnight is night on both sides");
});

test("city scene: light is day when the sun is high and night when it is well down", () => {
  assert.deepEqual(scene.light(40, times).ambient, [1, 1, 1]);
  assert.equal(scene.light(40, times).lights, 0);
  assert.deepEqual(scene.light(-30, times).ambient, [0, 0, 0]);
  assert.equal(scene.light(-30, times).lights, 1);
});

test("city scene: light changes without a jump as the sun goes down", () => {
  let last = scene.light(30, times);
  for (let height = 30; height >= -20; height -= 0.05) {
    const now = scene.light(height, times);
    for (let c = 0; c < 3; c++) {
      assert.ok(Math.abs(now.ambient[c] - last.ambient[c]) < 0.01, `ambient steps at ${height}`);
      assert.ok(Math.abs(now.skyTop[c] - last.skyTop[c]) < 0.01, `sky steps at ${height}`);
    }
    assert.ok(now.lights >= last.lights - 1e-9, "city lights only come on as it gets darker");
    last = now;
  }
});

test("city scene: the string lights are off by day and on from dusk, and stars only show at night", () => {
  assert.equal(scene.light(20, times).strings, 0);
  assert.equal(scene.light(-3, times).strings, 1);
  assert.equal(scene.light(5, times).stars, 0);
  assert.equal(scene.light(-20, times).stars, 1);
});

test("city scene: the sun rises from behind the skyline, climbs to the top of the screen, rests there and sets again", () => {
  const frame = { width: 320, height: 480, skyline: 210, top: 28 };
  const rise = scene.sunPlace(day.sunrise, day, frame);
  const mid = scene.sunPlace(13 * 60, day, frame);
  const set = scene.sunPlace(day.sunset, day, frame);
  assert.ok(Math.abs(rise.y - frame.skyline) < 2 && Math.abs(set.y - frame.skyline) < 2);
  assert.equal(mid.y, frame.top, "through the middle of the day the sun rests at the top of the screen");
  assert.equal(scene.sunPlace(11 * 60, day, frame).y, frame.top);
  assert.ok(scene.sunPlace(11 * 60, day, frame).x < mid.x, "and keeps drifting across while it rests");
  assert.ok(rise.x !== set.x, "it rises and sets on different sides");
});

test("city scene: a train waits through the minute, leaves when the minute changes, and the next one arrives", () => {
  assert.deepEqual(scene.trains(30), [{ along: 0 }], "mid-minute one train stands at rest");
  const turn = scene.trains(0);
  assert.equal(turn.length, 2, "as the minute turns one train leaves and one approaches");
  assert.equal(turn[0].along, 0, "the leaving train starts from rest, without a jump");
  assert.ok(turn[1].along > 5, "the next train is still far down the line");
  assert.ok(scene.trains(3)[0].along < 0, "the old train pulls toward the balcony");
  const arrived = scene.trains(scene.TRAIN_ARRIVED);
  assert.deepEqual(arrived, [{ along: 0 }]);
  let last = scene.trains(0)[1].along;
  for (let s = 0.1; s < scene.TRAIN_ARRIVED; s += 0.1) {
    const next = scene.trains(s).at(-1).along;
    assert.ok(next <= last + 1e-9, "the arriving train only comes closer");
    last = next;
  }
});

test("city scene: a train drawn farther down the line shrinks toward the vanishing point", () => {
  const vanish = { x: 100, y: 200 };
  const rest = { x: 300, y: 400 };
  const still = scene.alongTrack(rest, 0, vanish, 400);
  assert.deepEqual([still.x, still.y, still.scale], [300, 400, 1], "at rest nothing moves");
  const far = scene.alongTrack(rest, 9, vanish, 400);
  assert.ok(Math.abs(far.x - 120) < 0.01 && Math.abs(far.y - 220) < 0.01, "ten times farther is a tenth of the way from the vanishing point");
  assert.equal(far.scale, 0.1);
  const near = scene.alongTrack(rest, -0.5, vanish, 400);
  assert.equal(near.scale, 2);
});

test("city scene: a car loops along the avenue, slow far away and fast close by", () => {
  const vanish = { x: 428, y: 852 };
  const car = { restY: 1500, direction: -1, head: 0 };
  let seen = 0;
  for (let second = 0; second < 600; second += 5) {
    if (scene.alongTrack({ x: 700, y: 1500 }, scene.carAlong(second, car, vanish, 2000), vanish, 1500).y > vanish.y + 150) seen++;
  }
  assert.ok(seen > 60, "it spends most of its loop where it can be seen, not as a dot at the far end");
  assert.ok(Math.abs(scene.carAlong(0, car, vanish, 2000)) < 1e-9, "it starts where it is drawn");
  const near = scene.alongTrack({ x: 700, y: 1500 }, scene.carAlong(1, car, vanish, 2000), vanish, 1500).y - 1500;
  const farCar = { restY: 1100, direction: -1, head: 0 };
  const far = scene.alongTrack({ x: 560, y: 1100 }, scene.carAlong(1, farCar, vanish, 2000), vanish, 1100).y - 1100;
  assert.ok(near > far && far > 0, "toward the balcony is down the screen, faster when close");
  for (let second = 0; second < 600; second += 7) {
    const along = scene.carAlong(second, car, vanish, 2000);
    const y = scene.alongTrack({ x: 700, y: 1500 }, along, vanish, 1500).y;
    assert.ok(y > vanish.y + 30 && y < 2000 + 90, `the car stays on the avenue (${y})`);
  }
});

test("city scene: there is less traffic at night", () => {
  assert.equal(scene.traffic(0), 1);
  assert.ok(scene.traffic(1) < 0.5 && scene.traffic(1) > 0.2);
});

test("city scene: every weather code the service sends has a scene", () => {
  for (const code of [0, 1, 2, 3, 45, 48, 51, 53, 55, 56, 57, 61, 63, 65, 66, 67, 71, 73, 75, 77, 80, 81, 82, 85, 86, 95, 96, 99, 1234]) {
    assert.ok(scene.WEATHER[scene.weatherKind(code)], `code ${code}`);
  }
  assert.equal(scene.weatherKind(0), "clear");
  assert.equal(scene.weatherKind(65), "rain");
  assert.equal(scene.weatherKind(75), "snow");
  assert.equal(scene.weatherKind(86), "snow");
  assert.equal(scene.weatherKind(95), "storm");
  assert.equal(scene.weatherKind(45), "fog");
});

test("city scene: a tapped forecast day shows for 30 seconds, then today comes back", () => {
  assert.equal(scene.shownDay(null, 0), 0);
  assert.equal(scene.shownDay(3, 5), 3);
  assert.equal(scene.shownDay(3, 29.9), 3);
  assert.equal(scene.shownDay(3, 30), 0);
});

test("city scene: clouds are separate shapes at three depths, and near ones drift faster than far ones", () => {
  const frame = { width: 320, height: 480, skyline: 210, top: 28 };
  const field = scene.cloudField(100, 0.5, frame, 18);
  assert.ok(field.length >= 8, "half cover is a good number of clouds");
  assert.ok(new Set(field.map((cloud) => cloud.shape)).size >= Math.min(field.length, 12), "neighbours are different shapes");
  assert.deepEqual([...new Set(field.map((cloud) => cloud.depth))].sort(), [0, 1, 2]);
  const later = scene.cloudField(101, 0.5, frame, 18);
  const drift = (depth) => {
    const moved = field.map((cloud, i) => [cloud, later[i]]).filter(([cloud, next]) => cloud.depth === depth && next.x > cloud.x);
    return moved.reduce((sum, [cloud, next]) => sum + next.x - cloud.x, 0) / moved.length;
  };
  assert.ok(drift(2) > drift(1) && drift(1) > drift(0), "parallax: near faster than far");
  const size = (depth) => Math.max(...field.filter((cloud) => cloud.depth === depth).map((cloud) => cloud.scale));
  assert.ok(size(2) > size(0), "near clouds are bigger");
  const height = (depth) => field.filter((cloud) => cloud.depth === depth).reduce((sum, cloud, _, all) => sum + cloud.y / all.length, 0);
  assert.ok(height(0) > height(2), "far clouds sit lower, toward the skyline");
});

test("city scene: more cover means more clouds, and a clear sky has none", () => {
  const frame = { width: 320, height: 480, skyline: 210, top: 28 };
  assert.equal(scene.cloudField(0, 0, frame, 18).length, 0);
  assert.ok(scene.cloudField(0, 1, frame, 18).length > scene.cloudField(0, 0.4, frame, 18).length);
  assert.deepEqual(scene.cloudField(7, 0.4, frame, 18), scene.cloudField(7, 0.4, frame, 18), "the same moment gives the same sky");
});

test("city scene: weather arrives over seconds, never as a cut", () => {
  assert.equal(scene.approach(0, 1, 1, 0.125), 0.125, "a second of rain wets the street an eighth of the way");
  assert.equal(scene.approach(0.95, 1, 1, 0.125), 1, "and it stops at the target");
  assert.equal(scene.approach(1, 0, 2, 0.125), 0.75, "drying goes the other way at the same rate");
});

// --- the cat ---------------------------------------------------------------

const dry = scene.WEATHER.clear;

test("city scene: the cat sleeps at night, watches the sun rise and set, and goes in when it rains or snows", () => {
  assert.equal(scene.catWants(2 * 60, dry), "sleep");
  assert.equal(scene.catWants(7 * 60, dry), "sit");
  assert.equal(scene.catWants(18 * 60 + 30, dry), "sit");
  assert.equal(scene.catWants(8 * 60 + 30, dry), "away");
  assert.equal(scene.catWants(11 * 60, dry), "sleep");
  assert.equal(scene.catWants(11 * 60, scene.WEATHER.rain), "away");
  assert.equal(scene.catWants(2 * 60, scene.WEATHER.snow), "away");
});

// Run the cat for `seconds` in small steps and list the poses it passes through.
function watch(cat, wants, seconds) {
  const seen = [cat.pose];
  for (let t = 0; t < seconds; t += 0.1) {
    cat = scene.catStep(cat, wants, 0.1);
    if (seen.at(-1) !== cat.pose) seen.push(cat.pose);
  }
  return { cat, seen };
}

test("city scene: a sleeping cat that leaves stretches first and walks off, it never vanishes", () => {
  const { cat, seen } = watch({ pose: "sleep", time: 100 }, "away", 20);
  assert.deepEqual(seen, ["sleep", "stretch", "walk-out", "away"]);
  assert.equal(cat.pose, "away");
});

test("city scene: a cat that comes back walks in, sits, and only then curls up", () => {
  const { seen } = watch({ pose: "away", time: 100 }, "sleep", 30);
  assert.deepEqual(seen, ["away", "walk-in", "sit", "sleep"]);
  assert.deepEqual(watch({ pose: "away", time: 100 }, "sit", 30).seen, ["away", "walk-in", "sit"]);
});

test("city scene: a settled cat stays put, and a waking cat stretches before it sits", () => {
  assert.deepEqual(watch({ pose: "sleep", time: 0 }, "sleep", 60).seen, ["sleep"]);
  assert.deepEqual(watch({ pose: "sit", time: 0 }, "sit", 60).seen, ["sit"]);
  assert.deepEqual(watch({ pose: "sleep", time: 50 }, "sit", 20).seen, ["sleep", "stretch", "sit"]);
});

test("city scene: a walking cat covers its path once, stepping as it goes", () => {
  let cat = scene.catStep({ pose: "sit", time: 10 }, "away", 0.1);
  assert.equal(cat.pose, "walk-out");
  assert.equal(scene.catWalk(cat).along, cat.time / scene.CAT_WALK);
  assert.equal(scene.catWalk({ pose: "walk-in", time: 0 }).along, 1, "a cat coming back starts from the far end");
  const steps = new Set();
  let last = -1;
  while (cat.pose === "walk-out") {
    const walk = scene.catWalk(cat);
    assert.ok(walk.along >= last && walk.along <= 1);
    last = walk.along;
    steps.add(walk.step);
    cat = scene.catStep(cat, "away", 0.1);
  }
  assert.deepEqual([...steps].sort(), [0, 1], "two walking drawings alternate");
  assert.ok(last > 0.95, "it walks the whole way before it is gone");
});

test("city scene: the temperature billboard is blue when cold and red when hot, with no jumps", () => {
  const cold = scene.temperatureColour(-8);
  const hot = scene.temperatureColour(40);
  assert.ok(cold[2] > cold[0], "cold is blue");
  assert.ok(hot[0] > hot[2], "hot is red");
  let last = scene.temperatureColour(-10);
  for (let t = -10; t <= 45; t += 0.5) {
    const now = scene.temperatureColour(t);
    for (let c = 0; c < 3; c++) assert.ok(Math.abs(now[c] - last[c]) < 0.05, `colour steps at ${t}`);
    last = now;
  }
});

test("city scene: a billboard shows a short number or nothing", () => {
  assert.equal(scene.panelText("temperature", { temperature: 17.6 }), "18°");
  assert.equal(scene.panelText("temperature", { temperature: -3.2 }), "-3°");
  assert.equal(scene.panelText("temperature", { temperature: null }), "");
  assert.equal(scene.panelText("unread", { unread: 0 }), "");
  assert.equal(scene.panelText("unread", { unread: 4 }), "4");
  assert.equal(scene.panelText("unread", { unread: 23 }), "9+");
});
