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

test("city scene: the sun rises straight up from behind the skyline, arcs over the top of the screen and sets on the other side", () => {
  const frame = { width: 320, height: 480, skyline: 210, top: 28 };
  const rise = scene.sunPlace(day.sunrise, day, frame);
  const noon = scene.sunPlace(13 * 60, day, frame);
  const set = scene.sunPlace(day.sunset, day, frame);
  assert.ok(Math.abs(rise.y - frame.skyline) < 0.01 && Math.abs(set.y - frame.skyline) < 0.01, "it rises and sets on the skyline's row");
  assert.ok(Math.abs(noon.y - frame.top) < 0.01, "at the middle of the day it is at the top of the screen");
  assert.ok(Math.abs(noon.x - (rise.x + set.x) / 2) < 0.01 && rise.x < set.x, "half way across, having risen on one side to set on the other");
  const early = scene.sunPlace(day.sunrise + 30, day, frame);
  assert.ok(rise.y - early.y > 3 * (early.x - rise.x), "at first it climbs far more than it drifts: it comes up from behind the buildings");
  let last = rise;
  for (let minutes = day.sunrise + 10; minutes <= 13 * 60; minutes += 10) {
    const now = scene.sunPlace(minutes, day, frame);
    assert.ok(now.y < last.y && now.x > last.x, "all morning it keeps climbing and crossing: never a flat slide");
    last = now;
  }
  const late = scene.sunPlace(13 * 60 + 200, day, frame);
  const mirror = scene.sunPlace(13 * 60 - 200, day, frame);
  assert.ok(Math.abs(late.y - mirror.y) < 0.01, "the afternoon mirrors the morning");
  const night = scene.sunPlace(1 * 60, day, frame);
  assert.ok(night.y > frame.skyline, "at night it is below the skyline, behind the city");
  const justDown = scene.sunPlace(day.sunset + 1, day, frame);
  assert.ok(Math.abs(justDown.x - set.x) < 2 && Math.abs(justDown.y - set.y) < 2, "and it goes down without a jump");
});

test("city scene: a train waits through the minute, leaves when the minute changes, and the next one arrives", () => {
  assert.deepEqual(scene.trains(45), [{ along: 0 }], "mid-minute one train stands at rest");
  const turn = scene.trains(0);
  assert.equal(turn.length, 2, "as the minute turns one train leaves and one approaches");
  assert.equal(turn[0].along, 0, "the leaving train starts from rest, without a jump");
  assert.ok(turn[1].along > 5, "the next train is still far down the line");
  assert.ok(scene.trains(3)[0].along < 0, "the old train pulls toward the balcony");
  assert.ok(Math.abs(scene.trains(scene.TRAIN_LEAVE - 0.001)[0].along - scene.TRAIN_GONE) < 0.01, "and is past the balcony by the time it is dropped");
  assert.deepEqual(scene.trains(scene.TRAIN_ARRIVED), [{ along: 0 }]);
});

test("city scene: a train moves as a heavy thing does: it pulls away gently, comes in at a steady speed and brakes to a stop", () => {
  const step = 0.05;
  const leaving = [];
  for (let s = 0; s < scene.TRAIN_LEAVE - step; s += step) leaving.push(scene.trains(s)[0].along);
  for (let i = 2; i < leaving.length; i++) {
    const gain = leaving[i] - 2 * leaving[i - 1] + leaving[i - 2];
    assert.ok(Math.abs(gain - (leaving[2] - 2 * leaving[1] + leaving[0])) < 1e-9, "the leaving train gains speed evenly");
  }
  const coming = [];
  for (let s = 0; s <= scene.TRAIN_ARRIVED + step; s += step) coming.push(scene.trains(s).at(-1).along);
  let fastest = 0;
  for (let i = 1; i < coming.length; i++) {
    const speed = (coming[i - 1] - coming[i]) / step;
    assert.ok(speed >= -1e-9, "the arriving train only comes closer");
    if (i > 1) assert.ok(Math.abs(speed - (coming[i - 2] - coming[i - 1]) / step) < 0.01, "and its speed never jumps");
    fastest = Math.max(fastest, speed);
  }
  assert.ok(Math.abs(fastest - scene.TRAIN_SPEED) < 1e-6, "it cruises at one speed");
  assert.ok(Math.abs((coming.at(-3) - coming.at(-2)) / step) < 0.02, "and has all but stopped as it reaches its place");
});

