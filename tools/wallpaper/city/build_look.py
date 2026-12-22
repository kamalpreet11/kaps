"""Build the city wallpaper's look test: one city block, its layers and lit previews.

Run by Blender, without its window:

    Blender -b --factory-startup --python tools/wallpaper/city/build_look.py -- --out build/wallpaper/city/look

Options after the `--`:
    --out DIR        where to write (default build/wallpaper/city/look)
    --size WxH       the size of each layer in pixels (default 640x960)
    --seed N         the scene's seed (default 1)
    --quick          few samples, for tests
    --list-only      build the scene and write the manifest, render nothing
    --selftest       check the preview mix and exit
    --paint FILE     a picture inked and painted over paint-base.png; its colours replace the flat ones

The reference pictures are read from $KAPS_CITY_REFERENCE (default
../kaps-local/wallpaper-city/reference); without them no comparison sheet is written.
"""
import argparse
import json
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, HERE)

import mix  # noqa: E402
from pictures import read_picture, write_png  # noqa: E402
import scene as kit  # noqa: E402

CLAY = 0.8  # the grey every surface wears in the light passes


def arguments():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser(prog="build_look.py")
    parser.add_argument("--out", default=os.path.join(ROOT, "build", "wallpaper", "city", "look"))
    parser.add_argument("--size", default="640x960")
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--quick", action="store_true")
    parser.add_argument("--list-only", action="store_true")
    parser.add_argument("--selftest", action="store_true")
    parser.add_argument("--paint")
    return parser.parse_args(argv)


# --- the block ----------------------------------------------------------

