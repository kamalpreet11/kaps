"""The preview mix: turns rendered layers into a lit picture the way the iPod will.

Every step is something OpenGL ES 1.1 can do with a textured quad: multiply a
layer by a tint, add a tinted layer, or blend a tinted layer by its own alpha.
Layers are rounded to 8 bits first, as the iPod holds them. Arrays are
(height, width, channels), top row first, values 0 to 1 as the eye sees them.
"""
import numpy as np


def to_display(linear):
    """Scene-linear light to display values (the sRGB curve)."""
    x = np.clip(linear, 0.0, 1.0)
    return np.where(x <= 0.0031308, x * 12.92, 1.055 * np.power(x, 1 / 2.4) - 0.055)


def round8(layer):
    return np.round(np.clip(layer, 0.0, 1.0) * 255.0) / 255.0


def blur(layer, radius):
    """A soft glow: a separable Gaussian of about `radius` pixels."""
    radius = max(1, int(round(radius)))
    taps = np.arange(-2 * radius, 2 * radius + 1)
    weights = np.exp(-(taps**2) / (2.0 * radius * radius))
    weights /= weights.sum()
    out = layer
    for axis in (0, 1):
        padded = np.concatenate([np.repeat(out.take([0], axis), 2 * radius, axis), out,
                                 np.repeat(out.take([-1], axis), 2 * radius, axis)], axis)
        acc = np.zeros_like(out)
        for i, weight in enumerate(weights):
            acc += weight * padded.take(range(i, i + out.shape[axis]), axis)
        out = acc
    return out


def sky_gradient(height, width, time):
    t = np.linspace(0.0, 1.0, height)[:, None, None]
    top, horizon = np.array(time["sky_top"]), np.array(time["sky_horizon"])
    return np.broadcast_to(top * (1 - t) + horizon * t, (height, width, 3)).copy()


def mix(layers, time, sun_layer=None):
    """The lit picture for one time of day.

    layers: colour (RGBA), sky (L), sun layers (L), lights (RGB), distance (L).
    time: the tints for this time of day, from look.json.
    """
    colour = layers["colour"][..., :3]
    cover = layers["colour"][..., 3:4]
    # Pass 1: colour x sky light, tinted by the sky's colour.
    out = colour * layers["sky"][..., None] * np.array(time["ambient"])
    # Pass 2: add colour x sun light, tinted by the sun's colour.
    if sun_layer is not None:
        out = np.clip(out + colour * layers[sun_layer][..., None] * np.array(time["sun"]), 0.0, 1.0)
    # Pass 3: add the night lights, dimmed by how far on they are.
    out = np.clip(out + layers["lights"] * time["lights"], 0.0, 1.0)
    # Pass 4: haze, a flat tint blended by distance.
    haze = layers["distance"][..., None] * time["haze_amount"]
    out = out * (1 - haze) + np.array(time["haze"]) * haze
    # The city is drawn over the sky.
    height, width = out.shape[:2]
    return out * cover + sky_gradient(height, width, time) * (1 - cover)


NIGHT_SNOW = (0.36, 0.42, 0.58)  # the light on snow at night: dim and blue


def snowy_night(day, snow, night):
    """The night picture with snow lying where the snowy picture is whiter than the day's; lamps stay lit."""
    lying = np.clip(((snow - day).min(axis=2, keepdims=True) - 0.08) / 0.22, 0.0, 1.0)
    return night * (1 - lying) + np.maximum(night, snow * np.array(NIGHT_SNOW)) * lying


def resize(image, width, height):
    """Area-average an image down (or repeat pixels up) to width x height."""
    rows = np.linspace(0, image.shape[0], height + 1).astype(int)
    cols = np.linspace(0, image.shape[1], width + 1).astype(int)
    if image.shape[0] >= height:
        image = np.add.reduceat(image, rows[:-1], axis=0) / np.maximum(np.diff(rows), 1)[:, None, None]
    else:
        image = image[np.minimum(rows[:-1], image.shape[0] - 1)]
    if image.shape[1] >= width:
        image = np.add.reduceat(image, cols[:-1], axis=1) / np.maximum(np.diff(cols), 1)[None, :, None]
    else:
        image = image[:, np.minimum(cols[:-1], image.shape[1] - 1)]
    return image


def selftest():
    shape = (4, 6)
    layers = {
        "colour": np.concatenate([np.full(shape + (3,), 0.5), np.ones(shape + (1,))], axis=2),
        "sky": np.full(shape, 0.8),
        "sun": np.full(shape, 0.5),
        "lights": np.full(shape + (3,), 0.25),
        "distance": np.zeros(shape),
    }
    time = {"ambient": [1.0, 0.5, 0.25], "sun": [0.4, 0.4, 0.4], "lights": 0.0, "haze": [1.0, 1.0, 1.0],
            "haze_amount": 0.5, "sky_top": [0, 0, 1], "sky_horizon": [0, 0, 1]}
    # No sun, no lights: colour x sky light x sky colour.
    assert np.allclose(mix(layers, time)[0, 0], [0.5 * 0.8 * 1.0, 0.5 * 0.8 * 0.5, 0.5 * 0.8 * 0.25])
    # The sun only adds: colour x sun light x sun colour.
    lit = mix(layers, time, "sun")
    assert np.allclose(lit[0, 0] - mix(layers, time)[0, 0], 0.5 * 0.5 * 0.4)
    # Night lights only add, scaled by how far on they are.
    on = mix(layers, dict(time, lights=0.5))
    assert np.allclose(on[0, 0] - mix(layers, time)[0, 0], 0.25 * 0.5)
    # Adds clamp at white, as a framebuffer does.
    assert mix(dict(layers, lights=np.ones(shape + (3,))), dict(time, lights=1.0)).max() <= 1.0
    # Haze moves a pixel toward the haze colour by its distance.
    far = mix(dict(layers, distance=np.ones(shape)), time)
    assert np.allclose(far[0, 0], 0.5 * mix(layers, time)[0, 0] + 0.5 * 1.0)
    # Where the city doesn't cover, the sky shows.
    clear = dict(layers, colour=np.zeros(shape + (4,)))
    assert np.allclose(mix(clear, time)[0, 0], [0, 0, 1])
    # Layers are held in 8 bits.
    assert np.allclose(round8(np.array([0.5])) * 255, [128])
    assert resize(np.ones((8, 8, 3)), 4, 2).shape == (2, 4, 3)
    # Snow at night: day picture, the same under snow, and the dry night, over bare brick, a snowy roof and a snowy lamp.
    bare = np.array([[[0.5, 0.3, 0.2], [0.4, 0.4, 0.4], [0.4, 0.4, 0.4]]])
    white = np.array([[[0.5, 0.3, 0.2], [0.9, 0.9, 0.95], [0.9, 0.9, 0.95]]])
    dark = np.array([[[0.12, 0.08, 0.1], [0.1, 0.1, 0.15], [1.0, 0.85, 0.5]]])
    night = snowy_night(bare, white, dark)
    assert np.allclose(night[0, 0], dark[0, 0]), "a place with no snow on it looks as it does on a dry night"
    assert (night[0, 1] > dark[0, 1] + 0.15).all(), "lying snow shows at night"
    assert (night[0, 1] < white[0, 1] - 0.2).all(), "night snow is dimmer than day snow"
    assert night[0, 1, 2] > night[0, 1, 0] + 0.1, "night snow is blue"
    assert (night[0, 2] >= dark[0, 2]).all(), "a lamp under snow stays lit"
    print("mix self-test passed")
