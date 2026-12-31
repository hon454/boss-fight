# Computes the textures of the marks that a fight leaves on the floor (Q-053) and writes them to the generated sources (shared_sources.py). Nothing in them
# comes from another picture. Run with system Python (numpy, scipy, Pillow):
#   python SourceArt/Authoring/FloorMarks/make_floor_marks.py
# R and G hold the slope of the surface along U and V (0.5 is level), B how dark the mark is, A how much of the floor it covers. U runs along the
# mark's length, the way the fire or the claws went. Every mark is 0 at the border of the picture.
import pathlib
import sys

import numpy as np
from PIL import Image
from scipy import ndimage
from scipy.spatial import cKDTree

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
import shared_sources

SIZE = 1024


def smooth(x, a, b):
    t = np.clip((x - a) / (b - a), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def noise(rng, cells, octaves=4, stretch=1.0):
    """Sums of blurred random fields, 0 to 1. cells is how many bumps the picture is wide. stretch makes them longer along U."""
    total, weight = np.zeros((SIZE, SIZE)), 0.0
    for octave in range(octaves):
        across = cells * 2 ** octave
        rows, columns = int(across) + 3, max(int(across / stretch), 1) + 3
        field = ndimage.zoom(rng.random((rows, columns)), (SIZE / (rows - 3), SIZE / (columns - 3)), order=3)
        field = field[:SIZE, :SIZE]
        total += field * 0.5 ** octave
        weight += 0.5 ** octave
    total /= weight
    low, high = np.percentile(total, (1, 99))
    return np.clip((total - low) / (high - low), 0.0, 1.0)


def slopes(height):
    """height in shares of the picture's width."""
    down, along = np.gradient(height * SIZE)
    return along, down


def save(name, height, dark, cover):
    along, down = slopes(height)
    length = np.sqrt(along * along + down * down + 1.0)
    v, u = np.mgrid[0:SIZE, 0:SIZE]
    border = np.minimum(np.minimum(u, v), SIZE - 1 - np.maximum(u, v)) / SIZE
    cover = np.clip(cover, 0.0, 1.0) * smooth(border, 0.005, 0.05)
    channels = [0.5 - 0.5 * along / length, 0.5 - 0.5 * down / length, np.clip(dark, 0.0, 1.0), cover]
    picture = np.stack([np.round(255.0 * c) for c in channels], axis=-1).astype(np.uint8)
    Image.fromarray(picture, 'RGBA').save('%s/%s.png' % (shared_sources.generated_folder('FloorMarks'), name))
    print('%s: covers %.1f %% of the picture, %.2f at most' % (name, 100.0 * cover.mean(), cover.max()))


def place():
    v, u = np.mgrid[0:SIZE, 0:SIZE]
    return 2.0 * (u + 0.5) / SIZE - 1.0, 2.0 * (v + 0.5) / SIZE - 1.0


def scorch():
    rng = np.random.default_rng(53)
    x, y = place()
    wide, streaks, fine = noise(rng, 5), noise(rng, 14, stretch=5.0), noise(rng, 45, 3)
    # The near end is narrow and sharper, the far end frays out along the fire.
    radius = np.sqrt((x / 0.92) ** 2 + (y / (0.62 + 0.2 * smooth(x, -0.9, 0.5))) ** 2)
    body = 1.0 - smooth(radius + 0.55 * (wide - 0.5) + 0.35 * (streaks - 0.5) * smooth(x, -0.5, 0.6), 0.25, 0.98)
    cover = body * (0.62 + 0.38 * streaks) * (0.75 + 0.25 * fine)
    dark = 0.45 + 0.55 * smooth(body, 0.15, 0.9) * (0.7 + 0.3 * wide)
    # Crumbs of burnt sand.
    crumbs = smooth(noise(rng, 70, 2), 0.62, 0.85)
    save('T_Dragon_FloorMark_Scorch', 0.0014 * crumbs * body + 0.0009 * fine * body, dark, cover)


def crack():
    """A slab broken into plates: small ones in the middle, larger and with fewer open edges outward."""
    rng = np.random.default_rng(12)
    x, y = place()
    r = np.sqrt(x * x + y * y)
    fine, wide = noise(rng, 40, 3), noise(rng, 6)
    count = 85
    far, turn = 1.15 * rng.random(count) ** 0.85, 2.0 * np.pi * rng.random(count)
    # The noise makes the edges jagged. They are straight lines without it.
    px, py = x + 0.05 * (noise(rng, 11) - 0.5) + 0.018 * (noise(rng, 60, 2) - 0.5), y + 0.05 * (noise(rng, 11) - 0.5) + 0.018 * (noise(rng, 60, 2) - 0.5)
    points = np.stack([far * np.cos(turn), far * np.sin(turn)], axis=-1)
    away, plate = cKDTree(points).query(np.stack([px, py], axis=-1).reshape(-1, 2), k=2)
    away, plate = away.reshape(SIZE, SIZE, 2), np.sort(plate.reshape(SIZE, SIZE, 2), axis=-1)
    apart = np.linalg.norm(points[plate[..., 0]] - points[plate[..., 1]], axis=-1)
    edge = (away[..., 1] ** 2 - away[..., 0] ** 2) / (2.0 * np.maximum(apart, 1e-6))
    # Every edge is open or shut as a whole, and more often shut farther out.
    chance = rng.random((count, count))[plate[..., 0], plate[..., 1]]
    ends = 0.62 + 0.34 * rng.random((count, count))[plate[..., 1], plate[..., 0]]
    open_ = smooth(ends - r, 0.0, 0.3) * (chance > 0.05 + 0.75 * r)
    width = 0.017 * open_ * (0.45 + 0.55 * wide) * (1.0 - 0.55 * smooth(r, 0.1, 0.8))
    groove = np.where(width > 0.0008, 1.0 - smooth(edge / np.maximum(width, 1e-6), 0.45, 1.0), 0.0)
    groove = ndimage.gaussian_filter(groove, 1.0)
    lips = ndimage.gaussian_filter(groove, 9.0)
    crushed = 1.0 - smooth(r + 0.3 * (wide - 0.5), 0.05, 0.3)
    # A plate leans a little, most near the middle.
    lean = rng.normal(0.0, 0.03, (count, 2))
    owner = cKDTree(points).query(np.stack([px, py], axis=-1).reshape(-1, 2))[1].reshape(SIZE, SIZE)
    inner = 1.0 - smooth(r, 0.15, 0.7)
    tilt = (lean[owner, 0] * (x - points[owner, 0]) + lean[owner, 1] * (y - points[owner, 1])) * 0.5 * inner
    height = tilt - 0.005 * groove + 0.0025 * crushed * fine
    dark = np.maximum(smooth(groove, 0.1, 0.6), 0.45 * crushed * (0.5 + 0.5 * fine))
    cover = np.maximum(np.maximum(smooth(groove, 0.04, 0.4), 0.45 * smooth(lips, 0.02, 0.35)), np.maximum(0.6 * crushed, 0.35 * inner))
    save('T_Dragon_FloorMark_Crack', height, dark, cover)


def claw():
    rng = np.random.default_rng(7)
    x, y = place()
    wide, fine, pushed = noise(rng, 5, stretch=3.0), noise(rng, 50, 3), noise(rng, 16)
    height, dark, cover = np.zeros_like(x), np.zeros_like(x), np.zeros_like(x)
    # (place across, half width, begin, end) of the groove of each claw of the forepaw.
    for index, (across, half, begin, end) in enumerate(((-0.55, 0.085, -0.8, 0.62), (0.0, 0.105, -0.93, 0.8), (0.55, 0.08, -0.72, 0.68))):
        bend = 0.1 * x * x * (1.0 - 0.4 * index) + 0.05 * np.sin(1.7 * x + index) + 0.09 * (wide - 0.5) + 0.02 * (pushed - 0.5)
        # Thin where the claw touches down, deep and blunt where it stops.
        along = np.clip((x - begin) / (end - begin), 0.0, 1.0)
        width = half * (0.3 + 0.7 * smooth(along, 0.0, 0.45)) * (0.7 + 0.35 * pushed + 0.25 * fine)
        off = np.abs(y - across - bend) / width
        inside = smooth(x, begin, begin + 0.12) * (1.0 - smooth(x + 0.09 * np.minimum(off, 1.5) ** 2 + 0.03 * (pushed - 0.5), end - 0.05, end))
        depth = inside * (0.45 + 0.55 * along)
        groove = depth * (1.0 - smooth(off, 0.35, 1.0))
        rim = depth * smooth(off, 0.8, 1.15) * (1.0 - smooth(off, 1.2, 2.3)) * (0.35 + 0.65 * pushed)
        heap = np.exp(-(((x - end - 0.03) / 0.055) ** 2 + ((y - across - bend) / (1.5 * half)) ** 2)) * (0.5 + 0.5 * pushed)
        height += -0.011 * groove + 0.0042 * rim + 0.007 * heap
        dark = np.maximum(dark, 0.95 * groove)
        cover = np.maximum(cover, np.maximum(np.maximum(smooth(groove, 0.02, 0.45), 0.62 * smooth(rim, 0.02, 0.4)), 0.65 * smooth(heap, 0.05, 0.4)))
    save('T_Dragon_FloorMark_Claw', height + 0.0006 * fine * cover, dark, cover)


if __name__ == '__main__':
    scorch()
    crack()
    claw()