def build_block(city):
    """One stretch of the avenue: the elevated line, its train, and the buildings on its right."""
    ground, walks, flat = city.batch("ground", "ink_none"), city.batch("sidewalks", "ink_fine"), city.batch("markings", "ink_none")
    ground.box("asphalt", (60, 200, -0.25), (260, 520, 0.5))
    cross_streets = ((46, 58), (140, 154))
    blocks = ((-6, 46), (58, 140), (154, 330))
    for y0, y1 in blocks:
        walks.box("sidewalk", (68, (y0 + y1) / 2, 0.08), (81, y1 - y0, 0.16))
        walks.box("sidewalk", (-14, (y0 + y1) / 2, 0.08), (16, y1 - y0, 0.16))
        walks.box("sidewalk", (12.2, (y0 + y1) / 2, 0.10), (1.7, y1 - y0 - 4, 0.20))
        for i in range(int((y1 - y0 - 6) / 18)):
            kit.hedge(city, "hedge.%d.%d" % (y0, i), 12.2, y0 + 12 + i * 18, y0 + 20 + i * 18)
        for x in (-1.0, 3.4, 7.6):
            for i in range(int((y1 - y0 - 8) / 9)):
                flat.box("paint_white", (x, y0 + 8 + i * 9, 0.02), (0.16, 3.2, 0.02))
    for y0, y1 in cross_streets:
        kit.crosswalk(flat, -5.5, 11.0, y0 - 4.2, y0 - 0.8, along_x=True)
        kit.crosswalk(flat, -5.5, 11.0, y1 + 0.8, y1 + 4.2, along_x=True)
        kit.crosswalk(flat, 28.2, 34.6, y0 + 0.6, y1 - 0.6, along_x=False)
        flat.box("paint_yellow", (66, (y0 + y1) / 2, 0.02), (60, 0.16, 0.02))

    kit.elevated(city, 13.0, 23.0, -10, 330, 8.0)
    kit.train(city, 15.65, 50, 8.0)

    # The right side of the avenue, nearest first.
    kit.building(city, "b.near", 31.5, 8, 58, 46, 5, "brick_dark", shops="W", awnings=("awning_red", "awning_green"),
                 escapes=(("W", 7.0), ("W", 24.0)))
    kit.building(city, "b.red", 35.5, 58, 60, 92, 5, "brick_red", shops="WS", awnings=("awning_red",),
                 escapes=(("W", 4.2), ("W", 21.0), ("S", 5.4)), arched_top=True,
                 roof_kit=("bulkhead", "ac", "ac", "chimney", "chimney", "vent", "bulkhead"))
    kit.building(city, "b.brown", 34.5, 92, 56, 116, 5, "brick_brown", shops="W", awnings=("awning_blue", "awning_green"),
                 escapes=(("W", 9.0),))
    kit.building(city, "b.shops", 35, 116, 52, 140, 2, "tan", shops="W", awnings=("awning_green", "awning_blue", "awning_red"),
                 roof_kit=("ac", "vent"), ground_h=4.8)
    kit.building(city, "b.sign", 35, 154, 54, 176, 3, "tan", shops="W", awnings=("awning_red",), roof_kit=("ac",))
    kit.billboard(city, "billboard", (42, 158, 17.5), 9, 5, (-0.55, -0.83, 0), ("billboard_a", "billboard_b", "billboard_c"))
    kit.building(city, "b.beige", 35, 176, 60, 214, 7, "beige", shops="W", escapes=(("S", 5.0),), tower=True,
                 awnings=("awning_green", "awning_red"))
    mural = city.batch("mural", "ink_none")
    for i, (paint, dx, dz, w, h) in enumerate((("billboard_b", 0, 0, 9, 7), ("billboard_c", -2, 1, 4, 3.5), ("billboard_a", 2.2, -1.4, 3.5, 3))):
        mural.box(paint, (50 + dx, 175.9 - i * 0.02, 17 + dz), (w, 0.06, h))
    kit.building(city, "b.far", 35, 214, 62, 270, 6, "brick_red", shops="W")
    # The row behind.
    kit.building(city, "b.back1", 66, 60, 96, 94, 6, "brick_brown", tower=True)
    kit.building(city, "b.back2", 64, 100, 94, 140, 8, "beige")
    kit.building(city, "b.back3", 64, 8, 100, 44, 7, "tan")
    kit.building(city, "b.back4", 64, 156, 98, 230, 9, "grey_wall")

    for i, (x, y, size) in enumerate(((12.2, 33, 1.25), (32.6, 66, 0.95), (33.0, 104, 0.95), (62.5, 96, 1.3),
                                      (62, 124, 1.2), (61, 52, 1.1), (33, 166, 0.9), (60, 146, 1.3), (12.2, 150, 1.1))):
        kit.tree(city, "tree.%d" % i, x, y, size)
    kit.street_lamp(city, "lamp.0", 28.4, 60, -2.6)
    kit.street_lamp(city, "lamp.1", 32.0, 96, -2.6)
    kit.street_lamp(city, "lamp.2", 12.2, 56.5, -3.2)
    kit.street_lamp(city, "lamp.3", 32.0, 130, -2.6)
    kit.street_lamp(city, "lamp.4", 12.2, 118, -3.2)
    kit.traffic_light(city, "signal.0", 12.0, 45.0, -5.5)
    kit.traffic_light(city, "signal.1", 28.4, 58.6, -4.0)
    for i, (x, y, heading, paint, taxi) in enumerate((
            (1.2, 66, 0, "car_taxi", True), (5.5, 70, 0, "car_white", False), (9.3, 40, 180, "car_white", False),
            (7.2, 55, 0, "car_taxi", True), (25.4, 74, 0, "car_grey", False), (42, 49.5, 90, "car_grey", False),
            (47, 54.5, 270, "car_taxi", True), (9.3, 96, 180, "car_red", False), (1.2, 104, 0, "car_blue", False),
            (-2.6, 82, 0, "car_grey", False))):
        kit.car(city, "car.%d" % i, x, y, heading, paint, taxi)
    rng = city.rng
    for i in range(14):
        kit.person(city, "person.%d" % i, rng.uniform(32.0, 34.8), rng.uniform(60, 140))
    for i, (x, y) in enumerate(((-2, 43.2), (3, 44.0), (6.5, 43.0), (30, 50), (32.5, 55), (29, 40), (30, 30), (29.5, 20),
                                (30.2, 62), (33, 60.5), (1.5, 59.5), (8, 60.5))):
        kit.person(city, "walker.%d" % i, x, y)
    bins = city.batch("bins", "ink_fine")
    for x, y in ((29.0, 59.5), (32.2, 93)):
        bins.box("bin_blue", (x, y, 0.65), (0.6, 0.6, 1.0))
    city.finish()


