"""Building blocks for the city wallpaper scene. Runs inside Blender.

Units are metres: X to the right, Y down the avenue away from the balcony, Z up.
Everything is built from a seed, so the same seed gives the same scene.
"""
import math
import random

import bmesh
import bpy
from mathutils import Vector

UP = Vector((0, 0, 1))
PASS_MODES = ("colour", "emit")


def linear(colour):
    """A display (sRGB) colour as Blender's scene-linear values."""
    return tuple((x / 12.92) if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in colour)


class Batch:
    """Boxes and prisms gathered into one mesh object, so a building is a few objects, not thousands."""

    def __init__(self, city, name, ink):
        self.city, self.name, self.ink = city, name, ink
        self.verts, self.faces, self.face_slots, self.slots = [], [], [], []

    def _slot(self, material):
        if material not in self.slots:
            self.slots.append(material)
        return self.slots.index(material)

    def box(self, material, centre, size, basis=None, taper=(1.0, 1.0)):
        """A box of `size` (along, across, up) at `centre`; `basis` turns it, `taper` narrows its top."""
        a, b, c = basis or (Vector((1, 0, 0)), Vector((0, 1, 0)), UP)
        centre = Vector(centre)
        hx, hy, hz = size[0] / 2, size[1] / 2, size[2] / 2
        start = len(self.verts)
        for sz, (tx, ty) in ((-hz, (1.0, 1.0)), (hz, taper)):
            for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1)):
                self.verts.append(tuple(centre + a * (sx * hx * tx) + b * (sy * hy * ty) + c * sz))
        slot = self._slot(material)
        mirrored = a.cross(b).dot(c) < 0  # a left-handed basis turns the faces inside out
        for face in ((0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)):
            self.faces.append(tuple(start + i for i in (reversed(face) if mirrored else face)))
            self.face_slots.append(slot)

    def prism(self, material, centre, radius, height, sides=12, taper=1.0):
        """An upright many-sided column (a tank, a pole); `taper` 0 makes a cone."""
        cx, cy, cz = centre
        start = len(self.verts)
        for z, r in ((cz - height / 2, radius), (cz + height / 2, radius * max(taper, 0.001))):
            for i in range(sides):
                angle = 2 * math.pi * i / sides
                self.verts.append((cx + r * math.cos(angle), cy + r * math.sin(angle), z))
        slot = self._slot(material)
        for i in range(sides):
            j = (i + 1) % sides
            self.faces.append((start + i, start + j, start + sides + j, start + sides + i))
            self.face_slots.append(slot)
        self.faces.append(tuple(start + i for i in reversed(range(sides))))
        self.faces.append(tuple(start + sides + i for i in range(sides)))
        self.face_slots += [slot, slot]

    def finish(self):
        if not self.faces:
            return None
        mesh = bpy.data.meshes.new(self.name)
        mesh.from_pydata(self.verts, [], self.faces)
        for material in self.slots:
            mesh.materials.append(self.city.materials[material])
        mesh.polygons.foreach_set("material_index", self.face_slots)
        mesh.update()
        obj = bpy.data.objects.new(self.name, mesh)
        self.city.groups[self.ink].objects.link(obj)
        return obj


class Facade:
    """One wall of a building: a start corner, a direction along it and the way it faces."""

    def __init__(self, origin, along, normal, length):
        self.origin, self.along, self.normal, self.length = Vector(origin), Vector(along), Vector(normal), length
        self.basis = (self.along, self.normal, UP)

    def at(self, t, z, out=0.0):
        return self.origin + self.along * t + self.normal * out + UP * z

    def tilted(self, angle):
        """A basis leaning down and outward by `angle`, for awnings."""
        out = self.normal * math.cos(angle) - UP * math.sin(angle)
        up = self.normal * math.sin(angle) + UP * math.cos(angle)
        return (self.along, out, up)

    def sloped(self, angle):
        """A basis climbing along the wall by `angle`, for fire-escape stairs."""
        along = self.along * math.cos(angle) + UP * math.sin(angle)
        up = UP * math.cos(angle) - self.along * math.sin(angle)
        return (along, self.normal, up)


