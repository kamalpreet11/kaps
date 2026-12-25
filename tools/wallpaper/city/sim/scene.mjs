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

// --- snow at night -----------------------------------------------------------

// How strongly each night picture is added: the snowy one comes in as the dry one
// goes out, so the city's lights keep their strength. `white` is how far snow has settled.
export const nightPictures = (lights, white) => ({ dry: lights * (1 - white), snowy: lights * white });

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

// How heavy the weather's clouds are, 0 to 1: how far they darken themselves and the sky behind them.
export const gloom = (weather) => clamp(weather.wet) * 0.42 + (weather.flash ? 0.14 : 0);

// The city's light on the clouds at night, from below: warm and strong on the far ones, low over
// the skyline, cooler and weaker on the near ones high up.
const CITY_GLOW = [[0.34, 0.25, 0.17], [0.25, 0.2, 0.17], [0.18, 0.16, 0.17]];

// A cloud's colour at one of the three depths. `ambient` is the light on the city, already dimmed
// by the weather, and `lights` how far the city's lights are on.
export function cloudTint(ambient, lights, weather, depth) {
  const dusk = [0.17, 0.19, 0.3];
  const base = Math.max(...ambient, 0.001);
  const dull = weather.cloud * weather.cloud;
  const heavy = gloom(weather);
  const lit = lights * lights * (1 - 0.35 * heavy);
  return ambient.map((v, i) => {
    const own = (dusk[i] + (v / base - dusk[i]) * Math.min(1, base * 1.1)) * (1 - 0.45 * dull * (0.4 + weather.dim * 2)) * (1 - heavy);
    return clamp(own + CITY_GLOW[depth][i] * lit);
  });
}

// How strongly the moon shows: `behind` is the moon in the sky, before the clouds are drawn;
// `through` is drawn again over them, for what shines through a cloud that crosses it.
export function moonLight(sun, weather) {
  const dull = weather.cloud * weather.cloud;
  const up = clamp((6 - sun) / 8);
  return { behind: up * (1 - 0.55 * dull), through: up * 0.3 * dull * (1 - gloom(weather)) };
}

// An overcast day: a closed pale grey sky, clouds close to its colour, and the sun a faint glow
// with no disc. `share` is how far the sky has gone over to grey; it goes as the sun sets, and
// other weather has none. `ambient` is the light on the city, already dimmed by the weather.
const OVERCAST = {
  top: [0.72, 0.735, 0.765],
  horizon: [0.86, 0.87, 0.885],
  clouds: [[0.9, 0.915, 0.945], [0.87, 0.885, 0.915], [0.84, 0.855, 0.885]],
};
export function overcast(sun, ambient, weather) {
  const dry = weather.cloud >= 1 && weather.wet === 0 && weather.snow === 0;
  const bright = clamp(Math.max(...ambient));
  const share = dry ? clamp((sun + 4) / 10) : 0;
  const lit = (colour) => colour.map((v) => v * bright);
  return { share, glow: 0.68 * share, top: lit(OVERCAST.top), horizon: lit(OVERCAST.horizon), clouds: OVERCAST.clouds.map(lit) };
}

// --- the forecast card ---------------------------------------------------------

// Shut, the card is out of sight below the screen and only its handle shows: a
// tab of glass standing on the bottom edge with the city's name on it. Opened,
// the card slides up from under the edge, the tab riding on its top: the
// conditions line, a hairline, and the week, each day with its name, icon, high
// and low. `open` is how far up it is, 0 to 1; its size never changes.
// The card stands beside the pet's cushion where that leaves it wide enough (the
// landscape view); otherwise it runs the screen's width and, open, covers the
// pet. `pet` is where the pet's drawing ends: { right }, or null. `nameWidth` is
// how wide the city's name is drawn: the tab is cut to fit it, within limits.
export function card(width, height, pet = null, nameWidth = 0, open = 0) {
  const margin = 10, pad = 14, above = 10, line = 16, under = 10, between = 10, enough = 300;
  const rows = { names: 15, icons: 24, highs: 15, lows: 15 }, inside = 4; // `inside`: room in the pill above and below a day
  const week = inside + rows.names + rows.icons + rows.highs + rows.lows + inside;
  const h = above + line + between + week + under;
  let x = margin;
  if (pet && pet.right > 0 && width - margin - (pet.right + 8) >= enough) x = pet.right + 8;
  const w = width - margin - x;
  // Shut, its top edge is the screen's bottom edge; open, it floats just off the bottom.
  const y = height - (h + 8) * Math.min(1, Math.max(0, open));
  const tab = { w: Math.min(w - 48, Math.max(64, nameWidth > 0 ? nameWidth + 32 : 0)), h: 26 };
  const lineY = y + above, weekY = lineY + line + between, top = weekY + inside;
  return {
    x, y, w, h, pad, open,
    tab: { x: x + w / 2 - tab.w / 2, y: y - tab.h, w: tab.w, h: tab.h },
    lineY, lineH: line,
    ruleY: lineY + line + between / 2,
    weekY, weekH: week,
    // The middle of each of the week's rows.
    namesY: top + rows.names / 2,
    iconsY: top + rows.names + rows.icons / 2,
    highsY: top + rows.names + rows.icons + rows.highs / 2,
    lowsY: top + rows.names + rows.icons + rows.highs + rows.lows / 2,
  };
}

