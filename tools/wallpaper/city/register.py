"""Lining an edited picture up with the picture it was made from.

An image model hands an edit back a few pixels off: shifted, and stretched a
little along each axis. This finds that shift and stretch from how patches of
the two pictures' outlines match, and redraws the edit on the master's pixels.
"""
import numpy as np

from mix import resize


def outlines(picture):
    """Where a picture's edges are, with the mean taken out so patches can be compared."""
    grey = picture.mean(axis=2) if picture.ndim == 3 else picture
    across = np.abs(np.diff(grey, axis=1))[:-1, :]
    down = np.abs(np.diff(grey, axis=0))[:, :-1]
    edges = across + down
    return (edges - edges.mean()) / (edges.std() + 1e-9)


def patch_shifts(master, edit, grid=(8, 6), reach=10):
    """For a grid of patches: the centre, the (dx, dy) at which the edit matches the master, and how well."""
    height, width = master.shape
    rows, cols = grid
    found = []
    for r in range(rows):
        for c in range(cols):
            y0, y1 = reach + r * (height - 2 * reach) // rows, reach + (r + 1) * (height - 2 * reach) // rows
            x0, x1 = reach + c * (width - 2 * reach) // cols, reach + (c + 1) * (width - 2 * reach) // cols
            patch = master[y0:y1, x0:x1]
            if np.abs(patch).mean() < 0.25:  # a patch of plain sky or wall says nothing
                continue
            best = None
            for dy in range(-reach, reach + 1):
                for dx in range(-reach, reach + 1):
                    score = float((patch * edit[y0 + dy:y1 + dy, x0 + dx:x1 + dx]).mean())
                    if best is None or score > best[0]:
                        best = (score, dx, dy)
            found.append(((x0 + x1) / 2, (y0 + y1) / 2, best[1], best[2], best[0]))
    return np.array(found)


def fit(shifts):
    """dx = a + b x and dy = c + d y through the patch shifts, ignoring patches that disagree."""
    keep = shifts[:, 4] > 0.15
    for _ in range(3):
        x, y, dx, dy = shifts[keep, 0], shifts[keep, 1], shifts[keep, 2], shifts[keep, 3]
        if len(x) < 4:
            raise ValueError("too few patches of the edit match the master")
        bx, ax = np.polyfit(x, dx, 1)
        by, ay = np.polyfit(y, dy, 1)
        miss = np.hypot(shifts[:, 2] - (ax + bx * shifts[:, 0]), shifts[:, 3] - (ay + by * shifts[:, 1]))
        keep = (shifts[:, 4] > 0.15) & (miss < 1.5)
    return (ax, bx, ay, by), float(np.median(miss[keep])), int(keep.sum())


def resample(picture, xs, ys):
    """The picture read at column positions xs and row positions ys, between pixels where needed."""
    height, width = picture.shape[:2]
    xs, ys = np.clip(xs, 0, width - 1.001), np.clip(ys, 0, height - 1.001)
    x0, y0 = xs.astype(int), ys.astype(int)
    fx, fy = (xs - x0)[None, :, None], (ys - y0)[:, None, None]
    rows = picture[y0] * (1 - fy) + picture[y0 + 1] * fy
    return rows[:, x0] * (1 - fx) + rows[:, x0 + 1] * fx


def register(master, edit, work_width=480):
    """The edit redrawn on the master's pixels, and how well it fits."""
    height, width = master.shape[:2]
    edit = resize(edit, width, height)
    scale = width / work_width
    work_height = int(round(height / scale))
    shifts = patch_shifts(outlines(resize(master, work_width, work_height)), outlines(resize(edit, work_width, work_height)))
    (ax, bx, ay, by), residual, used = fit(shifts)
    xs = np.arange(width) + (ax + bx * (np.arange(width) / scale)) * scale
    ys = np.arange(height) + (ay + by * (np.arange(height) / scale)) * scale
    info = {"shift_px": [round(ax * scale, 2), round(ay * scale, 2)], "stretch": [round(1 + bx, 5), round(1 + by, 5)],
            "residual_px": round(residual * scale, 2), "patches": used}
    return resample(edit, xs, ys), info


def demo_master(width=400, height=600, seed=3):
    """A stand-in picture: sky over a jumble of coloured blocks with dark outlines."""
    rng = np.random.default_rng(seed)
    picture = np.zeros((height, width, 3))
    picture[...] = (0.45, 0.65, 0.9)
    for _ in range(140):
        w, h = rng.integers(12, 70), rng.integers(12, 90)
        x, y = rng.integers(0, width - w), rng.integers(int(height * 0.3), height - h)
        picture[y:y + h, x:x + w] = 0.12
        picture[y + 2:y + h - 2, x + 2:x + w - 2] = rng.uniform(0.3, 0.9, 3) * (0.55, 0.5, 0.45) + 0.2
    return picture


def knock(picture, shift=(3.4, -2.2), stretch=(1.006, 0.995)):
    """What an image model does to a picture's position: used to test the line-up."""
    height, width = picture.shape[:2]
    return resample(picture, np.arange(width) * stretch[0] + shift[0], np.arange(height) * stretch[1] + shift[1])


def selftest():
    master = demo_master()
    edit = knock(master)
    before = float(np.abs(edit - master).mean())
    fixed, info = register(master, edit, work_width=400)
    after = float(np.abs(fixed[10:-10, 10:-10] - master[10:-10, 10:-10]).mean())
    assert info["residual_px"] < 1.0, info
    assert after < before / 3, (before, after, info)
    print("line-up self-test passed: error %.4f -> %.4f, %s" % (before, after, info))
