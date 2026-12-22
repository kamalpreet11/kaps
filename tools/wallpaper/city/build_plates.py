"""Build one view of the city wallpaper from the owner's picture.

The owner's day picture is the art. Edited versions of it ("plates") give the
rest: the same picture with everything that moves taken out, with the sky
painted flat magenta, and at night. Each plate is lined up with the master
first. The layers that come out are the ones the iPod mixes (see mix.py).

Run by Blender, without its window:

    Blender -b --factory-startup --python tools/wallpaper/city/build_plates.py -- --name portrait

Options after the `--`:
    --name NAME      the view: portrait or landscape (default portrait)
    --art DIR        where the plates are (default ../kaps-local/wallpaper-city). The owner's four
                     pictures are read from the repository's assets/NAME-{day,golden-hour,blue-hour,night}.jpeg,
                     or failing that from DIR/reference/v2/NAME-{day,golden,blue,night}.jpg; the plates are
                     plates/NAME-{empty,skykey,empty-night,night-strings-off,frontkey,roadkey}.jpg
    --out DIR        where to write (default build/wallpaper/city/NAME)
    --size WxH       the size of each layer (default: 320x480 portrait, 480x320 landscape)
    --device DIR     also write what the iPod draws from into DIR/NAME (the app keeps them in app/wallpapers/city)
    --demo           use made-up pictures, for tests
    --selftest       check the line-up step and exit
"""
import argparse
import json
import os
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)

import mix  # noqa: E402
import register  # noqa: E402
from pictures import read_picture, write_png  # noqa: E402

TIMES = ("day", "golden", "blue", "night")
NIGHT_SHARE = {"day": 0.0, "golden": 0.0, "blue": 0.55, "night": 1.0}


def arguments():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser(prog="build_plates.py")
    parser.add_argument("--name", default="portrait", choices=("portrait", "landscape"))
    parser.add_argument("--art", default=os.path.normpath(os.path.join(ROOT, "..", "kaps-local", "wallpaper-city")))
    parser.add_argument("--out")
    parser.add_argument("--size")
    parser.add_argument("--device")
    parser.add_argument("--demo", action="store_true")
    parser.add_argument("--selftest", action="store_true")
    return parser.parse_args(argv)


def magenta(picture):
    """How magenta each pixel is, 0 to 1: the plate's flat sky."""
    red, green, blue = picture[..., 0], picture[..., 1], picture[..., 2]
    return np.clip((np.minimum(red, blue) - green - 0.15) / 0.45, 0.0, 1.0)


def tint_between(dark, light, cover):
    """The per-channel multiply that turns `light` into `dark`, judged where no lamp is lit."""
    where = cover > 0.9
    ratio = dark[where] / np.maximum(light[where], 0.06)
    return np.clip(np.median(ratio, axis=0), 0.02, 1.2)


