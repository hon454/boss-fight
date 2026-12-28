# Computes the embroidery of the emblem on the cape (Q-124). Step 2 of 3, see build_cape_embroidery.py. Run with system Python (numpy, scipy, Pillow):
#   python SourceArt/Authoring/PlayerCape/make_cape_embroidery_texture.py
# Reads the mask of the emblem that export_cape_emblem() wrote to context/out/build_cape_embroidery/ and writes T_Player_Cape_Embroidery.png next to it.
# The same input gives the same bytes: the random numbers have a fixed seed.
#   R, G  slope of the surface along u and v, (byte - 128) / 127 * SLOPE_RANGE. Slopes average to the right thing in the mips, normals do not.
#   B     mean of the squared slopes, / SLOPE_RANGE^2. In the mips it says how rough the threads look that are too small to see, so the
#         material can turn them into roughness and they do not sparkle.
#   A     0 on the cloth, 0.5 between the threads, 1 on top of them.
# The threads lie across the strokes, as in satin stitch: each stroke is filled with threads from one edge to the other, a little slanted.
import pathlib

import numpy as np
from PIL import Image
from scipy import ndimage

FOLDER = pathlib.Path(__file__).resolve().parents[3] / 'context/out/build_cape_embroidery'
MASK, RESULT = 'T_Knight_ornament_O.png', 'T_Player_Cape_Embroidery.png'
SIZE = 2048
SLOPE_RANGE = 1.5           # the same number is in build_cape_embroidery.py
# In texels of the result. 40 texels are 1 cm of the cape.
SWELL = 11.0                # the stroke rises over this distance from its edge
SWELL_HEIGHT = 7.0
THREAD, BUNDLE = 7.0, 24.0  # distance from one thread to the next, and of the bundles that still show from the play camera
THREAD_HEIGHT, BUNDLE_HEIGHT = 1.4, 2.2
THREAD_LENGTH = 26          # half of it
SLANT = 25.0                # degrees


def blur(image, sigma):
    return ndimage.gaussian_filter(image, sigma, mode='nearest')


def across_strokes(mask):
    """Unit vectors (x, y) from one edge of a stroke to the other. The angle is doubled while it is averaged: a direction has no sign."""
    total = 0
    for sigma in (4, 9):
        gy, gx = np.gradient(blur(mask, 2.0))
        total = total + np.stack([blur(gx * gx - gy * gy, sigma), blur(2 * gx * gy, sigma)])
    angle = np.arctan2(total[1], total[0]) / 2 + np.radians(SLANT)
    return np.cos(angle), np.sin(angle)


def threads(pitch, seed, direction):
    """Noise of one size, smeared along the direction, with mean 0 and deviation 1."""
    noise = np.random.default_rng(seed).standard_normal((SIZE, SIZE)).astype(np.float32)
    noise = blur(noise, pitch * 0.22) - blur(noise, pitch * 0.45)
    total = noise.copy()
    rows, columns = np.mgrid[0:SIZE, 0:SIZE].astype(np.float32)
    for sign in (1, -1):
        y, x, dx, dy = rows.copy(), columns.copy(), direction[0] * sign, direction[1] * sign
        for _ in range(THREAD_LENGTH):
            x, y = x + dx, y + dy
            i, j = np.clip(np.rint(y), 0, SIZE - 1).astype(np.int32), np.clip(np.rint(x), 0, SIZE - 1).astype(np.int32)
            nx, ny = direction[0][i, j], direction[1][i, j]
            keep = np.where(nx * dx + ny * dy < 0, -1, 1)
            dx, dy = nx * keep, ny * keep
            total += ndimage.map_coordinates(noise, [y, x], order=1, mode='nearest')
    total -= total.mean()
    return np.tanh(total / total.std() * 0.8) / 0.6


def main():
    source = Image.open(FOLDER / MASK).convert('RGB').getchannel('R')
    mask = np.asarray(source.resize((SIZE, SIZE), Image.BICUBIC), np.float32) / 255
    mask = np.where(mask <= 0.04045, mask / 12.92, ((mask + 0.055) / 1.055) ** 2.4)      # the material reads the mask as sRGB
    drawn = mask > 0.4
    inside = ndimage.distance_transform_edt(drawn)
    rise = np.clip(inside / SWELL, 0, 1)
    swell = blur(np.sqrt(1 - (1 - rise) ** 2) * SWELL_HEIGHT, 1.2)
    direction = across_strokes(mask)
    fine, bundle = threads(THREAD, 124, direction), threads(BUNDLE, 125, direction)
    cover = np.clip(rise * 2, 0, 1)
    height = swell + (fine * THREAD_HEIGHT + bundle * BUNDLE_HEIGHT) * cover
    gy, gx = np.gradient(height)
    slope = np.stack([gx, gy])
    length = np.sqrt((slope ** 2).sum(0))
    slope *= np.minimum(1, SLOPE_RANGE / np.maximum(length, 1e-6)) * (mask > 0.02)
    slope = np.clip(slope / SLOPE_RANGE, -1, 1)
    top = (0.5 + 0.5 * np.clip(0.75 + 0.18 * fine + 0.10 * bundle, 0, 1)) * np.clip(mask / 0.6, 0, 1)
    pixels = np.stack([128 + 127 * slope[0], 128 + 127 * slope[1], 255 * (slope ** 2).sum(0), 255 * top], -1)
    for edge in (np.s_[:8], np.s_[-8:], np.s_[:, :8], np.s_[:, -8:]):      # flat cloth: the edge goes on over the rest of the cape
        pixels[edge] = (128, 128, 0, 0)
    Image.fromarray(np.clip(np.rint(pixels), 0, 255).astype(np.uint8), 'RGBA').save(FOLDER / RESULT)
    print('stroke share', round(float(drawn.mean()), 3), 'widest', round(float(inside.max() * 2)), 'median half width', round(float(np.median(inside[drawn])), 1),
          'slope mean', np.round((slope * SLOPE_RANGE)[:, drawn].mean(1), 3), 'rms', round(float(np.sqrt((slope ** 2).sum(0)[drawn].mean()) * SLOPE_RANGE), 3))


if __name__ == '__main__':
    main()
