// The city wallpaper's scene rules: what the sky, the lights and the train do
// at a given moment. Pure functions, no drawing. The Mac preview runs them, and
// the iPod's C code follows the same rules.

const clamp = (x, low = 0, high = 1) => Math.min(high, Math.max(low, x));
const smooth = (t) => t * t * (3 - 2 * t);
const blend = (a, b, t) => a.map((value, i) => value + (b[i] - value) * t);

// --- the sun and the moon -----------------------------------------------

export const SUN_PEAK = 62; // degrees at the middle of the day
export const NIGHT_DEPTH = 28; // degrees below the horizon at the middle of the night

// How high something is, in degrees, from when it rises and sets (minutes after midnight).
// Negative while it is down. Works when it sets after midnight, as the moon often does.
export function height(minutes, rise, set, peak = SUN_PEAK, depth = NIGHT_DEPTH) {
  const up = (((set - rise) % 1440) + 1440) % 1440 || 1440;
  const since = (((minutes - rise) % 1440) + 1440) % 1440;
  if (since <= up) return peak * Math.sin((Math.PI * since) / up);
  return -depth * Math.sin((Math.PI * (since - up)) / (1440 - up));
}

export const sunHeight = (minutes, day) => height(minutes, day.sunrise, day.sunset);

// Where it is on the screen: half an oval. It comes straight up from behind the
// skyline on one side, arcs over the top of the screen at the middle of its
// time up, and goes down behind the skyline on the other side. While it is down
// it travels back underneath, behind the city. `from` and `to` are shares of the width.
export function place(minutes, rise, set, frame, from = 0.42, to = 0.9) {
  const up = (((set - rise) % 1440) + 1440) % 1440 || 1440;
  const since = (((minutes - rise) % 1440) + 1440) % 1440;
  const middle = (from + to) / 2;
  const reach = (to - from) / 2;
  const tall = frame.skyline - frame.top;
  const turn = since <= up ? (Math.PI * since) / up : Math.PI + (Math.PI * (since - up)) / (1440 - up);
  return {
    x: frame.width * (middle - reach * Math.cos(turn)),
    y: frame.skyline - tall * Math.sin(turn) * (since <= up ? 1 : 0.6),
    height: height(minutes, rise, set),
  };
}

export const sunPlace = (minutes, day, frame) => place(minutes, day.sunrise, day.sunset, frame);
export const moonPlace = (minutes, day, frame) => place(minutes, day.moonrise, day.moonset, frame, 0.88, 0.45);

// --- light ----------------------------------------------------------------

// The owner's four pictures are four moments of the sun's height; in between, light is mixed from the two nearest.
export const MOMENTS = [
  [16, "day"],
  [4, "golden"],
  [-5, "blue"],
  [-12, "night"],
];

export function light(sun, times) {
  let from = MOMENTS[0];
  let to = MOMENTS[0];
  let share = 0;
  if (sun <= MOMENTS.at(-1)[0]) {
    from = to = MOMENTS.at(-1);
  } else if (sun < MOMENTS[0][0]) {
    const i = MOMENTS.findIndex(([at]) => sun >= at);
    from = MOMENTS[i - 1];
    to = MOMENTS[i];
    share = smooth((from[0] - sun) / (from[0] - to[0]));
  }
  const a = times[from[1]];
  const b = times[to[1]];
  return {
    ambient: blend(a.ambient, b.ambient, share),
    lights: a.lights + (b.lights - a.lights) * share,
    skyTop: blend(a.sky_top, b.sky_top, share),
    skyHorizon: blend(a.sky_horizon, b.sky_horizon, share),
    strings: clamp((2 - sun) / 2), // the balcony string lights come on as the sun touches the horizon
    stars: clamp((-6 - sun) / 6),
  };
}

// --- the train --------------------------------------------------------------

// Each minute: the train that stood through the last minute leaves toward the
// balcony, and the next one comes up the line and stops. `along` is how far a
// train is from its resting place, measured in the distance from the eye to
// its front at rest: 0 at rest, positive down the line, negative toward the
// balcony (-1 is level with the eye).
//
// It moves as a heavy thing does. Leaving, it gains speed evenly from rest.
// Arriving, it cruises at one speed, then brakes evenly to a stop.
export const TRAIN_LEAVE = 9; // seconds the old train takes to pass the balcony
export const TRAIN_GONE = -1.6; // where it is dropped: all of it is past the edge of the screen
export const TRAIN_BRAKES = 18; // when the next one starts to brake
export const TRAIN_ARRIVED = 27;
export const TRAIN_SPEED = 0.4; // its cruising speed, per second
export const TRAIN_FAR = TRAIN_SPEED * TRAIN_BRAKES + (TRAIN_SPEED * (TRAIN_ARRIVED - TRAIN_BRAKES)) / 2; // where it is as the minute turns

