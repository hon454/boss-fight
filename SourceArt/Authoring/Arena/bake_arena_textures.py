"""Bakes the textures of the arena: python bake_arena_textures.py <export folder>. Run export_arena_blend.py into the same folder first.

The sources, Models/DesertArena (floor/hd, scans) in the shared folder (shared_sources.py), are only read. The outputs go to <export folder>/tex/ue. The random numbers are seeded, so a second
run bakes the same pixels. A slope map holds (-dh/dx, -dh/dy) of a surface moved to [0, 1]. x is the texture's u, y points up in the image.
"""
import glob
import os
import sys
import time

import numpy as np
import scipy.fft as sf
from scipy.spatial import cKDTree
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import shared_sources

Image.MAX_IMAGE_PIXELS = None
EXPORTED = sys.argv[1].rstrip('/\\') + '/tex/'
O = EXPORTED + 'ue/'
R = shared_sources.shared_root() + '/Models/DesertArena/'
MODULE_SIZE = 2048
SCAN_SIZE = 1024
SCANS = {'Stones': 'namaqualand_stones_01', 'Rocks': 'namaqualand_rocks_01', 'Twigs': 'dry_branches_medium_01'}
HD = R + 'floor/hd/'
t0 = time.time()
os.makedirs(O, exist_ok=True)
rng = np.random.default_rng(46)


def u8(a):
    return np.round(np.clip(a, 0, 1) * 255).astype('uint8')


def slope(h, L):
    """h covers L metres a side, its first row at the top."""
    s = L / h.shape[0]
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / (2 * s)
    gy = (np.roll(h, 1, 0) - np.roll(h, -1, 0)) / (2 * s)
    n = 1 / np.sqrt(1 + gx * gx + gy * gy)
    return (-gx * n, -gy * n)


def noise(n, cells, det, rough):
    """Tiling fractal noise with mean 0.5 and deviation 0.13, near the noise of the Blender scene."""
    kx = sf.fftfreq(n, 1 / n)[:, None]
    ky = sf.rfftfreq(n, 1 / n)[None]
    k = np.hypot(kx, ky)
    z = np.zeros((n, n))
    for o in range(det):
        c = cells * 2 ** o
        if c > n / 3:
            break
        a = np.exp(-((k - c * 0.8) / (c * 0.42)) ** 2) * (rng.standard_normal(k.shape) + 1j * rng.standard_normal(k.shape))
        f = sf.irfft2(a, s=(n, n))
        z += f / f.std() * rough ** o
    return 0.5 + 0.13 * (z - z.mean()) / z.std()


# The floor: heights and slopes of the slabs (R, RG) and the sand (G, BA), then the scan masks.
rock = np.asarray(Image.open(HD + 'height.png')).astype('f4') / 65535 * 0.16 - 0.16
sand = np.asarray(Image.open(HD + 'sand.png')).astype('f4') / 65535 * 0.17 - 0.12
dat = np.asarray(Image.open(HD + 'data.png').convert('RGB'))
a, b = slope(rock, 26.0)
c, d = slope(sand, 26.0)
Image.fromarray(np.stack([u8(a * 0.5 + 0.5), u8(b * 0.5 + 0.5), u8(c * 0.5 + 0.5), u8(d * 0.5 + 0.5)], 2), 'RGBA').save(O + 'T_FloorSlope.png')
Image.fromarray(np.stack([u8((rock + 0.16) / 0.16), u8((sand + 0.12) / 0.17), dat[..., 0], dat[..., 1]], 2), 'RGBA').save(O + 'T_FloorHeight.png')
Image.open(HD + 'macro.png').convert('RGB').save(O + 'T_FloorMacro.png')
print('floor', round(time.time() - t0), flush=True)

# Four noises in one texture, 16 cells a side.
Image.fromarray(np.stack([u8(noise(1024, 16, q, r)) for q, r in ((5, 0.6), (5, 0.6), (5, 0.68), (3, 0.55))], 2), 'RGBA').save(O + 'T_Noise.png')