class City:
    """The scene under construction: materials, ink groups, lamps and finished objects."""

    def __init__(self, look, seed):
        self.look, self.rng = look, random.Random(seed)
        self.scene = bpy.context.scene
        for collection in (bpy.data.objects, bpy.data.meshes, bpy.data.lights, bpy.data.cameras, bpy.data.materials):
            for item in list(collection):
                collection.remove(item)
        self.groups = {}
        for name in ("ink_bold", "ink_fine", "ink_none"):
            group = bpy.data.collections.new(name)
            self.scene.collection.children.link(group)
            self.groups[name] = group
        self.materials = {}
        for name, spec in look["materials"].items():
            material = bpy.data.materials.new(name)
            material.use_nodes = True
            self.materials[name] = material
        self.batches, self.lamps = [], []
        self.set_pass("colour")

    # --- materials -------------------------------------------------------

    def set_pass(self, mode):
        """Rewire every material for a render pass: its flat colour, or what it gives off at night."""
        assert mode in PASS_MODES
        for name, spec in self.look["materials"].items():
            tree = self.materials[name].node_tree
            tree.nodes.clear()
            output = tree.nodes.new("ShaderNodeOutputMaterial")
            emission = tree.nodes.new("ShaderNodeEmission")
            tree.links.new(emission.outputs["Emission"], output.inputs["Surface"])
            if mode == "emit":
                emit = spec.get("emit") or (0, 0, 0)
                emission.inputs["Color"].default_value = (*linear(emit), 1)
                continue
            emission.inputs["Color"].default_value = (*linear(spec["color"]), 1)
            texture = spec.get("texture")
            if texture:
                emission.inputs["Strength"].default_value = 1.0
                tree.links.new(self._texture(tree, texture), emission.inputs["Strength"])

    def _texture(self, tree, kind):
        """A hand-painted unevenness: soft blotches, and for brick a few broken course lines."""
        nodes, links = tree.nodes, tree.links
        coords = nodes.new("ShaderNodeTexCoord")
        blotch = nodes.new("ShaderNodeTexNoise")
        blotch.inputs["Scale"].default_value = 0.11
        blotch.inputs["Detail"].default_value = 3.0
        links.new(coords.outputs["Object"], blotch.inputs["Vector"])
        tone = nodes.new("ShaderNodeMapRange")
        tone.inputs["From Min"].default_value, tone.inputs["From Max"].default_value = 0.25, 0.75
        tone.inputs["To Min"].default_value, tone.inputs["To Max"].default_value = 0.80, 1.14
        links.new(blotch.outputs["Fac"], tone.inputs["Value"])
        if kind != "brick":
            return tone.outputs["Result"]
        # Brick courses run along the wall, so map (x + y, z) onto the texture's plane.
        split = nodes.new("ShaderNodeSeparateXYZ")
        links.new(coords.outputs["Object"], split.inputs["Vector"])
        run = nodes.new("ShaderNodeMath")
        run.operation = "ADD"
        links.new(split.outputs["X"], run.inputs[0])
        links.new(split.outputs["Y"], run.inputs[1])
        wall = nodes.new("ShaderNodeCombineXYZ")
        links.new(run.outputs["Value"], wall.inputs["X"])
        links.new(split.outputs["Z"], wall.inputs["Y"])
        brick = nodes.new("ShaderNodeTexBrick")
        brick.inputs["Scale"].default_value = 1.0
        brick.inputs["Mortar Size"].default_value = 0.035
        brick.inputs["Mortar Smooth"].default_value = 0.2
        brick.inputs["Brick Width"].default_value = 1.9
        brick.inputs["Row Height"].default_value = 0.62
        links.new(wall.outputs["Vector"], brick.inputs["Vector"])
        patches = nodes.new("ShaderNodeTexNoise")
        patches.inputs["Scale"].default_value = 0.28
        links.new(coords.outputs["Object"], patches.inputs["Vector"])
        show = nodes.new("ShaderNodeMapRange")
        show.inputs["From Min"].default_value, show.inputs["From Max"].default_value = 0.50, 0.62
        links.new(patches.outputs["Fac"], show.inputs["Value"])
        lines = nodes.new("ShaderNodeMath")
        lines.operation = "MULTIPLY"
        links.new(brick.outputs["Fac"], lines.inputs[0])
        links.new(show.outputs["Result"], lines.inputs[1])
        dark = nodes.new("ShaderNodeMapRange")
        dark.inputs["To Min"].default_value, dark.inputs["To Max"].default_value = 1.0, 0.72
        links.new(lines.outputs["Value"], dark.inputs["Value"])
        both = nodes.new("ShaderNodeMath")
        both.operation = "MULTIPLY"
        links.new(tone.outputs["Result"], both.inputs[0])
        links.new(dark.outputs["Result"], both.inputs[1])
        return both.outputs["Value"]

    # --- geometry --------------------------------------------------------

    def batch(self, name, ink="ink_bold"):
        batch = Batch(self, name, ink)
        self.batches.append(batch)
        return batch

    def finish(self):
        for batch in self.batches:
            batch.finish()
        self.batches = []

    def lamp(self, position, colour, power, radius=0.4):
        """A point light that only shines in the night-lights layer."""
        data = bpy.data.lights.new("lamp", "POINT")
        data.energy, data.color, data.shadow_soft_size = power, linear(colour), radius
        obj = bpy.data.objects.new("lamp.%03d" % len(self.lamps), data)
        obj.location = position
        self.scene.collection.objects.link(obj)
        self.lamps.append(obj)

    def window_glass(self, lit):
        if self.rng.random() >= lit:
            return "glass"
        return self.rng.choice(("glass_warm", "glass_warm", "glass_amber", "glass_pale", "glass_tv"))

    def blobs(self, name, blobs, ink="ink_bold"):
        """Rounded lumps (tree crowns, hedges): each is (material, centre, radius, squash)."""
        mesh = bpy.data.meshes.new(name)
        bm = bmesh.new()
        slots = []
        for material, centre, radius, squash in blobs:
            if material not in slots:
                slots.append(material)
            made = bmesh.ops.create_icosphere(bm, subdivisions=3, radius=radius)
            for vert in made["verts"]:
                wobble = 1.0 + self.rng.uniform(-0.10, 0.10)
                vert.co = Vector((vert.co.x * wobble, vert.co.y * wobble, vert.co.z * squash * wobble)) + Vector(centre)
                for face in vert.link_faces:
                    face.material_index = slots.index(material)
                    face.smooth = True
        bm.to_mesh(mesh)
        bm.free()
        for material in slots:
            mesh.materials.append(self.materials[material])
        obj = bpy.data.objects.new(name, mesh)
        self.groups[ink].objects.link(obj)
        return obj