export function trains(second) {
  if (second >= TRAIN_ARRIVED) return [{ along: 0 }];
  const next = { along: second < TRAIN_BRAKES ? TRAIN_FAR - TRAIN_SPEED * second : (TRAIN_SPEED * (TRAIN_ARRIVED - second) ** 2) / (2 * (TRAIN_ARRIVED - TRAIN_BRAKES)) };
  if (second >= TRAIN_LEAVE) return [next];
  const gone = second / TRAIN_LEAVE;
  return [{ along: gone === 0 ? 0 : TRAIN_GONE * gone * gone }, next];
}

// A point of a solid thing that travels the line, such as a train. The picture
// looks down the line, so the thing is its front face pushed back toward the
// vanishing point: `front` is where the point's own line to the vanishing point
// meets the front face, and `zeta` is how deep the point is, in front-face
// depths (1 on the front face, more toward the tail). Moving the thing `along`
// adds the same depth to every point, so it keeps its shape and its length.
// Returns the place times `w`: divide x and y by w. A `w` of zero or less is
// behind the viewer, which the drawing clips.
export function solid(front, zeta, along, vanish) {
  const w = zeta + along;
  return { x: vanish.x * w + (front.x - vanish.x), y: vanish.y * w + (front.y - vanish.y), w };
}

// --- traffic ----------------------------------------------------------------

// A car drawn in the picture with its wheels on row `restY` drives its lane,
// the line from where it is drawn to the vanishing point. On the road, how far
// away a thing is goes as 1 / (row - horizon). The car covers the same distance
// every second, so it crawls up the screen far away and sweeps past close by,
// and it is one drawing made bigger or smaller, never bent. It loops between
// the far end of the avenue and just past the bottom of the screen. `bottom`
// is the screen's height: distances are counted in it.
export const CAR_SPEED = 0.25;
export function carPlace(seconds, car, vanish, bottom) {
  const depth = (row) => bottom / (row - vanish.y);
  const rest = depth(car.restY);
  const near = depth(bottom * 1.17);
  const far = depth(vanish.y + bottom * 0.065);
  const span = far - near;
  const at = near + ((((rest - near + car.direction * CAR_SPEED * (seconds + car.head)) % span) + span) % span);
  const scale = rest / at;
  return { x: vanish.x + (car.x - vanish.x) * scale, y: vanish.y + (car.restY - vanish.y) * scale, scale };
}

// How much of the traffic is out: all of it by day, about a third late at night.
export const traffic = (lights) => 1 - 0.65 * lights;

// --- weather ---------------------------------------------------------------

// What each kind of weather does to the scene. `cloud` is how much sky the
// clouds cover, `dim` how much light the city loses, `wet` how hard it rains,
// `snow` and `fog` how thick they are, `flash` whether lightning strikes.
export const WEATHER = {
  clear: { cloud: 0.0, dim: 0.0, wet: 0, snow: 0, fog: 0, flash: false },
  partly: { cloud: 0.4, dim: 0.0, wet: 0, snow: 0, fog: 0, flash: false },
  cloudy: { cloud: 1.0, dim: 0.14, wet: 0, snow: 0, fog: 0.06, flash: false },
  fog: { cloud: 0.8, dim: 0.1, wet: 0, snow: 0, fog: 1, flash: false },
  rain: { cloud: 1.0, dim: 0.06, wet: 1, snow: 0, fog: 0.08, flash: false },
  storm: { cloud: 1.0, dim: 0.2, wet: 1.6, snow: 0, fog: 0.1, flash: true },
  snow: { cloud: 1.0, dim: 0.0, wet: 0, snow: 1, fog: 0.16, flash: false },
};

// A value that moves toward its target at a steady rate, so weather arrives over
// seconds and never as a cut. `rate` is how much it may change per second.
export function approach(value, target, seconds, rate) {
  const step = rate * seconds;
  return Math.abs(target - value) <= step ? target : value + Math.sign(target - value) * step;
}

// Open-Meteo's WMO weather codes, as the weather service hands them over.
export function weatherKind(code) {
  if (code === 0 || code === 1) return "clear";
  if (code === 2) return "partly";
  if (code === 3) return "cloudy";
  if (code === 45 || code === 48) return "fog";
  if ((code >= 71 && code <= 77) || code === 85 || code === 86) return "snow";
  if (code >= 95) return "storm";
  if (code >= 51 && code <= 82) return "rain";
  return "cloudy";
}

// Tapping a day on the forecast strip shows that day's weather, then the scene goes back to today.
export const FORECAST_HOLD = 30;
export function shownDay(tapped, sinceTap) {
  return tapped !== null && sinceTap < FORECAST_HOLD ? tapped : 0;
}

// --- clouds -----------------------------------------------------------------

const noise = (i, n) => {
  const x = Math.sin(i * 127.1 + n * 311.7) * 43758.5453;
  return x - Math.floor(x);
};

// Three depths of sky: far clouds are small, slow and low by the skyline; near
// ones are big, fast and high. Pixels per second and sizes are for a 320-wide screen.
export const CLOUD_DEPTHS = [
  { speed: 0.5, scale: 0.34, from: 0.62, to: 0.92 },
  { speed: 1.2, scale: 0.55, from: 0.28, to: 0.66 },
  { speed: 2.6, scale: 0.85, from: -0.04, to: 0.34 },
];