# The gravel, 2 m a side: height, mask and a value per stone.
n, L = (1024, 2.0)
ax = (np.arange(n) + 0.5) * L / n
X, Y = np.meshgrid(ax, ax)
H, M, V = (np.zeros((n, n)), np.zeros((n, n)), np.zeros((n, n)))
for size, frac, hi in ((0.034, 0.55, 0.02), (0.095, 0.34, 0.055)):
    k = round(L / size)
    p = (np.stack(np.meshgrid(np.arange(k), np.arange(k)), 2).reshape(-1, 2) + 0.5 + 0.9 * (rng.random((k * k, 2)) - 0.5)) * L / k
    q = np.concatenate([p + np.array([i, j]) * L for i in (-1, 0, 1) for j in (-1, 0, 1)])
    e, i = cKDTree(q).query(np.stack([X.ravel(), Y.ravel()], 1), workers=8)
    i %= k * k
    r = np.where(rng.random(k * k) < frac, rng.uniform(0.16, 0.46, k * k), 0.001)[i]
    e = e / size + (noise(n, k * 2, 2, 0.5).ravel() - 0.5) * 0.28
    x = np.clip(1 - e / r, 0, None)
    h = (np.minimum(x, 1) ** 0.55 * r * hi).reshape(n, n)
    m = np.clip(x / 0.1, 0, 1).reshape(n, n)
    H = np.maximum(H, h)
    V = np.where(m > 0.3, rng.random(k * k)[i].reshape(n, n), V)
    M = np.maximum(M, m)
a, b = slope(H[::-1], L)
Image.fromarray(np.stack([u8(H[::-1] / 0.026), u8(M[::-1]), u8(V[::-1])], 2)).save(O + 'T_Gravel.png')
Image.fromarray(np.stack([u8(a * 0.5 + 0.5), u8(b * 0.5 + 0.5), u8(M[::-1])], 2)).save(O + 'T_GravelSlope.png')
print('gravel', round(time.time() - t0), flush=True)

# The broken faces and cracks laid over the rocks, 14 m a side.
n, L = (2048, 14.0)
ax = (np.arange(n) + 0.5) * L / n
X, Y = np.meshgrid(ax, ax)

def cells(size, warp, tall=1.0):
    kx, ky = (round(L / size), max(1, round(L / size / tall)))
    p = np.stack([rng.random(kx * ky) * L, rng.random(kx * ky) * L], 1)
    for _ in range(3):  # spreads the points a little more evenly
        s = rng.random((20000, 2)) * L
        w = cKDTree(np.concatenate([p + np.array([i, j]) * L for i in (-1, 0, 1) for j in (-1, 0, 1)])).query(s)[1] % len(p)
        off = (s - p[w] + L / 2) % L - L / 2
        p = p + 0.6 * np.stack([np.bincount(w, off[:, z], len(p)) / np.maximum(1, np.bincount(w, None, len(p))) for z in (0, 1)], 1)
        p %= L
    q = np.concatenate([p + np.array([i, j]) * L for i in (-1, 0, 1) for j in (-1, 0, 1)])
    wx, wy = (X + warp * size * (noise(n, kx * 2, 4, 0.5) - 0.5) * 2, Y + warp * size * (noise(n, kx * 2, 4, 0.5) - 0.5) * 2)
    S = np.stack([wx.ravel(), wy.ravel()], 1)
    e, i = cKDTree(q).query(S, k=2, workers=8)
    edge = ((e[:, 1] ** 2 - e[:, 0] ** 2) / (2 * np.linalg.norm(q[i[:, 0]] - q[i[:, 1]], axis=1) + 1e-06)).reshape(n, n) / size
    df = S - q[i[:, 0]]
    c = i[:, 0] % len(p)
    return (edge, c, df, len(p))