test("city scene: a solid thing on the line keeps its shape as it moves", () => {
  const vanish = { x: 100, y: 200 };
  const onScreen = (front, zeta, along) => {
    const point = scene.solid(front, zeta, along, vanish);
    return { x: point.x / point.w, y: point.y / point.w };
  };
  // The front face of a train: four corners, all as deep as each other.
  const face = [{ x: 300, y: 380 }, { x: 340, y: 380 }, { x: 340, y: 420 }, { x: 300, y: 420 }];
  assert.deepEqual(face.map((corner) => onScreen(corner, 1, 0)), face, "at rest every point is where it was drawn");
  for (const along of [-0.5, 3, 9]) {
    const moved = face.map((corner) => onScreen(corner, 1, along));
    const wide = moved[1].x - moved[0].x;
    const high = moved[3].y - moved[0].y;
    assert.ok(Math.abs(wide - 40 / (1 + along)) < 1e-9 && Math.abs(high - 40 / (1 + along)) < 1e-9, "the face stays a square, only bigger or smaller");
    assert.ok(Math.abs(moved[0].y - moved[1].y) < 1e-9 && Math.abs(moved[1].x - moved[2].x) < 1e-9, "and stays upright");
  }
  // A point half a train back along the roof: twice as deep as the front at rest.
  const tail = onScreen(face[0], 2, 0);
  assert.deepEqual(tail, { x: 200, y: 290 }, "a point twice as deep is drawn half as far from the vanishing point");
  for (const along of [-0.5, 0, 4]) {
    const head = onScreen(face[0], 1, along);
    const back = onScreen(face[0], 2, along);
    const slope = (p) => (p.y - vanish.y) / (p.x - vanish.x);
    assert.ok(Math.abs(slope(head) - slope(back)) < 1e-9, "the roof's edge stays on its own line to the vanishing point");
    const depth = (p) => (face[0].x - vanish.x) / (p.x - vanish.x);
    assert.ok(Math.abs(depth(back) - depth(head) - 1) < 1e-9, "and the train stays the same length in depth, wherever it is");
  }
  const far = onScreen(face[2], 1, 999);
  assert.ok(Math.hypot(far.x - vanish.x, far.y - vanish.y) < 0.4, "far down the line it shrinks into the vanishing point");
  assert.ok(scene.solid(face[0], 1, -1.2, vanish).w < 0, "past the eye it is behind the viewer, which the drawing clips");
});

test("city scene: a car drives its lane at a steady speed and keeps its shape", () => {
  const vanish = { x: 428, y: 852 };
  const bottom = 2000;
  const car = { x: 700, restY: 1500, direction: -1, head: 0 };
  const start = scene.carPlace(0, car, vanish, bottom);
  assert.ok(Math.abs(start.x - 700) < 1e-9 && Math.abs(start.y - 1500) < 1e-9 && Math.abs(start.scale - 1) < 1e-9, "it starts where it is drawn, at its drawn size");
  const depth = (place) => bottom / (place.y - vanish.y); // how far away it is
  const a = scene.carPlace(0, car, vanish, bottom);
  const b = scene.carPlace(1, car, vanish, bottom);
  const c = scene.carPlace(2, car, vanish, bottom);
  assert.ok(Math.abs((depth(a) - depth(b)) - (depth(b) - depth(c))) < 1e-9, "equal times, equal distances along the road");
  assert.ok(Math.abs(depth(a) - depth(b) - scene.CAR_SPEED) < 1e-9);
  assert.ok(c.y - b.y > b.y - a.y && b.y > a.y, "so toward the balcony it moves down the screen, faster as it nears");
  const away = scene.carPlace(1, { ...car, direction: 1 }, vanish, bottom);
  assert.ok(away.y < 1500 && away.scale < 1, "the other way it climbs the screen and shrinks");
  let seen = 0;
  for (let second = 0; second < 600; second += 3) {
    const place = scene.carPlace(second, car, vanish, bottom);
    assert.ok(Math.abs((place.x - vanish.x) / (place.y - vanish.y) - (700 - vanish.x) / (1500 - vanish.y)) < 1e-9, "it never leaves its lane");
    assert.ok(Math.abs(place.scale - (place.y - vanish.y) / (1500 - vanish.y)) < 1e-9, "its size is its distance and nothing else");
    assert.ok(place.y > vanish.y + 0.05 * bottom && place.y < bottom * 1.2, `it stays on the avenue (${place.y})`);
    if (place.y > vanish.y + 0.1 * bottom && place.y < bottom) seen++;
  }
  assert.ok(seen > 60, "it spends a fair share of its loop where it can be seen");
});