def sky_colours(picture, cover):
    """The sky's colour at the top of a picture and just above its skyline."""
    height = picture.shape[0]
    clear = cover < 0.05
    top = picture[: max(2, height // 25)][clear[: max(2, height // 25)]]
    rows = np.where(clear.mean(axis=1) > 0.2)[0]
    low = rows.max() if len(rows) else height // 3
    band = slice(max(0, low - height // 20), low + 1)
    horizon = picture[band][clear[band]]
    fallback = picture[:2].reshape(-1, 3)
    return (np.median(top if len(top) else fallback, axis=0).tolist(),
            np.median(horizon if len(horizon) else fallback, axis=0).tolist())


def grow(mask, steps=1):
    """A mask widened by `steps` pixels in every direction."""
    for _ in range(steps):
        wide = mask.copy()
        wide[1:] |= mask[:-1]
        wide[:-1] |= mask[1:]
        wide[:, 1:] |= mask[:, :-1]
        wide[:, :-1] |= mask[:, 1:]
        mask = wide
    return mask


def pieces(mask):
    """The separate blobs of a mask: a label picture, and each blob's (label, area, x0, y0, x1, y1)."""
    labels = np.where(mask, np.arange(1, mask.size + 1).reshape(mask.shape), 0)
    while True:
        spread = labels.copy()
        spread[1:] = np.maximum(spread[1:], labels[:-1])
        spread[:-1] = np.maximum(spread[:-1], labels[1:])
        spread[:, 1:] = np.maximum(spread[:, 1:], labels[:, :-1])
        spread[:, :-1] = np.maximum(spread[:, :-1], labels[:, 1:])
        spread = np.where(mask, spread, 0)
        if np.array_equal(spread, labels):
            break
        labels = spread
    found = []
    for label in np.unique(labels[labels > 0]):
        ys, xs = np.where(labels == label)
        found.append((int(label), int(len(xs)), int(xs.min()), int(ys.min()), int(xs.max()) + 1, int(ys.max()) + 1))
    return labels, sorted(found, key=lambda piece: -piece[1])


def movers(master, empty, cover, step=4):
    """Everything the emptied plate lost: the train, cars, people and the cat, cut from the master.

    Returns the cut-out (RGBA at the master's size) and each piece's box, biggest first.
    """
    width, height = master.shape[1] // step, master.shape[0] // step
    was, now = mix.resize(master, width, height), mix.resize(empty, width, height)
    # An edit drifts in colour everywhere, slowly; a mover is a sharp local change. Take the drift out first.
    drift = mix.blur(was, 14) / np.maximum(mix.blur(now, 14), 0.05)
    change = mix.blur(np.abs(was - np.clip(now * drift, 0.0, 1.0)), 1.0).max(axis=2)
    solid = (change > 0.13) & (mix.resize(cover[..., None], width, height)[..., 0] > 0.5)
    solid = grow(solid, 2)
    labels, found = pieces(solid)
    keep = np.zeros_like(solid)
    boxes = []
    for label, area, x0, y0, x1, y1 in found:
        if area < 30:  # specks: ink lines a hair out of place
            continue
        keep |= labels == label
        boxes.append({"area": area * step * step, "box": [x0 * step, y0 * step, x1 * step, y1 * step]})
    alpha = mix.blur(mix.resize(keep.astype(float)[..., None], master.shape[1], master.shape[0]), 2.0)
    alpha = np.clip(alpha * 1.6 - 0.3, 0.0, 1.0)
    return np.concatenate([master, alpha], axis=2), boxes


def train_solid(alpha, box, vanish, front, rays=16):
    """The train as a solid: its front face pushed back toward the vanishing point.

    The picture looks down the line, so every point of the train lies on a line from the vanishing point to
    the front face, some way back. Returns, for evenly spread lines across the front face, where each enters
    and leaves the face ([enter x, enter y, leave x, leave y]), and how deep the tail is in front-face depths.
    """
    vanish = np.array(vanish, dtype=float)
    face = np.array(front, dtype=float)
    turns = np.arctan2(face[:, 1] - vanish[1], face[:, 0] - vanish[0])
    low, high = turns.min(), turns.max()

    def crossings(turn):
        way = np.array([np.cos(turn), np.sin(turn)])
        found = []
        for a, b in zip(face, np.roll(face, -1, axis=0)):
            edge = b - a
            cross = way[0] * edge[1] - way[1] * edge[0]
            if abs(cross) < 1e-9:
                continue
            along_ray = ((a[0] - vanish[0]) * edge[1] - (a[1] - vanish[1]) * edge[0]) / cross
            along_edge = ((a[0] - vanish[0]) * way[1] - (a[1] - vanish[1]) * way[0]) / cross
            if -1e-6 <= along_edge <= 1 + 1e-6 and along_ray > 0:
                found.append(along_ray)
        return (min(found), max(found)) if found else None

    lines, enters, spread = [], [], []
    for i in range(rays + 1):
        turn = low + (high - low) * min(max(i / rays, 0.002), 0.998)
        hit = crossings(turn)
        if hit is None:
            continue
        way = np.array([np.cos(turn), np.sin(turn)])
        lines.append([float(v) for v in np.concatenate([vanish + way * hit[0], vanish + way * hit[1]])])
        enters.append(hit[0])
        spread.append(turn)
    # How deep the tail is: the farthest back any of the train's own pixels sits on its line.
    x0, y0, x1, y1 = box
    ys, xs = np.where(alpha[y0:y1, x0:x1] > 0.5)
    dx, dy = xs + x0 - vanish[0], ys + y0 - vanish[1]
    turn, reach = np.arctan2(dy, dx), np.hypot(dx, dy)
    inside = (turn >= spread[0]) & (turn <= spread[-1])
    depth = np.interp(turn[inside], spread, enters) / np.maximum(reach[inside], 1.0)
    far = float(np.percentile(depth[depth > 1.0], 99.5)) * 1.03 if (depth > 1.0).any() else 2.0
    return lines, far


def sky_art(moon_folder):
    """The sun, its glow and the moon's phases, as small pictures for one sheet.

    The sun is a flat warm disc with a soft ink edge, as the pictures' own shapes have, never a glare.
    The moon is the owner's photographs: the lit part of each, with the dark part left see-through.
    """
    side = 64
    rows, cols = np.mgrid[0:side, 0:side]
    reach = np.hypot(rows - (side - 1) / 2, cols - (side - 1) / 2) / (side / 2)  # 0 at the centre, 1 at the edge
    disc = 0.60  # the disc fills this much of its picture; the rest is its halo
    inside = np.clip((disc - reach) * side / 2, 0.0, 1.0)
    warm = np.array([1.0, 0.95, 0.72]) + (np.array([1.0, 0.86, 0.46]) - np.array([1.0, 0.95, 0.72])) * np.clip(reach / disc, 0, 1)[..., None] ** 2
    ink = np.clip(1.0 - np.abs(reach - disc + 0.035) / 0.035, 0.0, 1.0)[..., None] * 0.55
    colour = warm * (1 - ink) + np.array([0.80, 0.46, 0.16]) * ink
    halo = np.clip((1.0 - reach) / (1.0 - disc), 0.0, 1.0) ** 2 * 0.38
    sun = np.concatenate([np.where(inside[..., None] > 0, colour, np.array([1.0, 0.90, 0.60])), np.maximum(inside, halo * (1 - inside))[..., None]], axis=2)
    glow = np.concatenate([np.ones((side, side, 3)), (np.clip(1.0 - reach, 0.0, 1.0) ** 2)[..., None]], axis=2)
    art = [("sun", sun), ("glow", glow)]
    names = ("new.jpg", "waxing-crescent.jpg", "first-quarter.jpg", "waxing-gibbous.jpg", "full.webp", "waning-gibbous.webp", "last-quarter.webp", "waning-crescent.webp")
    full = os.path.join(moon_folder, "full.webp")
    if os.path.exists(full):
        bright = np.where(read_picture(full).max(axis=2) > 0.12)
        y0, y1, x0, x1 = bright[0].min(), bright[0].max() + 1, bright[1].min(), bright[1].max() + 1
        small = 48
        r, c = np.mgrid[0:small, 0:small]
        round_edge = np.clip(small / 2 - 0.5 - np.hypot(r - (small - 1) / 2, c - (small - 1) / 2), 0.0, 1.0)
        for i, name in enumerate(names):
            path = os.path.join(moon_folder, name)
            if not os.path.exists(path):
                continue
            photo = mix.resize(read_picture(path)[y0:y1, x0:x1], small, small)
            lit = np.clip((photo.max(axis=2) - 0.05) / 0.16, 0.0, 1.0)
            art.append(("moon%d" % i, np.concatenate([np.clip(photo * 1.3, 0, 1), (lit * round_edge)[..., None]], axis=2)))
    return art


PETS = ("cat", "beagle")
PET_POSES = ("sleep", "sit", "stretch", "walk-a", "walk-b", "back-a", "back-b")


def fill_holes(mask):
    """A mask with its inside gaps closed: whatever of the background can't be reached from the edge."""
    labels, found = pieces(~mask)
    outside = np.zeros_like(mask)
    for label, _, x0, y0, x1, y1 in found:
        if x0 <= 0 or y0 <= 0 or x1 >= mask.shape[1] or y1 >= mask.shape[0]:
            outside |= labels == label
    return ~outside


def cat_pose(plate, empty, front, cushion=None, step=4):
    """The pet in one pose plate: the biggest thing on the balcony that the emptied picture lacks.

    `cushion` is the box the pet sleeps in. A pet that has walked off leaves a dent
    there, which is not part of the pet: inside that box only a strong change counts.
    Returns its cut-out (RGBA, cropped) and its box in the master's pixels.
    """
    width, height = plate.shape[1] // step, plate.shape[0] // step
    was, now = mix.resize(plate, width, height), mix.resize(empty, width, height)
    drift = mix.blur(was, 14) / np.maximum(mix.blur(now, 14), 0.05)
    change = mix.blur(np.abs(was - np.clip(now * drift, 0.0, 1.0)), 1.0).max(axis=2)
    near = grow(mix.resize(front[..., None], width, height)[..., 0] > 0.5, 3)
    needed = np.full(change.shape, 0.13)
    if cushion:
        needed[cushion[1] // step:cushion[3] // step, cushion[0] // step:cushion[2] // step] = 0.30
    labels, found = pieces(grow((change > needed) & near, 1))
    if not found:
        raise ValueError("no pet found in a pose plate")
    label, _, x0, y0, x1, y1 = found[0]
    body = labels == label
    body = ~grow(~grow(body, 2), 2)  # close thin slits, where a railing bar's colour matched the pet's
    body = fill_holes(body)
    alpha = mix.blur(mix.resize(body.astype(float)[..., None], plate.shape[1], plate.shape[0]), 2.0)
    alpha = np.clip(alpha * 1.6 - 0.3, 0.0, 1.0)
    box = [max(0, x0 * step - 6), max(0, y0 * step - 6), min(plate.shape[1], x1 * step + 6), min(plate.shape[0], y1 * step + 6)]
    cut = np.concatenate([plate, alpha], axis=2)[box[1]:box[3], box[0]:box[2]]
    return cut, box


def clouds_from(master, cover):
    """The owner's own clouds, lifted off the sky: white where a cloud is, clear where the sky is blue."""
    sky = 1.0 - cover
    spread = master.max(axis=2) - master.min(axis=2)
    alpha = np.clip(1.0 - spread / 0.30, 0.0, 1.0) * np.clip((master.min(axis=2) - 0.55) / 0.25, 0.0, 1.0) * sky
    # Pale far towers can pass for cloud: keep only what is clear of each column's roofline.
    solid = cover > 0.5
    roofline = np.where(solid.any(axis=0), solid.argmax(axis=0), master.shape[0])
    rows = np.arange(master.shape[0])[:, None]
    alpha = alpha * np.clip((roofline[None, :] - master.shape[0] * 0.012 - rows) / (master.shape[0] * 0.01), 0.0, 1.0)
    white = np.maximum(master, 0.86)
    return np.concatenate([white, alpha[..., None]], axis=2)


def cloud_sheets(pictures, width=1024):
    """Painted clouds on flat blue, as one sheet of white shapes with see-through sky, and each cloud's box."""
    rows, boxes, top = [], [], 0
    for picture in pictures:
        picture = mix.resize(picture, width, int(round(picture.shape[0] * width / picture.shape[1])))
        spread = picture.max(axis=2) - picture.min(axis=2)
        alpha = np.clip((0.40 - spread) / 0.22, 0.0, 1.0)
        small = mix.resize(alpha[..., None], width // 4, picture.shape[0] // 4)[..., 0] > 0.25
        for _, area, x0, y0, x1, y1 in pieces(grow(small, 1))[1]:
            edge = x0 <= 0 or y0 <= 0 or x1 >= small.shape[1] or y1 >= small.shape[0]
            if area >= 60 and not edge:  # a whole cloud, not a scrap or one cut by the picture's edge
                boxes.append([x0 * 4, top + y0 * 4, x1 * 4, top + y1 * 4])
        rows.append(np.concatenate([np.maximum(picture, 0.80), alpha[..., None]], axis=2))
        top += picture.shape[0]
    return np.concatenate(rows, axis=0), boxes


def scatter(i, n):
    """A repeatable number from 0 to 1 for thing `i`: the same rule as the scene's rules use."""
    x = np.sin(i * 127.1 + n * 311.7) * 43758.5453
    return float(x - np.floor(x))


def pack(sprites, side=512, gap=2):
    """Small pictures packed onto one square sheet, tallest first, in rows. Returns the sheet and each one's [x, y, w, h]."""
    sheet = np.zeros((side, side, 4))
    places = {}
    x = y = row = 0
    for key, art in sorted(sprites, key=lambda item: -item[1].shape[0]):
        h, w = art.shape[:2]
        if x + w > side:
            x, y, row = 0, y + row + gap, 0
        if y + h > side or w > side:
            raise ValueError("the sprites don't fit on a %d sheet" % side)
        sheet[y:y + h, x:x + w] = art
        places[key] = [x, y, w, h]
        x, row = x + w + gap, max(row, h)
    return sheet, places


def device_copy(folder, size, full, layers, manifest, cut, boxes, front, pet_art, clouds):
    """What the iPod draws from: layers at the screen's size, sprite sheets at twice it, and where everything goes."""
    to_screen = size[0] / full[0]
    sprite_scale = 2 * to_screen

    def shrink(art):
        return mix.resize(art, max(1, int(round(art.shape[1] * sprite_scale))), max(1, int(round(art.shape[0] * sprite_scale))))

    def on_screen(box):
        return [round(v * to_screen, 2) for v in box]

    scene = {"size": size, "skyline": manifest["skyline"], "vanish": on_screen(manifest["vanish"]), "times": manifest["times"]}
    for name in ("colour", "lights", "rain", "snow"):
        if name in layers:
            write_png(os.path.join(folder, name + ".png"), layers[name])
    for name in ("front", "road"):  # masks: white, see-through where the city shows
        write_png(os.path.join(folder, name + ".png"), np.concatenate([np.ones(layers[name].shape + (3,)), layers[name][..., None]], axis=2))
    # The string lights only fill part of the screen: keep the part that holds them.
    lit = np.where(layers["strings"].max(axis=2) > 0.15)
    if len(lit[0]):
        y0, y1, x0, x1 = int(lit[0].min()), int(lit[0].max()) + 1, int(lit[1].min()), int(lit[1].max()) + 1
        write_png(os.path.join(folder, "strings.png"), layers["strings"][y0:y1, x0:x1])
        scene["strings"] = {"box": [x0, y0, x1, y1]}
    solid = np.where(layers["front"] > 0.02)
    scene["front_box"] = [int(solid[1].min()), int(solid[0].min()), int(solid[1].max()) + 1, int(solid[0].max()) + 1]

    # The movers, sorted as the scene's rules need them: the train, cars that drive the avenue, and what stands still.
    vx, vy = manifest["vanish"]
    train = boxes[0]["box"]
    tfx, tfy = train[2] - 40, train[3]
    # The train grows as it passes the balcony, so it is kept sharper than the rest.
    train_art = cut[train[1]:train[3], train[0]:train[2]]
    train_art = mix.resize(train_art, int(round(train_art.shape[1] * to_screen * 3)), int(round(train_art.shape[0] * to_screen * 3)))
    sprites, cars, still = [("train", train_art)], [], []
    for i, mover in enumerate(boxes[1:], start=1):
        x0, y0, x1, y1 = mover["box"]
        cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
        if front[min(front.shape[0] - 1, int(cy)), min(front.shape[1] - 1, int(cx))] > 0.5:
            continue  # on the balcony: that is the pet, which has its own sheet
        sprites.append(("m%d" % i, shrink(cut[y0:y1, x0:x1])))
        left_of_track = (tfx - vx) * (cy - vy) - (tfy - vy) * (cx - vx) > 0
        entry = {"key": "m%d" % i, "id": i, "box": on_screen(mover["box"])}
        if mover["area"] >= 1500 and left_of_track and cy > vy + 60:
            entry["lane"] = (cx - vx) / (cy - vy)
            cars.append(entry)
        else:
            still.append(entry)
    middle = sorted(car["lane"] for car in cars)[len(cars) // 2] if cars else 0
    for car in cars:
        car["direction"] = 1 if car.pop("lane") > middle else -1  # lanes by the railway run away from the balcony
        car["head"] = round(scatter(car["id"], 5) * 40, 2)
        car["twin"] = round(car["head"] + 31 + scatter(car["id"], 6) * 9, 2)  # each car drives the loop twice, half a loop apart
    sheet, places = pack(sprites)
    write_png(os.path.join(folder, "movers.png"), sheet)
    scene["train"] = {"rect": places["train"], "box": on_screen(train), "far": round(manifest["train"]["far"], 4),
                      "lines": [on_screen(line) for line in manifest["train"]["lines"]]}
    # The sun, its glow and the moon's phases have a small sheet of their own.
    sky, sky_places = pack(sky_art(os.environ.get("KAPS_CITY_MOON") or os.path.normpath(os.path.join(ROOT, "..", "kaps-local", "wallpaper-city", "reference", "moon"))), side=256)
    write_png(os.path.join(folder, "sky.png"), sky)
    scene["sky"] = {"sun": sky_places["sun"], "glow": sky_places["glow"], "moons": [sky_places[key] for key in sorted(sky_places) if key.startswith("moon")]}
    scene["cars"] = [dict(car, rect=places[car["key"]]) for car in cars]
    scene["still"] = [dict(mover, rect=places[mover["key"]]) for mover in still]
    for entry in scene["cars"] + scene["still"]:
        del entry["key"]

    # Each pet has its own sheet of poses; only the chosen pet's is loaded.
    scene["pets"] = {}
    for pet, poses in pet_art.items():
        if not poses:
            continue
        sheet, places = pack([(pose, shrink(art)) for pose, (art, box) in poses.items()])
        write_png(os.path.join(folder, pet + ".png"), sheet)
        scene["pets"][pet] = {pose: {"rect": places[pose], "box": on_screen(box)} for pose, (art, box) in poses.items()}

    # The clouds' sheet at half size, and each cloud's place on it.
    half = mix.resize(clouds, 512, min(512, int(round(clouds.shape[0] * 512 / clouds.shape[1]))))
    sheet = np.zeros((512, 512, 4))
    sheet[:half.shape[0]] = half
    write_png(os.path.join(folder, "clouds.png"), sheet)
    shrunk = 512 / clouds.shape[1]
    scene["clouds"] = [[round(x0 * shrunk), round(y0 * shrunk), round((x1 - x0) * shrunk), round((y1 - y0) * shrunk)] for x0, y0, x1, y1 in manifest["clouds"]]
    scene["billboards"] = [{"shows": board["shows"], "quad": [on_screen(corner) for corner in board["quad"]]} for board in manifest["billboards"]]
    with open(os.path.join(folder, "scene.json"), "w") as file:
        json.dump(scene, file, indent=1)


def demo_art():
    """Made-up pictures with the faults real plates have: each one shifted and stretched its own way."""
    master = register.demo_master()
    height = master.shape[0]
    sky = np.all(np.abs(master - np.array((0.45, 0.65, 0.9))) < 0.01, axis=2)
    keyed = master.copy()
    keyed[sky] = (1.0, 0.0, 1.0)
    night = master * (0.25, 0.25, 0.4)
    night[int(height * 0.6):int(height * 0.6) + 8, 40:60] = (1.0, 0.85, 0.5)
    times = {"day": master, "golden": master * (1.0, 0.8, 0.6), "blue": master * (0.5, 0.5, 0.8), "night": master * (0.25, 0.25, 0.4)}
    strings_off = night.copy()
    night[int(height * 0.8):int(height * 0.8) + 4, 20:24] = (1.0, 0.9, 0.6)
    front = master.copy()
    front[:, master.shape[1] // 3:] = (1.0, 0.0, 1.0)
    moved = master.copy()
    moved[int(height * 0.5):int(height * 0.5) + 30, 200:260] = (0.85, 0.86, 0.88)
    times["day"] = moved
    plates = {"empty": register.knock(master, (2.0, 1.5), (1.004, 0.997)),
              "skykey": register.knock(keyed, (-1.5, 2.0), (0.996, 1.003)),
              "empty-night": register.knock(night, (1.0, -2.0), (1.003, 1.004)),
              "night-strings-off": register.knock(strings_off, (1.0, -2.0), (1.003, 1.004)),
              "frontkey": register.knock(front, (0.5, 1.0), (1.002, 0.998)),
              "roadkey": register.knock(keyed, (0.5, -1.0), (0.998, 1.002))}
    return times, plates


def main():
    args = arguments()
    if args.selftest:
        register.selftest()
        return
    with open(os.path.join(HERE, "look.json")) as file:
        look = json.load(file)
    size = [int(n) for n in args.size.lower().split("x")] if args.size else ([320, 480] if args.name == "portrait" else [480, 320])
    out = args.out or os.path.join(ROOT, "build", "wallpaper", "city", args.name)
    os.makedirs(out, exist_ok=True)

    if args.demo:
        times, plates = demo_art()
    else:
        def owners(time):
            named = {"golden": "golden-hour", "blue": "blue-hour"}.get(time, time)
            full = os.path.join(ROOT, "assets", "%s-%s.jpeg" % (args.name, named))
            return full if os.path.exists(full) else os.path.join(args.art, "reference", "v2", "%s-%s.jpg" % (args.name, time))
        times = {t: read_picture(owners(t)) for t in TIMES}
        plates = {p: read_picture(os.path.join(args.art, "plates", "%s-%s.jpg" % (args.name, p))) for p in ("empty", "skykey", "empty-night", "night-strings-off", "frontkey", "roadkey")}
    master = times["day"]
    full = (master.shape[1], master.shape[0])
    assert abs(full[0] / full[1] - size[0] / size[1]) < 0.01, "the master and the screen differ in shape: something would be cropped"

    # Weather plates and the cat's poses are extra: a view works without them.
    for extra in ("empty-rain", "empty-snow") + tuple("%s-%s" % (pet, pose) for pet in PETS for pose in PET_POSES):
        path = os.path.join(args.art, "plates", "%s-%s.jpg" % (args.name, extra))
        if not args.demo and os.path.exists(path):
            plates[extra] = read_picture(path)

    place = look["views"]["demo" if args.demo else args.name]
    manifest = {"vanish": [place["vanish"][0] * full[0], place["vanish"][1] * full[1]], "skyline": place["skyline"], "view": args.name, "size": size, "master": list(full), "plates": {}, "layers": {}, "previews": {}, "times": {}, "sheet": None}
    lined = {}
    for name, plate in plates.items():
        lined[name], manifest["plates"][name] = register.register(master, plate)
        print("city plates: %-12s %s" % (name, manifest["plates"][name]))

    # The city is the emptied picture; the sky is cut out wherever the keyed plate is magenta.
    cover = 1.0 - magenta(lined["skykey"])
    empty = lined["empty"]
    # The night plate is the same drawing relit, so the iPod can add it over a dimmed day picture.
    # With the balcony string lights switched off it is the city's lights; what the strings add is their own layer.
    lights = lined["night-strings-off"] * cover[..., None]
    strings = np.clip(lined["empty-night"] - lined["night-strings-off"] - 0.10, 0.0, 1.0) * cover[..., None]
    front = 1.0 - magenta(lined["frontkey"])
    # Stray patches the key left behind are not foreground: keep the one big piece.
    small = mix.resize(front[..., None], full[0] // 4, full[1] // 4)[..., 0] > 0.5
    labels, found = pieces(small)
    front = front * mix.resize((labels == found[0][0]).astype(float)[..., None], full[0], full[1])[..., 0]
    keyed = lined["roadkey"]  # lane markings stay pale pink on the plate, so the road is keyed more loosely
    road = np.clip((np.minimum(keyed[..., 0], keyed[..., 2]) - keyed[..., 1] - 0.08) / 0.2, 0.0, 1.0)  # where cars may show: they pass behind whatever stands over the road
    cut, boxes = movers(master, empty, cover)
    manifest["movers"] = boxes
    # The train is the biggest mover. Its front face is marked per view; a made-up picture gets a plain one.
    tx0, ty0, tx1, ty1 = boxes[0]["box"]
    face = [[x * full[0], y * full[1]] for x, y in place["train_front"]] if "train_front" in place else \
        [[tx0 + (tx1 - tx0) * 0.7, ty0 + (ty1 - ty0) * 0.7], [tx1, ty0 + (ty1 - ty0) * 0.7], [tx1, ty1], [tx0 + (tx1 - tx0) * 0.7, ty1]]
    lines, far = train_solid(cut[..., 3], boxes[0]["box"], manifest["vanish"], face)
    manifest["train"] = {"lines": lines, "far": far}
    # The scene's rules drop a leaving train at -1.6 front-depths (TRAIN_GONE): by then its tail must be off the picture.
    if "train_front" in place:
        for fx, fy, _, _ in lines:
            tx = manifest["vanish"][0] + (fx - manifest["vanish"][0]) / (far - 1.6)
            ty = manifest["vanish"][1] + (fy - manifest["vanish"][1]) / (far - 1.6)
            assert far > 1.6 and (tx > full[0] or ty > full[1] or tx < 0), "the train's tail would still be in view when it is dropped"
    sheets = [] if args.demo else [os.path.join(args.art, "plates", name) for name in ("cloud-sheet-3.jpg",)]
    sheets = [read_picture(path) for path in sheets if os.path.exists(path)]
    if sheets:
        clouds, manifest["clouds"] = cloud_sheets(sheets)
    else:  # no painted clouds yet: lift what the master's own sky has
        clouds = clouds_from(master, cover)
        manifest["clouds"] = [[0, 0, clouds.shape[1], clouds.shape[0]]]
    width, height = size
    layers = {
        "colour": np.concatenate([mix.resize(empty, width, height), mix.resize(cover[..., None], width, height)], axis=2),
        "lights": mix.resize(lights, width, height),
        "strings": mix.resize(strings, width, height),
        "front": mix.resize(front[..., None], width, height)[..., 0],
        "road": mix.resize(road[..., None], width, height)[..., 0],
        "sky": np.ones((height, width)),       # sun and shade layers come from the Blender scene, later
        "distance": np.zeros((height, width)),  # as does distance, for haze and fog
    }
    for extra, name in (("empty-rain", "rain"), ("empty-snow", "snow")):
        if extra in lined:  # the same drawing, wet or under snow, to blend over the day picture
            layers[name] = mix.resize(lined[extra] * cover[..., None], width, height)
    layers = {name: mix.round8(layer) for name, layer in layers.items()}
    for name, layer in layers.items():
        manifest["layers"][name] = name + ".png"
        if name in ("front", "road"):  # a mask: white, see-through where the city shows
            layer = np.concatenate([np.ones(layer.shape + (3,)), layer[..., None]], axis=2)
        write_png(os.path.join(out, name + ".png"), layer)

    # The pets' poses. The cat asleep is the owner's own drawing (a mover on the balcony); the rest come from pose plates.
    manifest["pets"] = {pet: {} for pet in PETS}
    pet_art = {pet: {} for pet in PETS}
    on_balcony = [b for b in boxes if front[min(front.shape[0] - 1, (b["box"][1] + b["box"][3]) // 2), min(front.shape[1] - 1, (b["box"][0] + b["box"][2]) // 2)] > 0.5]
    if on_balcony:
        x0, y0, x1, y1 = on_balcony[0]["box"]
        write_png(os.path.join(out, "cat-sleep.png"), cut[y0:y1, x0:x1])
        manifest["pets"]["cat"]["sleep"] = {"file": "cat-sleep.png", "box": [x0, y0, x1, y1]}
        pet_art["cat"]["sleep"] = (cut[y0:y1, x0:x1], [x0, y0, x1, y1])
    for pet in PETS:
        for pose in PET_POSES:
            name = "%s-%s" % (pet, pose)
            if name in lined:
                walking = pose.startswith(("walk", "back"))
                art, box = cat_pose(lined[name], empty, front, cushion=manifest["pets"]["cat"].get("sleep", {}).get("box") if walking else None)
                write_png(os.path.join(out, name + ".png"), art)
                manifest["pets"][pet][pose] = {"file": name + ".png", "box": box}
                pet_art[pet][pose] = (art, box)
    manifest["pets"] = {pet: poses for pet, poses in manifest["pets"].items() if poses}
    manifest["billboards"] = [{"shows": board["shows"], "quad": [[x * full[0], y * full[1]] for x, y in board["quad"]]}
                              for board in place.get("billboards", [])]

    # Pieces the preview and the iPod place themselves, kept at the master's size so they stay sharp when they grow.
    write_png(os.path.join(out, "movers.png"), cut)
    write_png(os.path.join(out, "clouds.png"), clouds)
    manifest["pieces"] = {"movers": "movers.png", "clouds": "clouds.png"}

    # Each time of day's tint and sky colours are read off the owner's own pictures.
    previews = {}
    for name in TIMES:
        reference = mix.resize(times[name], full[0], full[1])
        top, horizon = sky_colours(reference, cover)
        # How much of the night plate shows: the day picture is dimmed by the same amount.
        night = NIGHT_SHARE[name]
        tint = np.ones(3) if name == "day" else tint_between(reference, master, cover)
        time = {"ambient": (tint * (1 - night)).tolist(), "sun": [0, 0, 0], "lights": night, "haze": [0, 0, 0], "haze_amount": 0.0,
                "sky_top": top, "sky_horizon": horizon}
        manifest["times"][name] = time
        previews[name] = mix.mix(layers, time)
        manifest["previews"][name] = "preview-%s.png" % name
        write_png(os.path.join(out, manifest["previews"][name]), previews[name])

    if not args.demo:
        top = [mix.resize(times[name], width, height) for name in TIMES]
        write_png(os.path.join(out, "sheet.png"),
                  np.concatenate([np.concatenate(top, axis=1), np.concatenate([previews[name] for name in TIMES], axis=1)], axis=0))
        manifest["sheet"] = "sheet.png"
    with open(os.path.join(out, "manifest.json"), "w") as file:
        json.dump(manifest, file, indent=1)
    print("city plates: wrote", out)
    if args.device:
        folder = os.path.join(args.device, args.name)
        os.makedirs(folder, exist_ok=True)
        device_copy(folder, size, full, layers, manifest, cut, boxes, front, pet_art, clouds)
        print("city plates: wrote the iPod's copy to", folder)

main()