# --- buildings -----------------------------------------------------------

def ring(batch, material, x0, y0, x1, y1, z, height, thickness, overhang=0.0):
    """Four boxes around a rectangle: a parapet, a cornice, a coping."""
    x0, y0, x1, y1 = x0 - overhang, y0 - overhang, x1 + overhang, y1 + overhang
    cx, cy, w, d, t = (x0 + x1) / 2, (y0 + y1) / 2, x1 - x0, y1 - y0, thickness
    batch.box(material, (cx, y0 + t / 2, z), (w, t, height))
    batch.box(material, (cx, y1 - t / 2, z), (w, t, height))
    batch.box(material, (x0 + t / 2, cy, z), (t, d - 2 * t, height))
    batch.box(material, (x1 - t / 2, cy, z), (t, d - 2 * t, height))


def facades(x0, y0, x1, y1):
    return {
        "W": Facade((x0, y1, 0), (0, -1, 0), (-1, 0, 0), y1 - y0),
        "S": Facade((x0, y0, 0), (1, 0, 0), (0, -1, 0), x1 - x0),
        "E": Facade((x1, y0, 0), (0, 1, 0), (1, 0, 0), y1 - y0),
        "N": Facade((x1, y1, 0), (-1, 0, 0), (0, 1, 0), x1 - x0),
    }