# --- camera, light and ink ------------------------------------------------

def add_camera(scn, look, size):
    """The balcony camera, framed on the reference crop and rendered at `size`."""
    ref = look["reference"]
    (full_w, full_h), focal, (cx, cy, cw, ch) = ref["size"], ref["focal_px"], ref["crop"]
    data = bpy.data.cameras.new("balcony")
    longest = max(cw, ch)
    data.sensor_fit, data.sensor_width = "AUTO", 36.0
    data.lens = focal / longest * 36.0
    data.shift_x = ((cx + cw / 2) - full_w / 2) / longest
    data.shift_y = (full_h / 2 - (cy + ch / 2)) / longest
    data.clip_start, data.clip_end = 1.0, 2000.0
    camera = bpy.data.objects.new("balcony", data)
    yaw, pitch = math.radians(look["camera"]["yaw_deg"]), math.radians(look["camera"]["pitch_deg"])
    forward = Vector((math.sin(yaw) * math.cos(pitch), math.cos(yaw) * math.cos(pitch), -math.sin(pitch)))
    camera.location = look["camera"]["position"]
    camera.rotation_euler = forward.to_track_quat("-Z", "Y").to_euler()
    scn.collection.objects.link(camera)
    scn.camera = camera
    scn.render.resolution_x, scn.render.resolution_y = size
    scn.render.resolution_percentage = 100


def add_sun(scn, look):
    data = bpy.data.lights.new("sun", "SUN")
    data.energy = look["light"]["sun_strength"]
    data.angle = math.radians(look["light"]["sun_angle_deg"])
    sun = bpy.data.objects.new("sun", data)
    scn.collection.objects.link(sun)
    return sun


def aim_sun(sun, to_sun):
    sun.rotation_euler = (-Vector(to_sun)).normalized().to_track_quat("-Z", "Y").to_euler()


def setup_ink(scn, city, look, height):
    """Freestyle draws the ink: a bold line for shapes, a fine one for details, thinner far away."""
    ink = look["ink"]
    scale = height / 960.0
    settings = scn.view_layers[0].freestyle_settings
    for lineset in list(settings.linesets):
        settings.linesets.remove(lineset)
    for name in ("bold", "fine"):
        lineset = settings.linesets.new(name)
        lineset.select_silhouette = lineset.select_border = lineset.select_crease = True
        lineset.select_external_contour = name == "bold"
        lineset.select_by_collection = True
        lineset.collection = city.groups["ink_" + name]
        style = bpy.data.linestyles.new(name)
        lineset.linestyle = style
        style.color = kit.linear(ink["color"])
        style.alpha = ink[name]["alpha"]
        style.thickness = ink[name]["thickness"] * scale
        style.thickness_position = "CENTER"
        thin = style.thickness_modifiers.new("far", "DISTANCE_FROM_CAMERA")
        thin.range_min, thin.range_max = ink["thin_from_m"], ink["thin_to_m"]
        thin.value_min, thin.value_max = 1.0, ink["thin_to"]
        thin.blend = "MULTIPLY"


def make_overrides(look):
    clay = bpy.data.materials.new("clay")
    clay.use_nodes = True
    clay.node_tree.nodes.clear()
    out = clay.node_tree.nodes.new("ShaderNodeOutputMaterial")
    diffuse = clay.node_tree.nodes.new("ShaderNodeBsdfDiffuse")
    diffuse.inputs["Color"].default_value = (CLAY, CLAY, CLAY, 1)
    clay.node_tree.links.new(diffuse.outputs["BSDF"], out.inputs["Surface"])

    far = bpy.data.materials.new("distance")
    far.use_nodes = True
    nodes, links = far.node_tree.nodes, far.node_tree.links
    nodes.clear()
    out = nodes.new("ShaderNodeOutputMaterial")
    emission = nodes.new("ShaderNodeEmission")
    camera = nodes.new("ShaderNodeCameraData")
    divide = nodes.new("ShaderNodeMath")
    divide.operation = "DIVIDE"
    divide.inputs[1].default_value = look["light"]["far_m"]
    links.new(camera.outputs["View Z Depth"], divide.inputs[0])
    links.new(divide.outputs["Value"], emission.inputs["Strength"])
    links.new(emission.outputs["Emission"], out.inputs["Surface"])
    return clay, far