test("city scene: there is less traffic at night", () => {
  assert.equal(scene.traffic(0), 1);
  assert.ok(scene.traffic(1) < 0.5 && scene.traffic(1) > 0.2);
});

test("city scene: at night snow lies on the city, coming in as the dry night picture goes out", () => {
  assert.deepEqual(scene.nightPictures(1, 0), { dry: 1, snowy: 0 }, "a dry night");
  assert.deepEqual(scene.nightPictures(1, 1), { dry: 0, snowy: 1 }, "a night under settled snow");
  assert.deepEqual(scene.nightPictures(0, 1), { dry: 0, snowy: 0 }, "by day neither is added");
  for (const lights of [0.2, 0.55, 1]) {
    for (const white of [0, 0.3, 0.7, 1]) {
      const { dry, snowy } = scene.nightPictures(lights, white);
      assert.ok(Math.abs(dry + snowy - lights) < 1e-9, "the city's lights don't jump as snow settles");
    }
  }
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

test("city scene: a line too long for its box scrolls round and round, and one that fits stays put", () => {
  assert.equal(scene.marquee(100, 80, 120, 40, 24), 0, "a line that fits does not move");
  assert.equal(scene.marquee(100, 120, 120, 40, 24), 0);
  assert.equal(scene.marquee(0, 300, 120, 40, 24), 0, "a long line starts at its beginning");
  assert.ok(Math.abs(scene.marquee(2, 300, 120, 40, 24) - 48) < 1e-9, "and moves left at a steady speed");
  assert.ok(Math.abs(scene.marquee(340 / 24 + 1, 300, 120, 40, 24) - 24) < 1e-9, "coming round after its own length and a gap");
  let last = scene.marquee(0, 300, 120, 40, 24);
  for (let t = 0.05; t < 60; t += 0.05) {
    const at = scene.marquee(t, 300, 120, 40, 24);
    assert.ok(at >= 0 && at < 340, "it never leaves its loop");
    assert.ok(Math.abs((((at - last) % 340) + 340) % 340 - 1.2) < 1e-6, "and never jumps: each moment moves it the same");
    last = at;
  }
  assert.equal(scene.marquee(NaN, 300, 120, 40, 24), 0);
});

test("city scene: shut, only the card's handle shows; open, the card has slid up from under the screen", () => {
  const pet = { right: 112 };
  const tall = scene.card(320, 480, pet, 80);
  assert.deepEqual([tall.x, tall.w], [10, 300], "upright it runs the screen's width");
  assert.equal(tall.y, 480, "shut, the card itself is under the screen's bottom edge");
  assert.equal(tall.tab.y + tall.tab.h, 480, "and only the tab shows, standing on that edge");
  assert.ok(tall.tab.h >= 24 && tall.tab.h <= 30, "big enough for the city's name and a thumb");
  assert.equal(tall.tab.w, 80 + 32, "it is cut to the name, with room either side");
  assert.equal(scene.card(320, 480, pet, 20).tab.w, 64, "a short name still gets a tab worth touching");
  assert.equal(scene.card(320, 480, pet, 0).tab.w, 64);
  assert.equal(scene.card(320, 480, pet, NaN).tab.w, 64);
  assert.equal(scene.card(320, 480, pet, 900).tab.w, 300 - 48, "a very long name's tab stops short of the card's corners");
  const wide = scene.card(480, 320, { right: 117 }, 80);
  assert.equal(wide.h, tall.h, "turned, it is the same card");
  assert.equal(wide.x, 125, "which stands to the right of the cushion");
  assert.equal(480 - (wide.x + wide.w), 10, "and keeps its margin on the right");
  assert.deepEqual([scene.card(480, 320, null, 80).x, scene.card(480, 320, null, 80).w], [10, 460], "with no pet's place to mind it runs the width");
  for (const [w, h, ends] of [[320, 480, pet], [480, 320, { right: 117 }]]) {
    const shut = scene.card(w, h, ends, 80, 0), half = scene.card(w, h, ends, 80, 0.5), open = scene.card(w, h, ends, 80, 1);
    assert.equal(h - (open.y + open.h), 8, "open, it floats just off the bottom");
    assert.ok(Math.abs(half.y - (shut.y + open.y) / 2) < 1e-9, "half open is half way");
    for (const c of [shut, half, open]) {
      assert.deepEqual([c.x, c.w, c.h], [shut.x, shut.w, open.h], "its size and sides never change");
      assert.ok(Math.abs(c.tab.x + c.tab.w / 2 - (c.x + c.w / 2)) < 1e-9, "the tab is in the middle");
      assert.ok(Math.abs(c.tab.y + c.tab.h - c.y) < 1e-9, "and stands on the top edge");
      assert.equal(c.tab.w, shut.tab.w);
      assert.ok(Math.abs(c.lineY - c.y - (open.lineY - open.y)) < 1e-9 && Math.abs(c.lowsY - c.y - (open.lowsY - open.y)) < 1e-9, "everything on the card rides with it");
      assert.ok(c.pad >= 12, "text and icons keep clear of the card's sides");
    }
    assert.ok(open.lineY - open.y >= 10, "there is air above the conditions line");
    assert.ok(open.y + open.h - (open.weekY + open.weekH) >= 10, "and under the week");
    assert.ok(open.namesY - open.weekY >= 10 && open.weekY + open.weekH - open.lowsY >= 10, "a day keeps clear of its pill's ends");
    assert.ok(open.ruleY > open.lineY + open.lineH && open.ruleY < open.weekY, "the hairline lies between the line and the week");
    assert.ok(open.weekY < open.namesY && open.namesY < open.iconsY && open.iconsY < open.highsY && open.highsY < open.lowsY && open.lowsY < open.weekY + open.weekH, "day, icon, high, low, top to bottom");
    assert.ok(open.highsY - open.iconsY >= 14 && open.lowsY - open.highsY >= 11, "with room for each");
  }
});

test("city scene: the week slides open and shut with an ease, and shuts by itself after 30 seconds", () => {
  const T = scene.DRAWER_SECONDS;
  assert.ok(T >= 0.25 && T <= 0.5, "about a third of a second");
  assert.equal(scene.drawer(0, true, 0), 0, "it starts where it was");
  assert.equal(scene.drawer(0, true, T), 1, "and is open when its time is up");
  assert.equal(scene.drawer(0, true, 99), 1);
  assert.ok(Math.abs(scene.drawer(0, true, T / 2) - 0.5) < 1e-9, "half way at half time");
  assert.ok(scene.drawer(0, true, T * 0.1) < 0.05, "it starts gently");
  assert.ok(scene.drawer(0, true, T * 0.9) > 0.95, "and ends gently");
  let last = 0;
  for (let t = 0; t <= T; t += T / 40) {
    const at = scene.drawer(0, true, t);
    assert.ok(at >= last && at <= 1, "always opening");
    last = at;
  }
  assert.equal(scene.drawer(1, false, 0), 1);
  assert.equal(scene.drawer(1, false, T), 0, "shutting is the same, the other way");
  assert.ok(Math.abs(scene.drawer(1, false, T / 2) - 0.5) < 1e-9);
  assert.equal(scene.drawer(0.4, false, 0), 0.4, "turned round half way, it goes back from where it was");
  assert.equal(scene.drawer(0.4, true, T), 1);
  assert.equal(scene.drawer(0, true, -1), 0, "a clock that went backwards moves nothing");
  assert.equal(scene.drawer(0, true, NaN), 1, "and a time that is not a number shows it arrived");
  assert.equal(scene.drawerTimedOut(29.9), false);
  assert.equal(scene.drawerTimedOut(30), true, "30 seconds after the last touch it shuts");
});

test("city scene: a touch on the handle opens the card, and a tap on a day picks it only when the card is open", () => {
  const pet = { right: 112 };
  const shut = scene.card(320, 480, pet, 80, 0), half = scene.card(320, 480, pet, 80, 0.5), open = scene.card(320, 480, pet, 80, 1);
  const at = Array.from({ length: 7 }, (_, day) => scene.cardSlot(open, day));
  const step = at[1] - at[0];
  for (let day = 1; day < 7; day++) assert.ok(Math.abs(at[day] - at[day - 1] - step) < 1e-9, "the week's columns are one step apart");
  assert.ok(Math.abs(at[0] - (open.x + open.pad) - (open.x + open.w - open.pad - at[6])) < 1e-9, "as far from the left padding as from the right");
  assert.ok(at[0] - 19 >= open.x + open.pad - 1e-9, "the pill on the first day stays inside the padding");
  assert.ok(step >= 34, "wide enough for a day's temperatures");
  for (const c of [shut, half, open]) {
    const mid = c.x + c.w / 2;
    assert.equal(scene.cardTabAt(c, mid, c.tab.y + c.tab.h / 2), true, "a touch on the tab");
    assert.equal(scene.cardTabAt(c, mid, c.tab.y - 6), true, "or a little above it, for a thumb");
    assert.equal(scene.cardTabAt(c, c.tab.x + 2, c.tab.y + 3), true, "or at its corner");
    assert.equal(scene.cardTabAt(c, c.tab.x + c.tab.w - 2, c.y - 1), true);
    assert.equal(scene.cardTabAt(c, mid, c.tab.y - 30), false, "but not well above it");
    assert.equal(scene.cardTabAt(c, c.x + 20, c.tab.y + 4), false, "nor beside it, which is the scene");
    assert.equal(scene.cardTabAt(c, NaN, c.tab.y + 4), false);
  }
  assert.equal(scene.cardTabAt(open, open.x + open.pad, open.lineY + 4), true, "on the open card the conditions line counts too");
  assert.equal(scene.cardTabAt(open, open.x - 4, open.lineY + 4), false, "but not off its side");
  assert.equal(scene.cardTabAt(open, at[3], open.iconsY), false, "the week's rows are not the tab");
  for (let day = 0; day < 7; day++) {
    for (const row of [open.namesY, open.iconsY, open.highsY, open.lowsY]) assert.equal(scene.cardDayAt(open, at[day], row, 7), day, "anywhere down a day's column picks it");
  }
  assert.equal(scene.cardDayAt(open, at[2] + step * 0.4, open.iconsY, 7), 2, "a tap a little off still finds the nearest day");
  assert.equal(scene.cardDayAt(open, at[2] + step * 0.6, open.iconsY, 7), 3);
  assert.equal(scene.cardDayAt(open, at[3], open.lineY + 4, 7), -1, "a tap on the conditions line picks no day");
  assert.equal(scene.cardDayAt(open, at[3], open.tab.y + 4, 7), -1, "nor one on the tab");
  assert.equal(scene.cardDayAt(open, open.x - 4, open.iconsY, 7), -1, "nor one off its side");
  assert.equal(scene.cardDayAt(open, at[5], open.iconsY, 4), -1, "nor one on a day the forecast does not reach");
  assert.equal(scene.cardDayAt(open, at[6], open.y + open.h + 4, 7), 6, "a thumb landing just under the card still counts");
  assert.equal(scene.cardDayAt(open, NaN, open.iconsY, 7), -1);
  assert.equal(scene.cardDayAt(half, at[3], half.iconsY, 7), -1, "while it is still moving there are no days to pick");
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
  assert.equal(scene.panelText("temperature", { temperature: 20, feelsLike: 17.6 }), "18°");
  assert.equal(scene.panelText("temperature", { temperature: 1, feelsLike: -3.2 }), "-3°");
  assert.equal(scene.panelText("temperature", { temperature: 5, feelsLike: null }), "");
  assert.equal(scene.panelText("unread", { unread: 0 }), "");
  assert.equal(scene.panelText("unread", { unread: 4 }), "4");
  assert.equal(scene.panelText("unread", { unread: 23 }), "9+");
});

// The preview's local server: only this Mac's own browser, only the preview's folders.
test("city preview server: only a request addressed to this Mac is answered", async () => {
  const { hostAllowed } = await import("./city/sim/serve.mjs");
  assert.equal(hostAllowed("127.0.0.1:8766", 8766), true);
  assert.equal(hostAllowed("localhost:8766", 8766), true);
  assert.equal(hostAllowed("LOCALHOST:8766", 8766), true);
  assert.equal(hostAllowed("rebound.example:8766", 8766), false);
  assert.equal(hostAllowed("127.0.0.1:9999", 8766), false);
  assert.equal(hostAllowed("127.0.0.1.example:8766", 8766), false);
  assert.equal(hostAllowed(undefined, 8766), false);
});

test("city preview server: only the preview's own folders are served", async () => {
  const { fileFor } = await import("./city/sim/serve.mjs");
  const root = "/repo";
  assert.equal(fileFor(root, "/tools/wallpaper/city/sim/index.html?t=720"), "/repo/tools/wallpaper/city/sim/index.html");
  assert.equal(fileFor(root, "/build/wallpaper/city/portrait/manifest.json"), "/repo/build/wallpaper/city/portrait/manifest.json");
  for (const refused of [
    "/AGENTS.md",
    "/.env",
    "/.git/config",
    "/tools/wallpaper/city/build_plates.py",
    "/tools/wallpaper/city/sim/../../../../.env",
    "/tools/wallpaper/city/sim/%2e%2e/%2e%2e/look.json",
    "/tools/wallpaper/city/simulator/x.html",
    "/build/wallpaper/city/../../../.env",
    "/build/wallpaper/cityscape/x.png",
    "/tools/wallpaper/city/sim/%zz",
  ]) {
    assert.equal(fileFor(root, refused), null, refused);
  }
});

test("city scene: night clouds catch the city's light and stand out from the sky", () => {
  const sum = (c) => c[0] + c[1] + c[2];
  const dark = [0, 0, 0];
  const nightSky = [0.15, 0.18, 0.23]; // the overcast night sky behind them
  for (const [kind, weather] of Object.entries(scene.WEATHER)) {
    for (const depth of [0, 1, 2]) {
      const tint = scene.cloudTint(dark, 1, weather, depth);
      assert.ok(sum(tint) >= sum(nightSky) * (1 - 0.35 * scene.gloom(weather)) * 1.3, `${kind} clouds at depth ${depth} blend into the sky`);
      for (const v of [...tint, ...scene.cloudTint([1, 1, 1], 1, weather, depth)]) assert.ok(v >= 0 && v <= 1, "a cloud's colour stays between 0 and 1");
    }
  }
  const low = scene.cloudTint(dark, 1, scene.WEATHER.cloudy, 0);
  const high = scene.cloudTint(dark, 1, scene.WEATHER.cloudy, 2);
  assert.ok(sum(low) > sum(high), "clouds low over the skyline are the brightest");
  assert.ok(low[0] - low[2] > high[0] - high[2] + 0.05, "and the warmest");
  assert.ok(sum(scene.cloudTint(dark, 1, scene.WEATHER.rain, 2)) < sum(high), "rain cloud is darker than dry cloud");
  assert.ok(Math.abs(scene.cloudTint([1, 1, 1], 0, scene.WEATHER.partly, 0)[0] - (1 - 0.45 * 0.16 * 0.4)) < 0.001, "by day the city adds nothing");
});

test("city scene: the moon shows softly behind clouds and faintly through them", () => {
  const clear = scene.moonLight(-20, scene.WEATHER.clear);
  assert.ok(Math.abs(clear.behind - 1) < 0.001 && clear.through === 0, "full strength on a clear night");
  const cloudy = scene.moonLight(-20, scene.WEATHER.cloudy);
  assert.ok(Math.abs(cloudy.behind - 0.45) < 0.001, "an overcast sky leaves it 45%");
  assert.ok(cloudy.through > 0.15 && cloudy.through < cloudy.behind, "and it shines faintly through a cloud");
  assert.ok(scene.moonLight(-20, scene.WEATHER.rain).through < cloudy.through, "less through rain cloud");
  const day = scene.moonLight(10, scene.WEATHER.cloudy);
  assert.ok(day.behind === 0 && day.through === 0, "by day it does not show");
});

test("city scene: an overcast day is grey, and its clouds read as one layer", () => {
  const spread = (c) => Math.max(...c) - Math.min(...c);
  const day = [0.86, 0.86, 0.86];
  const noon = scene.overcast(50, day, scene.WEATHER.cloudy);
  assert.equal(noon.share, 1, "an overcast noon is fully grey");
  for (const colour of [noon.top, noon.horizon, ...noon.clouds]) {
    assert.ok(spread(colour) < 0.08, "nothing in it is blue");
    assert.ok(colour.every((v) => v > 0.4 && v <= 1), "it is a pale grey");
  }
  for (const cloud of noon.clouds) {
    assert.ok(cloud.every((v, i) => Math.abs(v - (noon.top[i] + noon.horizon[i]) / 2) < 0.16), "clouds are close to the sky's colour");
  }
  assert.ok(noon.glow > 0.2 && noon.glow < 0.7, "the sun is a faint glow");
  for (const kind of Object.keys(scene.WEATHER).filter((k) => k !== "cloudy")) {
    const other = scene.overcast(50, day, scene.WEATHER[kind]);
    assert.ok(other.share === 0 && other.glow === 0, `${kind} keeps its own sky`);
  }
  let last = 1;
  for (let sun = 20; sun >= -20; sun -= 0.5) {
    const { share } = scene.overcast(sun, day, scene.WEATHER.cloudy);
    assert.ok(share <= last && last - share < 0.12, "the grey goes with the light, without a jump");
    last = share;
  }
  const night = scene.overcast(-6, [0.2, 0.2, 0.3], scene.WEATHER.cloudy);
  assert.ok(night.share === 0 && night.glow === 0, "an overcast night keeps its own sky");
});