def window(city, detail, facade, t, z, size, lit, lintel=None, arched=False):
    w, h = size
    detail.box("frame", facade.at(t, z + h / 2, 0.03), (w + 0.30, 0.10, h + 0.30), facade.basis)
    detail.box(city.window_glass(lit), facade.at(t, z + h / 2, 0.06), (w, 0.10, h), facade.basis)
    detail.box("frame", facade.at(t, z + h * 0.52, 0.09), (w, 0.06, 0.08), facade.basis)
    detail.box("stone", facade.at(t, z - 0.14, 0.10), (w + 0.5, 0.24, 0.16), facade.basis)
    if lintel:
        detail.box(lintel, facade.at(t, z + h + 0.30, 0.06), (w + 0.5, 0.14, 0.28), facade.basis)
    if arched:
        detail.box("stone", facade.at(t, z + h + 0.34, 0.07), (w + 0.4, 0.14, 0.40), facade.basis, taper=(0.55, 1.0))
    if city.rng.random() < 0.10:
        detail.box("metal_light", facade.at(t, z + 0.24, 0.32), (0.75, 0.5, 0.45), facade.basis)


def shopfront(city, body, detail, facade, t0, t1, awning, sign):
    mid, length = (t0 + t1) / 2, t1 - t0
    detail.box("frame", facade.at(mid, 1.75, 0.04), (length - 0.5, 0.12, 2.9), facade.basis)
    detail.box("shop_glass", facade.at(mid - 0.5, 1.75, 0.08), (length - 2.2, 0.12, 2.4), facade.basis)
    detail.box("door", facade.at(t1 - 0.95, 1.45, 0.08), (0.9, 0.12, 2.3), facade.basis)
    detail.box(sign, facade.at(mid, 3.75, 0.10), (length - 0.6, 0.14, 0.7), facade.basis)
    body.box(awning, facade.at(mid, 2.95, 0.95), (length - 0.3, 1.9, 0.10), facade.tilted(math.radians(24)))
    city.lamp(facade.at(mid, 2.4, 2.2), (1.0, 0.82, 0.55), 900)


def fire_escape(detail, facade, t, floors, ground_h, floor_h, width=3.4):
    depth = 1.05
    for floor in range(1, floors):
        z = ground_h + (floor - 1) * floor_h + 0.25
        detail.box("iron", facade.at(t, z, depth / 2), (width, depth, 0.08), facade.basis)
        for rail_z in (0.55, 1.0):
            detail.box("iron", facade.at(t, z + rail_z, depth), (width, 0.05, 0.05), facade.basis)
            for end in (-1, 1):
                detail.box("iron", facade.at(t + end * width / 2, z + rail_z, depth / 2), (0.05, depth, 0.05), facade.basis)
        for i in range(int(width / 0.42) + 1):
            detail.box("iron", facade.at(t - width / 2 + i * 0.42, z + 0.5, depth), (0.035, 0.035, 1.0), facade.basis)
        if floor < floors - 1:
            run = width - 1.0
            angle = math.atan2(floor_h, run) * (1 if floor % 2 else -1)
            length = math.hypot(run, floor_h)
            for out in (0.30, 0.80):
                detail.box("iron", facade.at(t, z + floor_h / 2, out), (length, 0.06, 0.14), facade.sloped(angle))
    low = ground_h + 0.25
    detail.box("iron", facade.at(t - width / 2 + 0.4, low - 1.3, depth - 0.1), (0.4, 0.05, 2.6), facade.basis)