h = np.zeros((n, n))
for size, warp, k in ((5.5, 0.45, 1.25), (1.8, 0.45, 1.1), (0.6, 0.4, 0.8)):
    _, c, df, m = cells(size, warp)
    t = rng.uniform(-0.5, 0.5, (m, 2))
    h += k * ((df * t[c]).sum(1) + size * 0.25 * rng.uniform(-0.5, 0.5, m)[c]).reshape(n, n)


def sm(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


e1, c1, _, m1 = cells(4.6, 1.2, 1.7)
e2, c2, _, m2 = cells(1.75, 1.1)
r1, r2 = (rng.random(m1)[c1].reshape(n, n), rng.random(m2)[c2].reshape(n, n))
k1 = np.maximum(sm(e1, 0, 0.045), sm(noise(n, 2, 4, 0.5), 0.43, 0.53))
k2 = np.maximum(sm(e2, 0, 0.06), sm(noise(n, 5, 4, 0.5), 0.42, 0.52))
h += 0.45 * (k1 + 0.8 * r1) + 0.2 * (k2 + r2) + 0.45 * noise(n, 6, 7, 0.66)
f = sf.rfft2(h)
kk = np.hypot(sf.fftfreq(n)[:, None], sf.rfftfreq(n)[None])
# Rounds the steps by about a pixel.
h = sf.irfft2(f * np.exp(-(kk * 2.2) ** 2), s=(n, n))
al = (1 + 0.8 * (np.where(k1 > 0.5, 0.86 + 0.25 * r1, 0.36 + 0.5 * k1) - 1)) * (1 + 0.55 * (np.where(k2 > 0.5, 0.91 + 0.16 * r2, 0.52 + 0.4 * k2) - 1))
a, b = slope(h[::-1], L)
Image.fromarray(np.stack([u8(a * 0.5 + 0.5), u8(b * 0.5 + 0.5), u8(al[::-1] * 0.75)], 2)).save(O + 'T_RockFacet.png')

# The scanned rock face, 3.4 m a side and 5 cm deep: color with the height in the alpha, and the slope.
di = Image.open(R + 'scans/rock_face_03/Diffuse.jpg').convert('RGB').resize((2048, 2048), Image.LANCZOS)
hh = np.asarray(Image.open(R + 'scans/rock_face_03/Displacement.jpg').convert('L').resize((2048, 2048), Image.LANCZOS)).astype('f4') / 255
Image.fromarray(np.dstack([np.asarray(di), u8(hh)]), 'RGBA').save(O + 'T_RockFace.png')
a, b = slope(hh * 0.05, 3.4)
Image.fromarray(np.stack([u8(a * 0.5 + 0.5), u8(b * 0.5 + 0.5), u8(hh * 0 + 1)], 2)).save(O + 'T_RockFaceSlope.png')


def resize(source, name, size, flip_green=False):
    image = Image.open(source).convert('RGB').resize((size, size), Image.LANCZOS)
    if flip_green:  # OpenGL normals to DirectX
        pixels = np.asarray(image).copy()
        pixels[..., 1] = 255 - pixels[..., 1]
        image = Image.fromarray(pixels)
    image.save(O + name + '.png')


for kind, suffix, flip in (('basecolor', 'BC', False), ('normal', 'N', True)):
    for path in sorted(glob.glob(EXPORTED + 'T_*_' + kind + '.*')):
        resize(path, os.path.basename(path).split('_' + kind)[0] + '_' + suffix, MODULE_SIZE, flip)
for name, scan in SCANS.items():
    folder = R + 'scans/' + scan + '/textures/' + scan
    resize(folder + '_diff_4k.jpg', 'T_' + name + '_BC', SCAN_SIZE)
    resize(folder + '_nor_gl_4k.jpg', 'T_' + name + '_N', SCAN_SIZE, True)
print('done', round(time.time() - t0))