def set_world(scn, strength):
    world = scn.world or bpy.data.worlds.new("world")
    scn.world = world
    world.use_nodes = True
    background = world.node_tree.nodes.get("Background")
    background.inputs["Color"].default_value = (1, 1, 1, 1)
    background.inputs["Strength"].default_value = strength


# --- rendering ------------------------------------------------------------

def read_exr(path):
    image = bpy.data.images.load(path)
    width, height = image.size
    pixels = np.empty(width * height * 4, dtype=np.float32)
    image.pixels.foreach_get(pixels)
    bpy.data.images.remove(image)
    return pixels.reshape(height, width, 4)[::-1].astype(np.float64)


class Renderer:
    def __init__(self, scn, city, look, out, quick):
        self.scn, self.city, self.look, self.out, self.quick = scn, city, look, out, quick
        self.sun = add_sun(scn, look)
        self.clay, self.far = make_overrides(look)
        render = scn.render
        render.engine = "CYCLES"
        scn.cycles.device = "CPU"
        scn.cycles.max_bounces = 2
        render.film_transparent = True
        render.image_settings.file_format = "OPEN_EXR"
        render.image_settings.color_mode = "RGBA"
        render.image_settings.color_depth = "32"
        render.use_file_extension = True

    def shot(self, name, *, mode="colour", override=None, world=0.0, sun=False, lamps=False, ink=False, samples=32, denoise=False):
        scn = self.scn
        self.city.set_pass(mode)
        scn.view_layers[0].material_override = override
        set_world(scn, world)
        self.sun.hide_render = not sun
        for lamp in self.city.lamps:
            lamp.hide_render = not lamps
        scn.render.use_freestyle = ink
        scn.cycles.samples = max(2, samples // 8) if self.quick else samples
        scn.cycles.use_denoising = denoise
        scn.render.filepath = os.path.join(self.out, "raw-" + name)
        bpy.ops.render.render(write_still=True)
        return read_exr(scn.render.filepath + ".exr")

    def layers(self, painted=False):
        """Render every pass and turn it into the 8-bit layers the iPod will hold."""
        look = self.look
        colour = self.shot("colour", ink=True, samples=24)
        cover = np.clip(colour[..., 3:4], 0.0, 1.0)
        rgb = mix.to_display(colour[..., :3] / np.maximum(cover, 1e-4))
        layers = {"colour": np.concatenate([rgb, cover], axis=2)}
        distance = self.shot("distance", override=self.far, samples=8)
        layers["distance"] = np.clip(distance[..., 0] / np.maximum(distance[..., 3], 1e-4), 0.0, 1.0)
        sky = self.shot("sky", override=self.clay, world=1.0, samples=96, denoise=True)
        print("city look: sky pass p50 %.3f p99 %.3f max %.3f" % tuple(np.percentile(sky[..., 0], (50, 99, 100))))
        # Shade never goes fully dark in the drawings, and a painted picture brings its own soft shading.
        floor = look["light"]["painted_sky_floor" if painted else "sky_floor"]
        layers["sky"] = floor + (1 - floor) * mix.to_display(sky[..., 0] / CLAY)
        for name, time in look["times"].items():
            if time["sun_dir"]:
                aim_sun(self.sun, time["sun_dir"])
                sun = self.shot("sun-" + name, override=self.clay, sun=True, samples=64, denoise=True)
                print("city look: sun pass", name, "p50 %.3f p99 %.3f max %.3f" % tuple(np.percentile(sun[..., 0], (50, 99, 100))))
                layers["sun-" + name] = mix.to_display(sun[..., 0] / (CLAY * look["light"]["sun_strength"] / math.pi))  # a sun of strength S lights a facing surface to S / pi
        lamps = self.shot("lamps", override=self.clay, lamps=True, samples=96, denoise=True)
        emit = self.shot("emit", mode="emit", samples=16)
        glow_px = look["light"]["glow_radius"] * emit.shape[0]
        emitted = mix.to_display(emit[..., :3])
        glow = mix.blur(emitted, glow_px) * look["light"]["glow"] + mix.blur(emitted, glow_px * 4) * look["light"]["glow"] * 0.5
        lamp_light = mix.to_display(lamps[..., :3] * look["light"]["lamp_gain"])
        layers["lights"] = np.clip(emitted + glow + rgb * lamp_light, 0.0, 1.0)
        self.city.set_pass("colour")
        return {name: mix.round8(layer) for name, layer in layers.items()}


def reference_dir():
    return os.environ.get("KAPS_CITY_REFERENCE") or os.path.normpath(os.path.join(ROOT, "..", "kaps-local", "wallpaper-city", "reference"))


def write_sheet(out, look, previews, size):
    """The reference above the preview for each time of day, at the same pixel density."""
    ref = look["reference"]
    folder = reference_dir()
    if not all(os.path.exists(os.path.join(folder, name)) for name in ref["files"].values()):
        return None
    x, y, w, h = ref["crop"]
    cell = (size[0] // 2, size[1] // 2) if size[0] >= 480 else tuple(size)
    top, bottom = [], []
    for name, file in ref["files"].items():
        crop = read_picture(os.path.join(folder, file))[y:y + h, x:x + w]
        write_png(os.path.join(out, "compare-%s.png" % name),
                  np.concatenate([mix.resize(crop, size[0], size[1]), previews[name]], axis=1))
        top.append(mix.resize(crop, cell[0], cell[1]))
        bottom.append(mix.resize(previews[name], cell[0], cell[1]))
    write_png(os.path.join(out, "sheet.png"), np.concatenate([np.concatenate(top, axis=1), np.concatenate(bottom, axis=1)], axis=0))
    return "sheet.png"


def main():
    args = arguments()
    if args.selftest:
        mix.selftest()
        return
    with open(os.path.join(HERE, "look.json")) as file:
        look = json.load(file)
    size = [int(n) for n in args.size.lower().split("x")]
    os.makedirs(args.out, exist_ok=True)

    city = kit.City(look, args.seed)
    build_block(city)
    scn = city.scene
    add_camera(scn, look, size)
    setup_ink(scn, city, look, size[1])
    manifest = {
        "seed": args.seed,
        "size": size,
        "objects": sorted([obj.name, len(obj.data.vertices)] for obj in bpy.data.objects if obj.type == "MESH"),
        "layers": {}, "previews": {}, "sheet": None,
    }
    if not args.list_only:
        layers = Renderer(scn, city, look, args.out, args.quick).layers(painted=bool(args.paint))
        # The picture an illustrator (or an image model) inks and paints over: flat light, no sun.
        flat_light = {"ambient": [1, 1, 1], "lights": 0.0, "haze": [1, 1, 1], "haze_amount": 0.0,
                      "sky_top": look["times"]["day"]["sky_top"], "sky_horizon": look["times"]["day"]["sky_horizon"]}
        if args.paint:
            painted = mix.resize(read_picture(args.paint), size[0], size[1])
            layers["colour"] = mix.round8(np.concatenate([painted, layers["colour"][..., 3:4]], axis=2))
        else:
            write_png(os.path.join(args.out, "paint-base.png"), mix.mix(layers, flat_light))
        for name, layer in layers.items():
            manifest["layers"][name] = name + ".png"
            write_png(os.path.join(args.out, name + ".png"), layer)
        previews = {}
        for name, time in look["times"].items():
            previews[name] = mix.mix(layers, time, "sun-" + name if time["sun_dir"] else None)
            manifest["previews"][name] = "preview-%s.png" % name
            write_png(os.path.join(args.out, manifest["previews"][name]), previews[name])
        manifest["sheet"] = write_sheet(args.out, look, previews, size)
        for file in os.listdir(args.out):
            if file.startswith("raw-") and file.endswith(".exr"):
                os.remove(os.path.join(args.out, file))
    with open(os.path.join(args.out, "manifest.json"), "w") as file:
        json.dump(manifest, file, indent=1)
    print("city look: wrote", args.out)


main()