// Where a day's column is centred: seven of them spread evenly, the first and
// last half a pill inside the card's padding.
const PILL = 38;
const cardStep = (c) => (c.w - 2 * c.pad - PILL) / 6;
export const cardSlot = (c, day) => c.x + c.pad + PILL / 2 + day * cardStep(c);

// The day a touch picks: the nearest column, for a touch on the week's rows or
// just under the card, once the card is fully open. -1 for a touch anywhere
// else, on a day the forecast lacks, or while the card is shut or moving.
export function cardDayAt(c, x, y, days) {
  if (!(c.open >= 1)) return -1;
  if (!(x >= c.x && x <= c.x + c.w) || !(y >= c.weekY - 3 && y <= c.y + c.h + 8)) return -1;
  const day = Math.min(6, Math.max(0, Math.round((x - cardSlot(c, 0)) / cardStep(c))));
  return day < days ? day : -1;
}

// Whether a touch asks the card to open or shut: on the tab, with some slack
// round it, or, once any of the card shows, on the conditions line.
export function cardTabAt(c, x, y) {
  const slack = 10;
  if (x >= c.tab.x - slack && x <= c.tab.x + c.tab.w + slack && y >= c.tab.y - slack && y <= c.y) return true;
  return c.open > 0 && x >= c.x && x <= c.x + c.w && y >= c.y && y < c.weekY - 3;
}

// How far open the week is, `since` seconds after it set off from `from` toward
// open (1) or shut (0): it starts and ends gently.
export const DRAWER_SECONDS = 0.35;
export function drawer(from, opening, since) {
  const to = opening ? 1 : 0;
  if (Number.isNaN(since)) return to;
  const t = Math.min(1, Math.max(0, since / DRAWER_SECONDS));
  return from + (to - from) * (t * t * (3 - 2 * t));
}

// An open week shuts by itself this long after the last touch on the card.
export const drawerTimedOut = (sinceTouch) => sinceTouch >= FORECAST_HOLD;

// --- the ticker ---------------------------------------------------------------

// A line too long for its box scrolls round and round, with a gap after it; a
// line that fits stays put. Returns how far the line has moved left, in pixels:
// draw it that far left of the box's edge, and again one length and a gap later.
export function marquee(seconds, textWidth, boxWidth, gap = 40, speed = 24) {
  if (textWidth <= boxWidth || !Number.isFinite(seconds)) return 0;
  const loop = textWidth + gap;
  return (((seconds * speed) % loop) + loop) % loop;
}

// --- the billboards ---------------------------------------------------------

// A billboard is a small lit panel: on the iPod about 24 by 15 pixels, so it
// shows a number, never a sentence. The temperature panel is coloured by how
// warm it feels: deep blue at freezing and below, through teal and amber, to red by 35.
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

// What a panel says. The temperature is what it feels like, in whole degrees; unread counts stop at 9+,
// and a count of nothing shows nothing (the billboard stays as the owner drew it).
export function panelText(shows, data) {
  if (shows === "temperature") return data.feelsLike === null || data.feelsLike === undefined ? "" : `${Math.round(data.feelsLike)}°`;
  if (shows === "unread") return !data.unread ? "" : data.unread > 9 ? "9+" : String(data.unread);
  return "";
}