def building(city, name, x0, y0, x1, y1, floors, wall, *, cornice="cornice", ground_h=4.5, floor_h=3.5, bay=2.8,
             win=(1.1, 2.0), sides="WS", shops="", awnings=("awning_red",), escapes=(), lit=0.3,
             lintel="stone", arched_top=False, roof_kit=("bulkhead", "ac", "ac", "chimney", "vent"), tower=False):
    rng = city.rng
    body, detail = city.batch(name), city.batch(name + ".detail", "ink_fine")
    height = ground_h + (floors - 1) * floor_h
    cx, cy, w, d = (x0 + x1) / 2, (y0 + y1) / 2, x1 - x0, y1 - y0
    body.box(wall, (cx, cy, height / 2), (w, d, height))
    body.box("roof", (cx, cy, height + 0.04), (w - 0.7, d - 0.7, 0.08))
    ring(body, wall, x0, y0, x1, y1, height + 0.55, 1.1, 0.38)
    ring(body, "stone", x0, y0, x1, y1, height + 1.16, 0.12, 0.50, overhang=0.06)
    ring(body, cornice, x0, y0, x1, y1, height + 0.55, 0.55, 0.55, overhang=0.50)
    ring(detail, cornice, x0, y0, x1, y1, height - 0.05, 0.28, 0.30, overhang=0.26)
    walls = facades(x0, y0, x1, y1)
    for side in sides:
        facade = walls[side]
        bays = max(1, int((facade.length - 1.2) // bay))
        first = (facade.length - bays * bay) / 2 + bay / 2
        for floor in range(1, floors):
            z = ground_h + (floor - 1) * floor_h + 0.95
            top = arched_top and floor == floors - 1
            for i in range(bays):
                window(city, detail, facade, first + i * bay, z, win, lit, lintel=None if top else lintel, arched=top)
        for i in range(bays * 2 + 1):
            detail.box(cornice, facade.at(first - bay / 2 + i * bay / 2, height + 0.02, 0.22), (0.22, 0.44, 0.5), facade.basis)
        detail.box("stone", facade.at(facade.length / 2, ground_h - 0.1, 0.06), (facade.length + 0.1, 0.14, 0.34), facade.basis)
        if side in shops:
            count = max(1, int(facade.length // 7.5))
            span = facade.length / count
            for i in range(count):
                shopfront(city, body, detail, facade, i * span + 0.3, (i + 1) * span - 0.3,
                          awnings[i % len(awnings)], rng.choice(("sign_red", "sign_teal", "sign_pink", "sign_cream")))
        else:
            for i in range(bays):
                window(city, detail, facade, first + i * bay, 1.3, (win[0], 2.1), lit * 0.6, lintel=lintel)
    for side, t in escapes:
        fire_escape(detail, walls[side], t, floors, ground_h, floor_h)
    # The roof's clutter, kept clear of the parapet.
    spots = [(x0 + w * fx, y0 + d * fy) for fx in (0.25, 0.5, 0.75) for fy in (0.22, 0.5, 0.78)]
    rng.shuffle(spots)
    for kind, (px, py) in zip(roof_kit, spots):
        if kind == "bulkhead":
            body.box(wall, (px, py, height + 1.5), (3.4, 4.2, 3.0))
            body.box("roof_dark", (px, py, height + 3.06), (3.8, 4.6, 0.14))
            detail.box("door", (px - 1.72, py, height + 1.1), (0.08, 0.9, 2.0))
        elif kind == "ac":
            body.box("metal_light", (px, py, height + 1.0), (2.0, 2.0, 1.4))
            detail.box("iron", (px, py, height + 0.2), (1.7, 1.7, 0.4))
        elif kind == "chimney":
            body.box(wall, (px, py, height + 1.5), (0.9, 0.9, 3.0))
            body.box("stone", (px, py, height + 3.05), (1.1, 1.1, 0.14))
        elif kind == "vent":
            detail.prism("metal_light", (px, py, height + 0.6), 0.22, 1.2, sides=8)
            detail.prism("metal_light", (px, py, height + 1.3), 0.4, 0.25, sides=8, taper=0.3)
    if tower:
        px, py = x0 + w * 0.5, y0 + d * 0.5
        for dx in (-1, 1):
            for dy in (-1, 1):
                detail.box("iron", (px + dx * 1.2, py + dy * 1.2, height + 1.9), (0.14, 0.14, 3.8))
        body.box("iron", (px, py, height + 3.8), (3.0, 3.0, 0.12))
        body.prism("trunk", (px, py, height + 5.7), 1.7, 3.7, sides=14)
        body.prism("roof_dark", (px, py, height + 8.1), 1.9, 1.1, sides=14, taper=0.05)
    return height


def billboard(city, name, centre, width, height, facing, panels):
    """A rooftop billboard: `facing` is the unit direction its picture looks toward."""
    frame = city.batch(name)
    out = Vector(facing).normalized()
    along = Vector((-out.y, out.x, 0))
    basis = (along, out, UP)
    centre = Vector(centre)
    for side in (-1, 1):
        frame.box("iron", centre + along * (side * width * 0.4) - UP * (height / 2 + 1.0) - out * 0.3, (0.16, 0.16, 2.2), basis)
    frame.box("iron", centre - out * 0.12, (width + 0.3, 0.14, height + 0.3), basis)
    art = city.batch(name + ".art", "ink_none")
    art.box(panels[0], centre, (width, 0.12, height), basis)
    art.box(panels[1], centre + along * (width * 0.18) - UP * (height * 0.12) + out * 0.03, (width * 0.5, 0.12, height * 0.55), basis)
    art.box(panels[2], centre - along * (width * 0.22) + UP * (height * 0.16) + out * 0.05, (width * 0.34, 0.12, height * 0.4), basis)
    city.lamp(centre + out * 2.5, (0.8, 0.85, 1.0), 1500)


# --- the elevated line and its train ------------------------------------

def elevated(city, x0, x1, y0, y1, deck):
    """The elevated railway: two tracks on a steel deck, on green columns.

    Long parts are laid in spans between columns: Freestyle loses track of what
    hides what when single faces run the length of the scene.
    """
    steel, fine, flat = city.batch("el.steel"), city.batch("el.detail", "ink_fine"), city.batch("el.flat", "ink_none")
    cx, w, span = (x0 + x1) / 2, x1 - x0, 18.0
    tracks = (x0 + 2.75, x1 - 2.75)
    for i in range(int((y1 - y0) / span)):
        s0 = y0 + i * span
        cy = s0 + span / 2
        steel.box("track_bed", (cx, cy, deck - 0.12), (w, span, 0.24))
        for x in (x0 + 0.3, x1 - 0.3):
            steel.box("girder", (x, cy, deck - 0.85), (0.6, span, 1.5))
        for tx in tracks:
            for j in range(int(span / 0.9)):
                flat.box("tie", (tx, s0 + (j + 0.5) * 0.9, deck + 0.07), (2.7, 0.30, 0.14))
            for side in (-0.75, 0.75):
                flat.box("rail", (tx + side, cy, deck + 0.20), (0.13, span, 0.14))
        fine.box("plank", (cx, cy, deck + 0.12), (1.9, span, 0.16))
        for edge, sign in ((x0, 1), (x1, -1)):
            fine.box("plank", (edge + sign * 0.55, cy, deck + 0.12), (0.9, span, 0.16))
            for rail_z in (0.6, 1.1):
                fine.box("iron", (edge + sign * 0.08, cy, deck + rail_z), (0.06, span, 0.06))
            for j in range(int(span / 2.25)):
                fine.box("iron", (edge + sign * 0.08, s0 + j * 2.25, deck + 0.6), (0.07, 0.07, 1.1))
        y = s0 + 4
        steel.box("girder", (cx, y, deck - 0.95), (w, 0.7, 1.3))
        for x in (x0 + 0.45, x1 - 0.45):
            steel.box("girder", (x, y, (deck - 1.6) / 2), (0.75, 0.75, deck - 1.6))
            steel.box("girder", (x, y, 0.35), (1.2, 1.2, 0.7))
    return tracks


def train(city, x, y_front, deck, cars=3):
    """A silver subway train facing the balcony, its front at `y_front`."""
    body, fine, flat = city.batch("train"), city.batch("train.detail", "ink_fine"), city.batch("train.flat", "ink_none")
    car_len, wide, floor, tall = 15.4, 2.95, deck + 1.05, 2.75
    for car in range(cars):
        y0 = y_front + car * (car_len + 0.5)
        cy = y0 + car_len / 2
        body.box("train_under", (x, cy, deck + 0.65), (2.3, car_len - 1.0, 0.8))
        body.box("train_body", (x, cy, floor + tall / 2), (wide, car_len, tall))
        body.box("train_roof", (x, cy, floor + tall + 0.16), (wide - 0.5, car_len - 0.3, 0.32), taper=(0.8, 1.0))
        for i in range(4):
            fine.box("train_roof", (x, y0 + 2.2 + i * 3.7, floor + tall + 0.42), (1.5, 2.4, 0.2))
        for side in (-1, 1):
            face = x + side * (wide / 2 + 0.01)
            flat.box("train_stripe", (face, cy, floor + 0.55), (0.03, car_len - 0.2, 0.16))
            for i in range(4):
                dy = y0 + 1.9 + i * 3.9
                flat.box("train_glass", (face, dy, floor + 1.65), (0.04, 1.1, 0.95))
                fine.box("train_stripe", (face, dy, floor + 1.25), (0.04, 1.3, 2.1))
                flat.box("train_glass", (face + side * 0.01, dy, floor + 1.7), (0.04, 1.0, 0.9))
                if i < 3:
                    flat.box("train_glass", (face, dy + 1.95, floor + 1.7), (0.04, 1.7, 0.85))
        if car == 0:
            front = y0 - 0.01
            flat.box("train_stripe", (x, front, floor + 1.3), (wide - 0.3, 0.03, 2.3))
            flat.box("train_body", (x, front - 0.01, floor + 1.3), (0.85, 0.03, 2.2))
            flat.box("train_glass", (x, front - 0.02, floor + 1.75), (0.6, 0.03, 0.9))
            for side in (-1, 1):
                flat.box("train_glass", (x + side * 0.95, front - 0.02, floor + 1.8), (0.7, 0.03, 0.85))
                flat.box("headlight", (x + side * 1.05, front - 0.02, floor + 0.55), (0.28, 0.03, 0.22))
                flat.box("taillight", (x + side * 0.72, front - 0.02, floor + 0.55), (0.16, 0.03, 0.16))
            flat.box("train_bullet", (x - 0.95, front - 0.03, floor + 2.45), (0.34, 0.03, 0.28))
            flat.box("sign_cream", (x + 0.5, front - 0.03, floor + 2.45), (0.9, 0.03, 0.24))


# --- the street ---------------------------------------------------------

def tree(city, name, x, y, size=1.0):
    """A street tree: a trunk and a crown of many small leaf clumps, lighter on top."""
    rng = city.rng
    trunk = city.batch(name + ".trunk", "ink_fine")
    trunk.box("trunk", (x, y, 1.8 * size), (0.36, 0.36, 3.6 * size), taper=(0.7, 0.7))
    blobs = [("foliage", (x, y, 5.3 * size), 2.0 * size, 0.9)]
    for i in range(16):
        angle = i * 2.4 + rng.uniform(-0.4, 0.4)
        high = rng.uniform(3.9, 7.1) * size
        spread = 1.0 - abs(high / size - 5.4) / 2.6
        reach = (0.9 + 1.5 * spread) * rng.uniform(0.75, 1.1) * size
        material = "foliage_light" if high > 6.0 * size else ("foliage_dark" if high < 4.7 * size else "foliage")
        blobs.append((material, (x + reach * math.cos(angle), y + reach * math.sin(angle), high), rng.uniform(0.75, 1.15) * size, 0.9))
    city.blobs(name, blobs)


def hedge(city, name, x, y0, y1):
    rng = city.rng
    count = max(2, int((y1 - y0) / 1.6))
    city.blobs(name, [(rng.choice(("foliage", "foliage_dark")), (x + rng.uniform(-0.15, 0.15), y0 + (i + 0.5) * (y1 - y0) / count, 0.75),
                       rng.uniform(0.85, 1.1), 0.8) for i in range(count)], ink="ink_fine")


def street_lamp(city, name, x, y, reach):
    """A cobra-head lamp at (x, y) whose arm reaches `reach` metres along X."""
    post = city.batch(name, "ink_fine")
    post.prism("lamp_metal", (x, y, 4.4), 0.11, 8.8, sides=8, taper=0.7)
    post.box("lamp_metal", (x + reach / 2, y, 8.75), (abs(reach), 0.10, 0.10))
    post.box("lamp_head", (x + reach, y, 8.66), (0.85, 0.32, 0.14))
    city.lamp((x + reach, y, 8.3), (1.0, 0.82, 0.52), 9000, radius=0.3)


def traffic_light(city, name, x, y, reach):
    post = city.batch(name, "ink_fine")
    post.prism("lamp_metal", (x, y, 3.2), 0.10, 6.4, sides=8)
    post.box("lamp_metal", (x + reach / 2, y, 6.2), (abs(reach), 0.10, 0.10))
    for at in (reach, reach * 0.45):
        post.box("signal", (x + at, y, 5.75), (0.34, 0.34, 1.0))
        post.box("signal_red", (x + at, y - 0.18, 6.05), (0.2, 0.04, 0.2))
        post.box("signal_green", (x + at, y - 0.18, 5.45), (0.2, 0.04, 0.2))


def car(city, name, x, y, heading, paint, taxi=False):
    """A car at (x, y); `heading` is the angle its nose points, in degrees from +Y."""
    angle = math.radians(heading)
    forward = Vector((-math.sin(angle), math.cos(angle), 0))
    left = Vector((-forward.y, forward.x, 0))
    basis = (left, forward, UP)
    at = lambda side, along, z: Vector((x, y, z)) + left * side + forward * along
    shell, flat = city.batch(name, "ink_fine"), city.batch(name + ".flat", "ink_none")
    shell.box(paint, at(0, 0, 0.62), (1.85, 4.5, 0.62), basis)
    shell.box("car_glass", at(0, -0.25, 1.20), (1.70, 2.5, 0.56), basis, taper=(0.86, 0.72))
    flat.box(paint, at(0, -0.25, 1.50), (1.42, 1.72, 0.05), basis)
    for side in (-0.86, 0.86):
        for along in (-1.4, 1.4):
            flat.box("tire", at(side, along, 0.33), (0.22, 0.68, 0.66), basis)
        flat.box("headlight", at(side * 0.72, 2.26, 0.66), (0.34, 0.05, 0.16), basis)
        flat.box("taillight", at(side * 0.72, -2.26, 0.70), (0.34, 0.05, 0.14), basis)
    if taxi:
        flat.box("taxi_sign", at(0, -0.25, 1.62), (0.7, 0.28, 0.18), basis)


def person(city, name, x, y):
    rng = city.rng
    figure = city.batch(name, "ink_fine")
    shirt, legs = rng.choice(("cloth_a", "cloth_b", "cloth_c", "cloth_e")), rng.choice(("cloth_d", "cloth_a"))
    figure.box(legs, (x, y, 0.42), (0.34, 0.26, 0.84))
    figure.box(shirt, (x, y, 1.14), (0.46, 0.30, 0.62))
    figure.box("skin", (x, y, 1.60), (0.24, 0.24, 0.28))


def crosswalk(flat, x0, x1, y0, y1, along_x):
    """Zebra stripes filling a rectangle; `along_x` when people walk along X."""
    if along_x:
        for i in range(int((x1 - x0) / 1.1)):
            flat.box("paint_white", (x0 + 0.55 + i * 1.1, (y0 + y1) / 2, 0.02), (0.55, y1 - y0, 0.02))
    else:
        for i in range(int((y1 - y0) / 1.1)):
            flat.box("paint_white", ((x0 + x1) / 2, y0 + 0.55 + i * 1.1, 0.02), (x1 - x0, 0.55, 0.02))