// Every cloud in the sky at `seconds`: which shape, where, how big. Each cloud
// loops on its own length of sky, so the pattern never lines up the same way twice.
export function cloudField(seconds, cover, frame, shapes) {
  const count = cover <= 0.02 ? 0 : Math.round(5 + cover * 22);
  const unit = frame.width / 320;
  const field = [];
  for (let i = 0; i < count; i++) {
    const depth = i % 3;
    const layer = CLOUD_DEPTHS[depth];
    const scale = layer.scale * (0.75 + 0.5 * noise(i, 1)) * unit;
    const loop = frame.width * (1.15 + 0.6 * noise(i, 2)) + 170 * unit;
    const x = ((noise(i, 3) * loop + seconds * layer.speed * unit * (0.85 + 0.3 * noise(i, 4))) % loop) - 180 * unit;
    const y = frame.skyline * (layer.from + (layer.to - layer.from) * noise(i, 5));
    field.push({ shape: (i * 7 + depth) % shapes, depth, x, y, scale });
  }
  return field.sort((a, b) => a.depth - b.depth);
}

// --- the cat ---------------------------------------------------------------

// The cat's day, in minutes after the city's midnight: asleep through the night,
// up to watch the sun rise and set, naps in the late morning and afternoon, and
// indoors for meals. In rain or snow it stays in.
export const CAT_ROUTINE = [
  [0, "sleep"],
  [6 * 60 + 30, "sit"],
  [8 * 60, "away"],
  [10 * 60, "sleep"],
  [13 * 60, "away"],
  [15 * 60, "sleep"],
  [18 * 60, "sit"],
  [19 * 60 + 30, "away"],
  [20 * 60 + 15, "sit"],
  [22 * 60, "sleep"],
];

export function catWants(minutes, weather) {
  if (weather.wet > 0 || weather.snow > 0) return "away";
  let wants = CAT_ROUTINE[0][1];
  for (const [from, what] of CAT_ROUTINE) if (minutes >= from) wants = what;
  return wants;
}

export const CAT_STRETCH = 2.2; // seconds
export const CAT_WALK = 5;
export const CAT_SETTLE = 3; // how long it sits before curling up

// One step of the cat. It never jumps between being there and being gone: it
// stretches, walks off, walks back, sits, and only then curls up.
export function catStep(cat, wants, seconds) {
  const time = cat.time + seconds;
  const to = (pose) => ({ pose, time: 0 });
  switch (cat.pose) {
    case "stretch":
      return time < CAT_STRETCH ? { pose: "stretch", time } : to(wants === "away" ? "walk-out" : "sit");
    case "walk-out":
      return time < CAT_WALK ? { pose: "walk-out", time } : to("away");
    case "walk-in":
      return time < CAT_WALK ? { pose: "walk-in", time } : to("sit");
    case "away":
      return wants === "away" ? { pose: "away", time } : to("walk-in");
    case "sleep":
      return wants === "sleep" ? { pose: "sleep", time } : to("stretch");
    default: // sitting
      if (wants === "away") return to("walk-out");
      if (wants === "sleep" && time >= CAT_SETTLE) return to("sleep");
      return { pose: "sit", time };
  }
}

// A walking cat: how far along its path (0 by the cushion, 1 off the balcony's
// edge) and which of its two walking drawings shows.
export function catWalk(cat) {
  const along = Math.min(1, cat.time / CAT_WALK);
  return { along: cat.pose === "walk-in" ? 1 - along : along, step: Math.floor(cat.time * 4) % 2 };
}

// --- the billboards ---------------------------------------------------------

// A billboard is a small lit panel: on the iPod about 24 by 15 pixels, so it
// shows a number, never a sentence. The temperature panel is coloured by how
// warm it is: deep blue at freezing and below, through teal and amber, to red by 35.
export function temperatureColour(celsius) {
  const stops = [[0, [0.16, 0.36, 0.78]], [12, [0.12, 0.60, 0.62]], [22, [0.92, 0.66, 0.20]], [35, [0.84, 0.24, 0.18]]];
  if (celsius <= stops[0][0]) return stops[0][1];
  for (let i = 1; i < stops.length; i++) {
    if (celsius <= stops[i][0]) {
      const share = (celsius - stops[i - 1][0]) / (stops[i][0] - stops[i - 1][0]);
      return blend(stops[i - 1][1], stops[i][1], share);
    }
  }
  return stops.at(-1)[1];
}

// What a panel says. Temperatures are whole degrees; unread counts stop at 9+,
// and a count of nothing shows nothing (the billboard stays as the owner drew it).
export function panelText(shows, data) {
  if (shows === "temperature") return data.temperature === null || data.temperature === undefined ? "" : `${Math.round(data.temperature)}°`;
  if (shows === "unread") return !data.unread ? "" : data.unread > 9 ? "9+" : String(data.unread);
  return "";
}
