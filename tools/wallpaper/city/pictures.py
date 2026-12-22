"""Reading and writing pictures as numpy arrays, through Blender's image code.

Arrays are (height, width, channels), top row first, values 0 to 1 as the eye sees them.
"""
import bpy
import numpy as np


def read_picture(path):
    """An 8-bit picture (JPEG, PNG) as display values, RGB."""
    image = bpy.data.images.load(path)
    width, height = image.size
    pixels = np.empty(width * height * 4, dtype=np.float32)
    image.pixels.foreach_get(pixels)
    bpy.data.images.remove(image)
    return pixels.reshape(height, width, 4)[::-1, :, :3].astype(np.float64)


def write_png(path, picture):
    """Display values (H, W, 1 to 4 channels) as an 8-bit PNG."""
    if picture.ndim == 2:
        picture = picture[..., None]
    height, width, channels = picture.shape
    rgba = np.ones((height, width, 4), dtype=np.float32)
    if channels == 1:
        rgba[..., :3] = picture
    else:
        rgba[..., :channels] = picture
    image = bpy.data.images.new("out", width, height, alpha=True)
    image.alpha_mode = "STRAIGHT"
    image.pixels.foreach_set((np.round(np.clip(rgba[::-1], 0, 1) * 255) / 255).astype(np.float32).ravel())
    image.filepath_raw, image.file_format = path, "PNG"
    image.save()
    bpy.data.images.remove(image)
