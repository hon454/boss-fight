# Models the dragon scale Flask bottle (Q-154) and bakes its textures. Run in Blender, outside the editor:
#   blender -b --factory-startup -P SourceArt/Authoring/PlayerAbilities/make_player_flask_bottle.py -- [--size 2048] [--out <folder>]
# Writes SM_Player_Flask.fbx and three textures to the generated sources (shared_sources.py). build_player_flask_bottle.py imports them.
# The shape follows the concept picture the user chose, concept/front.png, and the pictures of its other sides made after
# it (right, back, left). The outline of the body is read from the first row by row, the scales in front sit where they sit in it, and the
# four are projected onto the glass. The hand is fitted to the bottle, not the bottle to the hand.
#
# Frame: centimetres, z up along the bottle, the front (the side of the concept picture) faces -Y, the origin is the place in the fist.
#
# Pieces: glass body, neck core under the scales, mouth ring, contents (only their surface in the mouth: the body shows its own glow),
# and one plate per scale. Each piece has a dense version with the relief and a light version with the same outline; the dense one is
# baked to the light one with the pieces moved apart, so a scale never catches its neighbour. The ambient occlusion is baked with the
# pieces in place.
# The scales lie on the glass like skin: their upper face ends a millimetre or two above it, and the body carries on
# below their tips as wide as they are.
# Textures (one atlas for the three slots):
#   T_Player_Flask_BaseColor  RGB color, A green of the light against its red
#   T_Player_Flask_Normal     DirectX
#   T_Player_Flask_Masks      R ambient occlusion, G roughness, B red of the light from inside, as a root
import math
import os
import random
import sys

import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import shared_sources

ARGS = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
CONCEPT_NAMES = ('front.png', 'right.png', 'back.png', 'left.png')


def _arg(name, default):
    return ARGS[ARGS.index(name) + 1] if name in ARGS else default


CONCEPTS = dict(zip(CONCEPT_NAMES, shared_sources.generated(['PlayerFlaskBottle/concept/' + name for name in CONCEPT_NAMES])))
OUT = _arg('--out', shared_sources.generated_path('PlayerFlaskBottle'))
SIZE = int(_arg('--size', '2048'))
SEED = 154

HEIGHT = 19.4
MOUTH_Z = 12.5  # the mouth above the origin; the bottom is 6.9 below it, as far as the bottle before
DEPTH = 0.95  # front to back over side to side
GLASS_TOP = 0.30
LIQUID_TOP = 0.045

# The concept picture turned upright. The camera looks down a little and has no perspective to speak of.
CONCEPT_TILT, CONCEPT_PITCH = 27.0, math.radians(11.0)
MOUTH_ROW, BOTTOM_ROW, CONCEPT_X = 125.0, 954.0, 500.0  # pixels
PIXELS = (BOTTOM_ROW - MOUTH_ROW) / ((HEIGHT - .1) * math.cos(CONCEPT_PITCH))  # per cm

GLASS, SCALE, LIQUID = 'Flask_Glass', 'Flask_Scale', 'Flask_Liquid'
SLOTS = [SCALE, GLASS, LIQUID]
# Atlas rectangles (u0, v0, u1, v1).
UV_GLASS = (.0, .612, 1.0, .996)
UV_SCALES = (.0, .17, 1.0, .605)
UV_LIQUID = (.004, .004, .33, .165)
UV_CORE = (.34, .09, .70, .165)
UV_RIM = (.34, .004, .996, .085)
SCALE_CELLS = (16, 7)

random.seed(SEED)


# --- noise -----------------------------------------------------------------------------------------------------------------------
_perm = np.concatenate([np.random.default_rng(7).permutation(256)] * 3)
_grad = np.random.default_rng(8).normal(size=(256, 3))
_grad /= np.linalg.norm(_grad, axis=1, keepdims=True)


def perlin(p):
    p = np.asarray(p, float)
    shape = p.shape[:-1]
    p = p.reshape(-1, 3)
    i = np.floor(p).astype(int)
    f = p - i
    i &= 255
    s = f * f * f * (f * (f * 6 - 15) + 10)
    out = 0.0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                h = _perm[_perm[_perm[i[:, 0] + dx] + i[:, 1] + dy] + i[:, 2] + dz]
                w = (s[:, 0] if dx else 1 - s[:, 0]) * (s[:, 1] if dy else 1 - s[:, 1]) * (s[:, 2] if dz else 1 - s[:, 2])
                out = out + w * (_grad[h] * (f - (dx, dy, dz))).sum(1)
    return out.reshape(shape) * 1.6


def fbm(p, scale, octaves=4, seed=0.0, ridged=False):
    total, amp, norm = 0.0, 1.0, 0.0
    for o in range(octaves):
        n = perlin(np.asarray(p) * scale * 2 ** o + seed + 17.3 * o)
        total = total + amp * (1 - 2 * np.abs(n) if ridged else n)
        norm += amp
        amp *= 0.5
    return total / norm


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    t = np.asarray(t)[..., None] if np.ndim(a) == 1 or np.ndim(b) == 1 or np.ndim(a) > np.ndim(t) else t
    return np.asarray(a) * (1 - t) + np.asarray(b) * t


# --- body surface ------------------------------------------------------------------------------------------------------------------
N_T, N_F = 1200, 900
TH = np.arange(N_T) * 2 * math.pi / N_T  # 0 right, 90 back, 180 left, 270 front
FS = np.linspace(0, 1, N_F)


def _blur(a, sigma_t, sigma_f):
    kt = np.exp(-2 * (math.pi * np.fft.fftfreq(a.shape[1]) * sigma_t) ** 2)
    a = np.fft.ifft(np.fft.fft(a, axis=1) * kt, axis=1).real
    pad = int(sigma_f * 3) + 1
    b = np.pad(a, ((pad, pad), (0, 0)), mode='edge')
    kf = np.exp(-2 * (math.pi * np.fft.fftfreq(b.shape[0]) * sigma_f) ** 2)
    return np.fft.ifft(np.fft.fft(b, axis=0) * kf[:, None], axis=0).real[pad:-pad]


def _bilinear(image, x, y):
    x, y = np.clip(x, 0, image.shape[1] - 1.001), np.clip(y, 0, image.shape[0] - 1.001)
    i, j = np.floor(x).astype(int), np.floor(y).astype(int)
    u, v = x - i, y - j
    if image.ndim == 3:
        u, v = u[..., None], v[..., None]
    return (image[j, i] * (1 - u) + image[j, i + 1] * u) * (1 - v) + (image[j + 1, i] * (1 - u) + image[j + 1, i + 1] * u) * v


def _blur2(a, sigma):
    ky, kx = np.fft.fftfreq(a.shape[0])[:, None], np.fft.fftfreq(a.shape[1])[None]
    k = np.exp(-2 * (math.pi * sigma) ** 2 * (kx ** 2 + ky ** 2))
    return np.fft.ifft2(np.fft.fft2(a) * k).real


def load_picture(name, tilt=0.0):
    """A picture in linear color, row 0 on top, turned upright, and its outline."""
    im = bpy.data.images.load(CONCEPTS[name])
    im.colorspace_settings.name = 'Non-Color'
    w, h = im.size
    a = np.empty(w * h * 4, np.float32)
    im.pixels.foreach_get(a)
    a = a.reshape(h, w, 4)[::-1, :, :3].astype(float)
    if tilt:
        y, x = np.mgrid[0:h, 0:w].astype(float)
        c, q = math.cos(math.radians(tilt)), math.sin(math.radians(tilt))
        dx, dy = x - w / 2, y - h / 2
        a = _bilinear(a, w / 2 + c * dx - q * dy, h / 2 + q * dx + c * dy)
    back = np.median(a[h // 2 - 40:h // 2 + 40, 60:120].reshape(-1, 3), axis=0)
    away = np.stack([_blur2(np.linalg.norm(a - back, axis=-1), 1.0)])[0] > .06
    linear = np.where(a <= .04045, a / 12.92, ((a + .055) / 1.055) ** 2.4)
    return linear, away


CONCEPT, CONCEPT_MASK = load_picture('front.png', CONCEPT_TILT)


def _outline():
    """Left and right edge of the body at every row of FS, in cm, read from the concept."""
    rows = np.arange(112, int(BOTTOM_ROW) - 1)
    edges = np.array([(np.where(CONCEPT_MASK[y, 230:760])[0][[0, -1]] + 230) for y in rows]).astype(float)
    soft = np.pad(edges, ((60, 60), (0, 0)), mode='edge')
    wide = _blur(soft, 0.001, 16)[60:-60]
    fine = _blur(soft, 0.001, 3)[60:-60]
    k = smooth(520, 640, rows)[:, None] * (1 - smooth(800, 850, rows))[:, None]
    e = wide * (1 - k) + fine * k
    # Where the picture shows scales, their lift is not part of the body.
    e += (1 - k) * np.array([4.0, -4.0])
    e[rows < 190] = np.array([377.0, 640.0])
    e = np.where((rows < 215)[:, None], _blur(np.pad(e, ((60, 60), (0, 0)), mode='edge'), .001, 8)[60:-60], e)
    row = MOUTH_ROW + FS * HEIGHT * math.cos(CONCEPT_PITCH) * PIXELS
    out = np.stack([np.interp(row, rows, (e[:, i] - CONCEPT_X) / PIXELS) for i in (0, 1)], -1)
    # A round end: the outline of the picture cuts it off a little early.
    end = FS > .955
    t = (FS[end] - .955) / .045
    first = out[np.argmax(end)]
    mid = first.mean() + .1
    out[end] = mid + (first - mid) * np.sqrt(np.clip(1 - t ** 2.3, 1e-5, 1))[:, None]
    return out.T


def _body():
    z = MOUTH_Z - FS * HEIGHT
    left, right = _outline()
    cx, hw = (left + right) / 2, np.maximum((right - left) / 2, 0.02)
    t, zz = np.meshgrid(TH, z)
    c, s = np.cos(t), np.sin(t)
    sq = (np.abs(c) ** 2.15 + np.abs(s) ** 2.15) ** (-1 / 2.15)
    p = np.stack([cx[:, None] + hw[:, None] * c * sq, hw[:, None] * DEPTH * s * sq, zz], -1)
    body = smooth(.36, .46, FS)[:, None] * (1 - smooth(.90, .97, FS))[:, None]
    out = p[..., :2] - np.stack([cx, 0 * cx], -1)[:, None]
    out = out / np.maximum(np.linalg.norm(out, axis=-1, keepdims=True), 1e-6)
    side = np.abs(out[..., 0]) ** 3  # the outline is the picture's; leave it alone
    lump = (fbm(p, .20, 2, 3.1) * .22 + fbm(p, .5, 2, 9.4) * .10) * body * (1 - .8 * side)
    # The round hollow on the upper left of the picture, with a sharp lip on its right.
    q = p - _front_point(343, 655)
    along = np.array([.10, 0, .995])
    a = q @ along
    b = q @ np.cross(along, (0, 1, 0))
    d = np.sqrt((a / 1.95) ** 2 + (np.where(b > 0, b / 1.05, b / 1.25)) ** 2)
    hollow = dent = .80 * (1 - smooth(.05, 1.12, d)) * (p[..., 1] < .8) * body
    for q, size, depth in (((-2.4, 3.6, 4.2), .75, .22), ((3.3, 2.4, -.7), 1.5, .25), ((3.0, -2.8, -2.7), 1.7, .22)):  # as the other pictures show
        dent = dent + depth * (1 - smooth(.05, 1.1, np.linalg.norm(p - np.array(q), axis=-1) / size)) * body
    p[..., :2] += out * (lump - dent)[..., None]
    return p, hollow


def _front_point(x, row):
    """The point of the smooth body that the concept shows at a pixel."""
    left, right = _outline()
    cx, hw = (left + right) / 2, (right - left) / 2
    px = (x - CONCEPT_X) / PIXELS
    y = 0.0
    for _ in range(6):
        z = MOUTH_Z - ((row - MOUTH_ROW) / PIXELS + y * math.sin(CONCEPT_PITCH)) / math.cos(CONCEPT_PITCH)
        f = (MOUTH_Z - z) / HEIGHT
        c, h = np.interp(f, FS, cx), np.interp(f, FS, hw)
        y = -DEPTH * (max(h ** 2.15 - min(abs(px - c), h * .999) ** 2.15, 0)) ** (1 / 2.15)
    return np.array([px, y, z])


P, HOLLOW = _body()


def _normals(p):
    dt = np.roll(p, -1, 1) - np.roll(p, 1, 1)
    df = np.gradient(p, axis=0)
    n = np.cross(df, dt)
    n /= np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-9)
    n[-1] = (0, 0, -1)
    return n


N = _normals(P)
# A calmer copy carries the scales, so they do not follow every lump.
NS = np.stack([_blur(N[..., k], 14, 10) for k in range(3)], -1)
NS /= np.linalg.norm(NS, axis=-1, keepdims=True)
ARC = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P.mean(1) * 0 + np.stack([np.linalg.norm(P[..., :2] - P[..., :2].mean(1, keepdims=True), axis=-1).mean(1), 0 * FS, P[:, 0, 2]], -1), axis=0), axis=1))])


def sample(grid, t, f):
    u = (np.asarray(t) / (2 * math.pi) * N_T) % N_T
    v = np.clip(np.asarray(f) * (N_F - 1), 0, N_F - 1.001)
    i, j = np.floor(u).astype(int), np.floor(v).astype(int)
    fu, fv = (u - i), (v - j)
    if grid.ndim == 3:
        fu, fv = fu[..., None], fv[..., None]
    i, k = i % N_T, (i + 1) % N_T
    return (grid[j, i] * (1 - fu) + grid[j, k] * fu) * (1 - fv) + (grid[j + 1, i] * (1 - fu) + grid[j + 1, k] * fu) * fv


# --- meshes ------------------------------------------------------------------------------------------------------------------------
class Piece:
    """Vertices, faces and uv of a light (low) and a dense (high) version. High vertices carry color, rough, glow, opacity, bump."""

    def __init__(self, name, slot):
        self.name, self.slot = name, slot
        self.low = self.high = None


def grid_faces(rows, cols, wrap):
    f = []
    for r in range(rows - 1):
        for c in range(cols if wrap else cols - 1):
            d = (c + 1) % cols
            f.append((r * cols + c, (r + 1) * cols + c, (r + 1) * cols + d, r * cols + d))
    return f


def tube(points, rect, u_rep=None):
    """A grid (rows x cols x 3) closed around, with the seam column doubled for the uv."""
    rows, cols = points.shape[:2]
    pts = np.concatenate([points, points[:, :1]], 1)
    u = np.linspace(rect[0], rect[2], cols + 1)
    v = np.linspace(rect[3], rect[1], rows)
    uv = np.stack(np.meshgrid(u, v), -1)
    return pts.reshape(-1, 3), grid_faces(rows, cols + 1, False), uv.reshape(-1, 2)


def seam(a):
    return np.concatenate([a, a[:, :1]], 1).reshape((-1,) + a.shape[2:])


def attributes(col, rough, glow, opac, bump):
    n = len(col)
    return {'col': np.c_[np.clip(col, 0, 1), np.ones(n)], 'aux': np.c_[np.clip(rough, 0, 1), np.clip(glow, 0, 1), np.clip(opac, 0, 1), np.ones(n)],
            'bmp': np.broadcast_to(bump, (n,)).astype(float)}


DARK, MID = np.array([.034, .025, .020]), np.array([.105, .064, .043])
WORN, PALE = np.array([.36, .20, .115]), np.array([.42, .32, .24])


def crust(p, edge, streak):
    """Color and roughness of the old horn of the scales and the ring. edge 0 ~ 1 at the worn rims, streak -1 ~ 1 along the growth."""
    a, b, c = fbm(p, .7, 4, 2.2), fbm(p, 2.6, 4, 5.7), fbm(p, 7.0, 3, 8.8)
    col = mix(DARK, MID, np.clip(.45 + .75 * a + .35 * streak + .3 * b, 0, 1))
    col = mix(col, MID * np.array([1.45, 1.0, .75]), .55 * smooth(.05, .5, b))
    wear = np.clip(edge * (.55 + 1.1 * c + .5 * b), 0, 1)
    col = mix(col, WORN, .85 * smooth(.18, .85, wear))
    col = mix(col, PALE, .55 * smooth(.62, 1.0, wear * (1 + .6 * c)))
    col = mix(col, PALE * .7, .38 * smooth(.28, .5, fbm(p, 1.7, 5, 31.0)) * smooth(-.1, .3, c))
    return col, .62 - .16 * smooth(0, .5, a) - .12 * edge + .2 * b


# --- cracks -----------------------------------------------------------------------------------------------------------------------
def _surface_at(x, row):
    """(theta, f) of the front of the body at a pixel of the upright concept."""
    q = _front_point(x, row)
    f = min(max((MOUTH_Z - q[2]) / HEIGHT, 0), 1)
    line = P[int(f * (N_F - 1))]
    front = np.where(line[:, 1] <= 0.02)[0]
    return TH[front[np.argmin(np.hypot(line[front, 0] - q[0], line[front, 1] - q[1]))]], f


def split_glow(picture):
    """A picture of the bottle into its unlit color (3), the light from inside: its red as a root and its green against the red (2),
    and the same color with the light and shade of the picture evened out, for the scales (3)."""
    red, green, blue = (picture[..., k] for k in range(3))
    # Brown and the pale crust have little more red than twice their blue. The rest is light.
    light = smooth(.045, .20, red - 2.4 * blue) * smooth(.80, .94, 1 - blue / np.maximum(red, .02))
    grey = picture.mean(-1)
    detail = np.clip(grey / np.maximum(_blur2(grey, 9), 1e-3), .5, 1.6)
    brown = np.array([.034, .020, .012])
    # What the light tints around it is not the color of the glass.
    unlit = np.stack([np.minimum(red, 3.2 * blue + .012), np.minimum(green, 1.65 * blue + .004), blue], -1)
    color = unlit * (1 - light)[..., None] + brown * (light * detail)[..., None]
    grey = color.mean(-1)
    inside = (grey > .012).astype(float)
    around = _blur2(grey * inside, 16) / np.maximum(_blur2(inside, 16), .05)
    even = color * np.clip(.058 / np.maximum(around, .01), .4, 2.6)[..., None] ** .8
    color = color * np.clip(.075 / np.maximum(around, .01), .5, 2.0)[..., None] ** .4
    return np.clip(np.concatenate([color, np.sqrt(np.clip(red, 0, 1) * light)[..., None], (.4 + (2 * green / np.maximum(red, .02) - .4) * light)[..., None], even], -1), 0, 1)


class View:
    """One of the pictures, laid on the bottle from its side."""

    def __init__(self, name, around, tilt=0.0):
        self.level = not tilt
        picture, mask = load_picture(name, tilt)
        self.split = split_glow(picture)
        a, pitch = math.radians(around), 0.0 if self.level else CONCEPT_PITCH
        self.toward = np.array([math.sin(a) * math.cos(pitch), -math.cos(a) * math.cos(pitch), math.sin(pitch)])
        self.right = np.array([math.cos(a), math.sin(a), 0])
        self.up = np.cross(self.toward, self.right)
        if self.level:
            rows = np.where(mask[:, 300:724].any(1))[0]
            self.top, self.tall = rows[0], rows[-1] - rows[0]
            edges = np.array([np.where(m)[0][[0, -1]] if m.any() else (500, 524) for m in mask]).astype(float)
            self.edges = _blur(edges, .001, 4)
            half = P @ self.right
            self.low, self.high = half.min(1), half.max(1)

    def pixels(self, p):
        if not self.level:
            return CONCEPT_X + p @ self.right * PIXELS, MOUTH_ROW - ((p - (0, 0, MOUTH_Z)) @ self.up) * PIXELS
        # These have a longer neck than the first picture: match the neck, the shoulder, the glow and the cup, and the width row by row.
        f = (MOUTH_Z - p[..., 2]) / HEIGHT
        y = self.top + self.tall * np.interp(f, (0, .31, .40, .585, .83, 1), (.01, .26, .37, .577, .85, 1))
        a = np.clip((p @ self.right - np.interp(f, FS, self.low)) / np.interp(f, FS, self.high - self.low), .03, .97)
        i = np.arange(len(self.edges))
        left, right = np.interp(y, i, self.edges[:, 0]), np.interp(y, i, self.edges[:, 1])
        return left + a * (right - left), y


FRONT = View('front.png', 0, CONCEPT_TILT)
VIEWS = [FRONT, View('right.png', 90), View('back.png', 180), View('left.png', 270)]


def painted(p, n, views=None):
    """What split_glow says at points of the bottle, from the pictures that see them best."""
    total, weight = np.zeros(p.shape[:-1] + (8,)), np.zeros(p.shape[:-1])
    for view in views or VIEWS:
        # The first picture is the one that was chosen: it reaches further than the others.
        w = np.clip(n @ view.toward, .02, 1) ** (8 if views is None else 1) * (50 if view is FRONT else 1)
        total += _bilinear(view.split, *view.pixels(p)) * w[..., None]
        weight += w
    return total / weight[..., None]


def glass():
    piece = Piece('glass', GLASS)
    rows = np.where(FS >= GLASS_TOP)[0]
    p, n = P[rows].copy(), N[rows]
    mid_n, fine = fbm(p, 1.1, 4, 14.5), fbm(p, 4.5, 4, 16.5)
    seen = painted(p, NS[rows])
    col, red, green = seen[..., :3] * 1.35, seen[..., 3], seen[..., 4]
    # Behind, no light between the scales of the shoulder: it would read as holes.
    red = red * (1 - smooth(-.5, .8, p[..., 1]) * (1 - smooth(.43, .47, FS[rows])[:, None]))
    # The hollow lies where two of the pictures meet: there the glass is thick, brown and dim, and no edge between them shows.
    thick = smooth(.03, .42, HOLLOW[rows])
    brown = np.array([.060, .036, .023]) * np.clip(1 + .9 * mid_n + .5 * fine, .4, 1.8)[..., None]
    col, red = mix(col, brown, .85 * thick), red * (1 - .80 * thick)
    # Gold leaks out along the cup on the lower right, over a crust.
    x, y = FRONT.pixels(p)
    along = np.clip(((x - 627) * 21 + (y - 825) * -39) / (21 ** 2 + 39 ** 2), 0, 1)
    off = np.hypot(x - 627 - 21 * along, y - 825 + 39 * along) + 2.5 * fine
    front = smooth(.0, -.9, p[..., 1])
    leak = (1 - smooth(.6, 3.4, off - 1.6 * np.sin(math.pi * along))) * front
    lip = (1 - smooth(1.5, 4, np.abs(off - 5))) * smooth(-1, 2, (x - 627) * 39 + (y - 825) * 21) * front
    col, red = mix(col, WORN * .5, .8 * lip), red * (1 - .7 * lip)
    red, green = np.maximum(red, leak * .98), np.maximum(green, leak * .95)
    crack = smooth(.0, .16, red ** 2 * green - _blur(red ** 2 * green, 7, 7)) * smooth(.5, .8, green)
    grey = col.mean(-1)
    height = .030 * mid_n + .012 * fine - .05 * crack + .05 * np.clip((grey - _blur(grey, 6, 6)) * 6, -.5, .5)
    rough = .30 + .20 * (1 - red) + .14 * fine + 1.2 * np.clip(grey - .10, 0, .2)
    v, faces, uv = tube(p + n * height[..., None], UV_GLASS)
    piece.high = (v, faces, uv, seam(p), attributes(*(seam(a) for a in (col, rough, red, green)), 1.0))
    lf = np.concatenate([np.linspace(GLASS_TOP, .50, 9), np.linspace(.50, .92, 14)[1:], [.945, .965, .98, .992, 1.0]])
    lt = np.linspace(0, 2 * math.pi, 57)[:-1]
    t, g = np.meshgrid(lt, lf)
    piece.low = tube(sample(P, t, g), UV_GLASS)
    # uv v follows f in both, so the light rows need their own v.
    w = UV_GLASS[3] - (lf - GLASS_TOP) / (1 - GLASS_TOP) * (UV_GLASS[3] - UV_GLASS[1])
    piece.low[2][:, 1] = np.repeat(w, len(lt) + 1)
    return piece


MISSING = _surface_at(549, 296)  # the gap in the neck where a scale fell out


def core():
    piece = Piece('core', SCALE)

    def points(t, f):
        return sample(P, t, f) - sample(NS, t, f) * (.11 + .20 * (1 - smooth(.6, 1.6, np.linalg.norm(sample(P, t, f) - sample(P, *MISSING), axis=-1)))[..., None])

    ht, hf = np.meshgrid(np.linspace(0, 2 * math.pi, 361)[:-1], np.linspace(.04, .32, 160))
    p = points(ht, hf)
    n = sample(NS, ht, hf)
    fine, mid_n = fbm(p, 4.0, 4, 6.0), fbm(p, 1.2, 3, 7.0)
    # A diamond, as the scale was, darkest under the scales above it.
    x, y = FRONT.pixels(p)
    x, y = x - 552 + 2.5 * mid_n, y - 290 + 2.5 * mid_n
    d = np.where(p[..., 1] < 0, np.abs(x) / 27 + np.abs(y) / 35, 9)
    glow = (1 - smooth(.62, .98, d)) * (.10 + .90 * smooth(-24, 18, y + .35 * x)) * np.clip(.42 + .8 * fine + .5 * mid_n, .05, .8)
    # Between the scales it is the shadow under them.
    col = mix(painted(p, n)[..., 5:8] * .30, np.array([.050, .014, .006]), 1 - smooth(.85, 1.05, d))
    piece.high = tube(p + n * (.05 * mid_n + .02 * fine)[..., None], UV_CORE) + (seam(p), attributes(*(seam(a) for a in (col, .7 + .2 * fine, .72 * np.sqrt(glow), 0 * glow + .22)), 1.0))
    lt, lf = np.meshgrid(np.linspace(0, 2 * math.pi, 27)[:-1], np.r_[np.linspace(.04, .24, 5), .265, .285, .305, .32])
    piece.low = tube(points(lt, lf), UV_CORE)
    piece.low[2][:, 1] = np.repeat(UV_CORE[3] - (lf[:, 0] - .04) / (.32 - .04) * (UV_CORE[3] - UV_CORE[1]), 27)
    return piece


def ring():
    """The mouth ring: a thick crooked band with a broken bite, and the dark wall inside the mouth."""
    piece = Piece('ring', SCALE)
    # Around the band: outer foot, outer top, inner top, inner foot, then down the inside of the neck.
    sect = np.array([(-.24, -.84), (.24, -.74), (.30, -.40), (.28, -.05), (.18, .02), (-.02, .0), (-.12, -.10), (-.16, -.4), (-.20, -.9), (-.26, -1.6), (-.30, -2.4)])
    keep = np.r_[0, np.cumsum(np.linalg.norm(np.diff(sect, axis=0), axis=1))]
    keep /= keep[-1]

    def points(t, s, detail):
        off = np.stack([np.interp(s, keep, sect[:, k]) for k in (0, 1)], -1)
        f = np.clip(-off[..., 1] / HEIGHT, 0, 1)
        base = sample(P, t, np.maximum(f, .02))
        out = sample(NS, t, np.full_like(f, .03)) * np.array([1, 1, 0])
        out /= np.linalg.norm(out, axis=-1, keepdims=True)
        around = np.stack([np.cos(t) * 3, np.sin(t) * 3, 0 * t], -1)
        deg = np.degrees(t) % 360
        edge = fbm(around, .9, 3, 4.4) * .26 + fbm(around, 3.0, 2, 5.5) * .10
        jag = fbm(around, 2.2, 3, 15.5) * 7
        bite = smooth(300.5, 303.5, deg + jag * .5) * (1 - smooth(320, 327, deg + jag)) * (.80 + .16 * fbm(around, 2.8, 2, 25.5))
        bite -= .16 * np.exp(-((deg - 298.5) / 3.2) ** 2)  # the splinter left standing beside it
        bite += smooth(118, 124, deg + jag) * (1 - smooth(133, 142, deg + jag)) * .16
        top = smooth(-.75, -.05, off[..., 1])
        p = base + out * (off[..., :1] * (1 + .75 * fbm(around, .9, 3, 35.5)[..., None]))
        p[..., 2] = MOUTH_Z + off[..., 1] + (edge - bite) * np.where(s < keep[8], top, 0)
        if detail:
            band = (s < keep[8]).astype(float)
            q = p * np.array([1, 1, .45])
            crease = fbm(q, 2.0, 4, 45.5, ridged=True)
            p = p + out * (band * (.05 * crease + .03 * fbm(p, 6, 3, 55.5)) * np.where(s > keep[5], -1, 1))[..., None]
            return p, np.clip(bite * 2, 0, 1), crease, band
        return p

    ht, hs = np.meshgrid(np.linspace(0, 2 * math.pi, 901)[:-1], np.linspace(0, 1, 200))
    p, bite, crease, band = points(ht, hs, True)
    worn = np.exp(-((hs - keep[3]) / .035) ** 2) + np.exp(-((hs - keep[5]) / .03) ** 2) + .55 * np.exp(-((hs - keep[1]) / .03) ** 2) + .6 * bite * (hs < keep[7])
    col, rough = crust(p, np.clip(worn, 0, 1), crease)
    outward = np.stack([np.cos(ht), np.sin(ht), 0 * ht], -1)
    # The picture shows the front of the ring. Its left half goes around, back and forth.
    fold = np.radians(212 + 80 * np.abs((np.degrees(ht) - 292) / 80 % 2 - 1))
    seen = painted(points(fold, hs, True)[0], np.stack([np.cos(fold), np.sin(fold), 0 * fold], -1), [FRONT])
    front = smooth(255, 275, np.degrees(ht)) * (1 - smooth(325, 335, np.degrees(ht)))
    seen = mix(seen, painted(p, outward, [FRONT]), front)
    col = mix(col * .6, seen[..., 5:8] * 1.05, .85 * (hs < keep[4]))
    inside = smooth(keep[7], keep[9], hs)
    col = mix(col, np.array([.05, .018, .008]), inside)
    glow = .30 * smooth(keep[7], keep[9], hs) * np.clip(.5 + fbm(p, 1.4, 3, 65.5), 0, 1)
    v, faces, uv = tube(p, UV_RIM)
    # The rows of the ring start going up, against the other tubes, so its faces turn around.
    piece.high = (v, [q[::-1] for q in faces], uv, seam(p), attributes(*(seam(a) for a in (col, rough, np.sqrt(glow), 0 * glow + .3)), 1.0))
    ls = keep[[0, 1, 3, 5, 6, 8, 10]]
    # Extra columns at the bite, so its corners stay.
    deg = np.sort(np.r_[np.linspace(0, 360, 35)[:-1], 296, 299, 302, 305, 312, 320, 326])
    lt, lg = np.meshgrid(np.radians(deg), ls)
    v, faces, uv = tube(points(lt, lg, False), UV_RIM)
    piece.low = (v, [q[::-1] for q in faces], uv)
    uu = UV_RIM[0] + np.r_[deg / 360, 1.0] * (UV_RIM[2] - UV_RIM[0])
    vv = UV_RIM[3] - ls * (UV_RIM[3] - UV_RIM[1])
    piece.low[2][:, 0] = np.tile(uu, len(ls))
    piece.low[2][:, 1] = np.repeat(vv, len(uu))
    return piece


def liquid():
    """The surface of the contents in the mouth, and a short wall below it. The glass shows the rest itself."""
    piece = Piece('liquid', LIQUID)

    def build(count, fs):
        t, f = np.meshgrid(np.linspace(0, 2 * math.pi, count + 1)[:-1], fs)
        p = sample(P, t, f) - sample(NS, t, f) * np.array([1, 1, 0]) * .30
        top = p[:1]
        mid = top.mean(1, keepdims=True)
        return np.concatenate([mid + (top - mid) * k for k in (.02, .5)] + [p], 0)

    hp = build(240, np.linspace(LIQUID_TOP, .12, 30))
    red = np.clip(.70 + .5 * fbm(hp, .8, 3, 71.0), .3, 1)
    shape = hp.shape[:2]
    v, faces, uv = tube(hp, UV_LIQUID)
    # The upper rows take most of the atlas: the disk is what shows.
    span = lambda n: UV_LIQUID[3] - np.r_[0, .45, .9, np.linspace(.9, 1, n)[1:]] * (UV_LIQUID[3] - UV_LIQUID[1])
    uv[:, 1] = np.repeat(span(30), 241)
    piece.high = (v, faces, uv, seam(hp), attributes(seam(np.full(shape + (3,), .03)), seam(np.full(shape, .3)), seam(red), seam(.30 + .5 * (red - .5)), 1.0))
    piece.low = tube(build(24, np.array([LIQUID_TOP, .12])), UV_LIQUID)
    piece.low[2][:, 1] = np.repeat(span(2), 25)
    return piece


class Scale:
    """One plate. It grows from (t, f) along the surface, down (way 1) or up (way -1)."""

    def __init__(self, t, f, way, width, length, index, lift=.13, turn=0.0, thick=.12, spread=1.0, front=False):
        r = random.Random(SEED * 1000 + index)
        self.t, self.f, self.way, self.index, self.front = t, f, way, index, front
        self.w, self.l = width * (1 + spread * r.uniform(-.12, .14)), length * (1 + spread * r.uniform(-.14, .16))
        self.lift = lift * (1 + spread * r.uniform(-.3, .35))
        # The neck turns into the shoulder in a hollow, and the plates have to clear the straight lines across it.
        self.base = .11 if .28 < f < .5 else (.05 + .8 * max(f - .90, 0) if way < 0 else .02)
        self.thick = thick * r.uniform(.8, 1.3)
        self.turn = turn + spread * r.gauss(0, .07)
        self.skew = r.uniform(-.16, .16)
        self.bend = r.uniform(-.02, .03)
        self.ridge = r.uniform(.02, .06)
        self.roll = r.uniform(-.03, .03)
        self.waist = r.uniform(.30, .42)
        self.point = r.uniform(.95, 1.2)
        self.tip = r.choice([1, 1, 1, 1, .97, .92])  # a broken tip
        self.bites = [(r.choice((-1, 1)), r.uniform(.3, .9), r.uniform(.05, .10), r.uniform(.04, .12)) for _ in range(r.choice((0, 0, 1)))]
        self.tone = r.uniform(.72, 1.4)
        self.warm = r.uniform(-.1, .22)
        self.seed = r.uniform(0, 90)

    def half(self, v, side):
        s = np.clip((v - self.waist) / (1.0 - self.waist), 0, 1)
        w = (1 - s ** self.point) * (.86 + .14 * np.clip(v / .3, 0, 1)) * .5
        for b_side, at, size, deep in self.bites:
            w = w - (side == b_side) * deep * .5 * np.exp(-((v - at) / size) ** 4) * (w > .03)
        return np.maximum(w, .012) * self.w

    def where(self, x, y):
        """x across, y along the plate, in cm, to (theta, f) of the body."""
        c, s = math.cos(self.turn), math.sin(self.turn)
        x, y = x * c - y * s, x * s + y * c
        f = np.interp(np.interp(self.f, FS, ARC) + self.way * y, ARC, FS)
        base = sample(P, np.full_like(x, self.t), f)
        return self.t + x / np.maximum(np.hypot(base[..., 0], base[..., 1]), .8), f

    def place(self, x, y, h):
        """The same to space, h above the body."""
        t, f = self.where(x, y)
        return sample(P, t, f) + sample(NS, t, f) * h[..., None]

    def shape(self, a, v):
        """a -1 ~ 1 across, v 0 ~ 1 along: plate coordinates and height of the top face."""
        v = v * self.tip
        w = np.where(a < 0, self.half(v, -1), self.half(v, 1))
        x = a * w + self.skew * v ** 2 * self.w * .5
        y = v * self.l
        side = x / (self.w * .5)
        h = self.base + self.lift * v + self.bend * np.sin(v * math.pi) + self.ridge * (1 - np.abs(side)) * np.sin(np.clip(v, 0, 1) * math.pi) + self.roll * side * v
        return x, y, h

    def cell(self):
        cols, rows = SCALE_CELLS
        c, r = self.index % cols, self.index // cols
        assert r < rows, 'more scales than cells'
        u0, v0, u1, v1 = UV_SCALES
        return u0 + (c + .5) * (u1 - u0) / cols, v0 + (r + .5) * (v1 - v0) / rows, min((u1 - u0) / cols, (v1 - v0) / rows)

    def build(self, across, along, dense):
        a, v = np.meshgrid(np.linspace(-1, 1, across), np.linspace(0, 1, along))
        x, y, h = self.shape(a, v)
        cu, cv, size = self.cell()
        k = size * .84 / max(self.w * 1.12, self.l)

        def uv_of(px, py):
            return np.stack([cu + px * k, cv + (py - self.l * self.tip / 2) * k], -1)

        top_uv = uv_of(x, y)
        info = None
        if dense:
            rim = np.minimum(np.minimum((1 - np.abs(a)) * np.where(a < 0, self.half(v * self.tip, -1), self.half(v * self.tip, 1)), (1 - v) * self.l * self.tip), 9)
            q = np.stack([x + self.seed, y + self.seed * .7, 0 * x], -1)
            grow = fbm(q * np.array([3.2, .55, 1]), 1.0, 4, 2.0)
            rough_n, pits = fbm(q, 2.4, 4, 4.0), fbm(q, 6.5, 3, 6.0)
            steps = np.sin((y + .25 * rough_n + .18 * np.abs(x)) * 8.5) * .5
            chew = fbm(q, 3.4, 3, 9.0)
            h = h - .07 * (1 - smooth(0, .11, rim + .05 * chew)) + .045 * grow + .03 * rough_n + .014 * pits + .012 * steps * (1 - v)
            scar = smooth(.55, .8, fbm(q * np.array([1, .35, 1]) + 40, 2.6, 2, 3.0, ridged=True))
            h = h - .03 * scar
            info = (rim, grow, rough_n, pits, scar)
        top = self.place(x, y, h)
        # The skirt: both sides and the tip, down to the surface below.
        ring_i = [(r, 0) for r in range(along)] + [(along - 1, c) for c in range(1, across - 1)] + [(r, across - 1) for r in range(along - 1, -1, -1)]
        ri, ci = np.array(ring_i).T
        low_h = np.minimum(h[ri, ci] - self.thick, -.04)  # always down into the surface: nothing stands off it
        cxy = np.array([0, self.l * .45])
        inward = np.stack([x[ri, ci], y[ri, ci]], -1) - cxy
        inward /= np.maximum(np.linalg.norm(inward, axis=-1, keepdims=True), 1e-6)
        bx, by = x[ri, ci] - inward[:, 0] * .07, y[ri, ci] - inward[:, 1] * .07
        skirt = np.concatenate([self.place(x[ri, ci], y[ri, ci], h[ri, ci]), self.place(bx, by, low_h)])
        s_uv = np.concatenate([uv_of(x[ri, ci], y[ri, ci]), uv_of(x[ri, ci] + inward[:, 0] * self.l * .06, y[ri, ci] + inward[:, 1] * self.l * .06)])
        n = across * along
        m = len(ri)
        faces = [tuple(reversed(q)) for q in grid_faces(along, across, False)] if self.way > 0 else grid_faces(along, across, False)
        for i in range(m - 1):
            q = (n + i, n + i + 1, n + m + i + 1, n + m + i)
            faces.append(q if self.way > 0 else tuple(reversed(q)))
        verts = np.concatenate([top.reshape(-1, 3), skirt])
        uv = np.concatenate([top_uv.reshape(-1, 2), s_uv])
        # The way the faces wind depends on the growth; keep them outward.
        fa = np.array(faces[:(across - 1) * (along - 1)])
        nn = np.cross(verts[fa[:, 1]] - verts[fa[:, 0]], verts[fa[:, 2]] - verts[fa[:, 0]]).sum(0)
        if nn @ (sample(NS, np.array([self.t]), np.array([self.f]))[0]) < 0:
            faces = [tuple(reversed(q)) for q in faces]
        if not dense:
            return verts, faces, uv
        rim, grow, rough_n, pits, scar = info
        edge = np.clip(1.25 * (1 - smooth(.02, .20, rim + .06 * pits)) * (.25 + .85 * v) + .35 * smooth(.65, 1, v) + .5 * scar, 0, 1)
        q = np.stack([x + self.seed, y + self.seed * .7, 0 * x + self.seed * .3], -1)
        col, rough = crust(q, edge, grow * 1.4)
        col = col * self.tone * np.array([1 + self.warm, 1, 1 - self.warm])
        # A plate wears the horn of the picture. Where the picture sees it from the side, or not at all, it wears that of one in the middle.
        dx, dy, _ = self.donor.shape(a, v)
        t, f = self.donor.where(dx, dy)
        seen = painted(sample(P, t, f), sample(NS, t, f), [FRONT])[..., 5:8] * .92 * self.tone ** .8
        if self.front:
            normal = sample(NS, *self.where(x, y))
            seen = mix(seen, painted(top, normal, [FRONT])[..., 5:8], smooth(.50, .72, normal @ FRONT.toward))
        # Dark horn: what is dark in the picture gets darker, the worn places stay.
        grey = seen.mean(-1, keepdims=True)
        seen = seen * np.clip(grey / .055, .25, 1.6) ** .45 * (1.05, .95, .84)
        col = mix(col * .5, seen, .85)
        col = mix(col, WORN * 1.25, .85 * smooth(.40, .95, edge * (1 + .8 * pits)))
        col = mix(col, DARK * .35, .85 * (1 - smooth(.0, .34, v)))  # the shadow of the plates over it
        cols = np.concatenate([col.reshape(-1, 3), np.concatenate([col[ri, ci] * .9, DARK[None].repeat(m, 0) * .8])])
        roughs = np.concatenate([rough.reshape(-1), np.full(2 * m, .75)])
        z = np.zeros(len(verts))
        return verts, faces, uv, verts.copy(), attributes(cols, roughs, z, z, 1.0)


# The scales in front, where the concept has them: base and tip in its pixels, width in pixels, and for some a broken tip.
FRONT_NECK = [
    (374, 178, 371, 206, 24), (404, 180, 403, 236, 58), (460, 176, 465, 245, 90), (528, 180, 531, 273, 76), (575, 172, 575, 246, 82), (622, 172, 632, 236, 46),
    (386, 230, 383, 300, 34), (441, 203, 444, 302, 60), (482, 236, 471, 331, 84), (404, 228, 386, 351, 50), (604, 236, 610, 323, 50), (622, 210, 618, 292, 44),
    (424, 275, 404, 374, 46), (476, 288, 496, 378, 100), (566, 324, 578, 384, 74), (600, 310, 598, 372, 40), (396, 320, 392, 382, 36)]
FRONT_SHOULDER = [
    (441, 364, 368, 416, 58), (426, 368, 406, 442, 50), (558, 366, 600, 430, 88), (394, 408, 311, 497, 92), (366, 405, 288, 524, 44), (541, 394, 535, 446, 100),
    (600, 388, 652, 436, 54), (626, 420, 688, 486, 46), (488, 366, 467, 456, 96)]
FRONT_CUP = [
    (443, 954, 420, 922, 62), (532, 950, 543, 896, 84), (582, 938, 598, 905, 76), (360, 910, 334, 844, 42), (404, 934, 383, 868, 80), (486, 942, 483, 865, 110),
    (572, 922, 583, 842, 96), (608, 880, 611, 797, 72), (634, 888, 650, 836, 38)]


def scales():
    plates = []

    def add(deg, f, way, width, length, **k):
        plates.append(Scale(math.radians(deg % 360), f, way, width, length, len(plates), **k))

    def front(x0, y0, x1, y1, width, way, lift, wider=1.16, back=0.0, longer=1.04):
        x0, y0 = x0 - back * (x1 - x0), y0 - back * (y1 - y0)
        (t0, f0), (t1, f1) = _surface_at(x0, y0), _surface_at(x1, y1)
        a, b = _front_point(x0, y0), _front_point(x1, y1)
        middle = sample(P, np.array([(t0 + t1) / 2]), np.array([(f0 + f1) / 2]))[0]
        # A plate near the outline is seen from its side: it is as wide as the others.
        slant = float(sample(NS, np.array([(t0 + t1) / 2]), np.array([(f0 + f1) / 2]))[0] @ FRONT.toward)
        if slant < .55:
            width = max(width, min(width / max(slant, .3), 92))
        across = ((t1 - t0 + math.pi) % (2 * math.pi) - math.pi) * math.hypot(middle[0], middle[1])
        down = np.interp(f1, FS, ARC) - np.interp(f0, FS, ARC)
        add(math.degrees(t0), f0, way, wider * width / PIXELS, longer * max(np.linalg.norm(b - a), math.hypot(across, down)), turn=math.atan2(-across, abs(down)), lift=lift + .05, spread=.25, front=True)

    r = random.Random(11)
    behind = lambda deg, wide: -wide < (deg + 90) % 360 - 90 < 180 + wide

    def row(f, count, half, width, length, way, lift, wide=-12):
        for i in range(count):
            deg = 90 + (i + half) * 360 / count + r.uniform(-5, 5) * (.3 if .3 < f < .4 else 1)
            if behind(deg, wide):
                add(deg, f + r.uniform(-.008, .008), way, width * r.uniform(.96, 1.2), length * r.uniform(.96, 1.2), lift=lift + .04, turn=r.gauss(0, .12))

    # As large as in front: 8 around the neck, two layers on the shoulder.
    for i, f in enumerate((.050, .098, .146, .194, .242, .288)):
        row(f, 8, .5 * (i % 2), 2.7, 2.3, 1, .22, 1)
    for q in FRONT_NECK:
        front(*q, 1, .15)
    row(.325, 8, 0, 3.4, 2.9, 1, .08, -8)
    row(.346, 8, .5, 4.4, 3.2, 1, .06, 2)
    for q in FRONT_SHOULDER:
        front(*q, 1, .06, 1.32, .04, .96)
    row(.985, 7, 0, 2.9, 2.3, -1, .05)
    row(.958, 8, .5, 3.0, 2.4, -1, .05, 6)
    row(.925, 8, 0, 3.0, 2.6, -1, .06, 2)
    for q in FRONT_CUP:
        front(*q, -1, .05, 1.2, 0, 1.0)
    for i in range(5):
        add(270 + i * 72, .998, -1, 1.9, 1.7, lift=.05)
    out = []
    for s in plates:
        s.donor = r.choice([q for q in plates if q.front and q.way == s.way and abs(math.degrees(q.t) - 268) < 32])
        piece = Piece('scale_%02d' % s.index, SCALE)
        piece.high = s.build(41, 49, True)
        piece.low = s.build(3, 6, False)
        out.append(piece)
    return out


# --- Blender --------------------------------------------------------------------------------------------------------------------
def mesh_object(name, parts, offsets, dense):
    """One object from the pieces. offsets moves each piece; the attribute opos keeps where it belongs."""
    verts, faces, uvs, mats, attrs, base = [], [], [], [], {'col': [], 'aux': [], 'bmp': [], 'opos': []}, 0
    for piece, off in zip(parts, offsets):
        data = piece.high if dense else piece.low
        v, f, uv = data[:3]
        verts.append(np.asarray(v) + off)
        uvs.append(uv)
        faces.extend(tuple(i + base for i in q) for q in f)
        mats.extend([SLOTS.index(piece.slot)] * len(f))
        if dense:
            attrs['opos'].append(data[3])
            for k in ('col', 'aux', 'bmp'):
                attrs[k].append(data[4][k])
        base += len(v)
    verts, uvs = np.concatenate(verts), np.concatenate(uvs)
    me = bpy.data.meshes.new(name)
    me.from_pydata(verts.tolist(), [], faces)
    layer = me.uv_layers.new(name='UVMap')
    loops = np.empty(len(me.loops), int)
    me.loops.foreach_get('vertex_index', loops)
    layer.data.foreach_set('uv', uvs[loops].astype(np.float32).ravel())
    me.polygons.foreach_set('material_index', mats)
    me.polygons.foreach_set('use_smooth', [True] * len(me.polygons))
    if dense:
        for k, kind, prop in (('col', 'FLOAT_COLOR', 'color'), ('aux', 'FLOAT_COLOR', 'color'), ('bmp', 'FLOAT', 'value'), ('opos', 'FLOAT_VECTOR', 'vector')):
            me.attributes.new(k, kind, 'POINT').data.foreach_set(prop, np.concatenate(attrs[k]).astype(np.float32).ravel())
    ob = bpy.data.objects.new(name, me)
    bpy.context.collection.objects.link(ob)
    return ob


def smooth_seams(ob, parts):
    """The doubled seam columns get the same normal on both sides."""
    me = ob.data
    normals = np.empty(len(me.vertices) * 3, np.float32)
    me.vertices.foreach_get('normal', normals)
    normals = normals.reshape(-1, 3)
    base = 0
    for piece in parts:
        v = piece.low[0]
        if not piece.name.startswith('scale'):
            cols = int(np.argmax(np.diff(piece.low[2][:, 0]) < -1e-6)) + 1
            idx = np.arange(base, base + len(v)).reshape(-1, cols)
            s = normals[idx[:, 0]] + normals[idx[:, -1]]
            s /= np.maximum(np.linalg.norm(s, axis=1, keepdims=True), 1e-6)
            normals[idx[:, 0]] = normals[idx[:, -1]] = s
        base += len(v)
    me.normals_split_custom_set_from_vertices(normals.tolist())


def dense_material(mode):
    m = bpy.data.materials.new('bake_' + mode)
    m.use_nodes = True
    t = m.node_tree
    t.nodes.clear()
    out = t.nodes.new('ShaderNodeOutputMaterial')

    def attr(name):
        a = t.nodes.new('ShaderNodeAttribute')
        a.attribute_name = name
        return a

    def noise(scale, detail):
        n = t.nodes.new('ShaderNodeTexNoise')
        n.inputs['Scale'].default_value, n.inputs['Detail'].default_value, n.inputs['Roughness'].default_value = scale, detail, .65
        t.links.new(attr('opos').outputs['Vector'], n.inputs['Vector'])
        return n

    if mode == 'normal':
        sh = t.nodes.new('ShaderNodeBsdfDiffuse')
        bump = t.nodes.new('ShaderNodeBump')
        bump.inputs['Distance'].default_value = .035
        t.links.new(noise(6.0, 8).outputs['Fac'], bump.inputs['Height'])
        t.links.new(attr('bmp').outputs['Fac'], bump.inputs['Strength'])
        t.links.new(bump.outputs['Normal'], sh.inputs['Normal'])
        t.links.new(sh.outputs[0], out.inputs['Surface'])
        return m
    em = t.nodes.new('ShaderNodeEmission')
    t.links.new(em.outputs[0], out.inputs['Surface'])
    if mode == 'aux':
        t.links.new(attr('aux').outputs['Color'], em.inputs['Color'])
        return m
    # Grain finer than the vertices.
    ramp = t.nodes.new('ShaderNodeMapRange')
    for k, v in (('From Min', .3), ('From Max', .7), ('To Min', .62), ('To Max', 1.42)):
        ramp.inputs[k].default_value = v
    t.links.new(noise(9.0, 8).outputs['Fac'], ramp.inputs['Value'])
    mul = t.nodes.new('ShaderNodeVectorMath')
    mul.operation = 'SCALE'
    t.links.new(attr('col').outputs['Color'], mul.inputs[0])
    t.links.new(ramp.outputs[0], mul.inputs['Scale'])
    t.links.new(mul.outputs[0], em.inputs['Color'])
    return m


def bake(low, high, mode, colorspace='Non-Color'):
    image = bpy.data.images.new('bake_' + mode, SIZE, SIZE, float_buffer=True, alpha=False)
    image.colorspace_settings.name = colorspace
    target = bpy.data.materials.new('target_' + mode)
    target.use_nodes = True
    node = target.node_tree.nodes.new('ShaderNodeTexImage')
    node.image = image
    target.node_tree.nodes.active = node
    low.data.materials.clear()
    for _ in SLOTS:
        low.data.materials.append(target)
    scene = bpy.context.scene
    b = scene.render.bake
    b.margin = 12
    b.use_selected_to_active = high is not None
    bpy.ops.object.select_all(action='DESELECT')
    if high:
        m = dense_material(mode)
        high.data.materials.clear()
        for _ in SLOTS:
            high.data.materials.append(m)
        high.select_set(True)
        b.cage_extrusion = .30
        b.max_ray_distance = .75
    low.select_set(True)
    bpy.context.view_layer.objects.active = low
    scene.cycles.samples = 96 if mode == 'ao' else (16 if mode == 'normal' else 4)
    if mode == 'normal':
        b.normal_g = 'NEG_Y'
    bpy.ops.object.bake(type={'normal': 'NORMAL', 'ao': 'AO'}.get(mode, 'EMIT'))
    px = np.empty(SIZE * SIZE * 4, np.float32)
    image.pixels.foreach_get(px)
    return px.reshape(SIZE, SIZE, 4)


def save(name, rgba, srgb):
    im = bpy.data.images.new(name, SIZE, SIZE, alpha=True, float_buffer=False)
    im.colorspace_settings.name = 'sRGB' if srgb else 'Non-Color'
    im.alpha_mode = 'CHANNEL_PACKED'
    if srgb:
        c = np.clip(rgba[..., :3], 0, 1)
        rgba = np.concatenate([np.where(c <= .0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - .055), rgba[..., 3:]], -1)
    im.pixels.foreach_set(np.clip(rgba, 0, 1).astype(np.float32).ravel())
    im.filepath_raw = os.path.join(OUT, name + '.png')
    im.file_format = 'PNG'
    im.save()


def main():
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.render.engine = 'CYCLES'
    scene.cycles.use_denoising = False
    scene.world = bpy.data.worlds.new('w')
    scene.world.light_settings.distance = 1.6
    prefs = bpy.context.preferences.addons['cycles'].preferences
    try:
        prefs.compute_device_type = 'OPTIX'
        prefs.get_devices()
        for d in prefs.devices:
            d.use = True
        scene.cycles.device = 'GPU'
    except Exception as e:
        print('CPU bake', e)

    parts = [ring(), core()] + scales() + [glass(), liquid()]
    spread = [np.array([(i % 12) * 14.0, (i // 12) * 14.0, 0.0]) for i in range(len(parts))]
    zero = [np.zeros(3)] * len(parts)
    low = mesh_object('SM_Player_Flask', parts, zero, False)
    smooth_seams(low, parts)
    apart = mesh_object('low_apart', parts, spread, False)
    smooth_seams(apart, parts)
    high = mesh_object('high_apart', parts, spread, True)
    triangles = {}
    low.data.calc_loop_triangles()
    for tri in low.data.loop_triangles:
        triangles[SLOTS[tri.material_index]] = triangles.get(SLOTS[tri.material_index], 0) + 1
    print('FLASK triangles', triangles, sum(triangles.values()), 'scales', len(parts) - 4)
    print('FLASK bounds', [round(v, 3) for v in np.array([v.co for v in low.data.vertices]).min(0)], [round(v, 3) for v in np.array([v.co for v in low.data.vertices]).max(0)])

    low.hide_render = True
    normal = bake(apart, high, 'normal')
    color = bake(apart, high, 'col')
    aux = bake(apart, high, 'aux')
    apart.hide_render = high.hide_render = True
    low.hide_render = False
    ao = bake(low, None, 'ao')
    shade = np.clip(ao[..., 0], 0, 1)
    shade[:int(UV_LIQUID[3] * SIZE), :int(UV_LIQUID[2] * SIZE)] = 1
    # Dirt settles where little light gets in.
    dirt = (.22 + .78 * shade ** 1.3)[..., None]
    base = color[..., :3] * dirt
    save('T_Player_Flask_BaseColor', np.concatenate([base, aux[..., 2:3]], -1), True)
    save('T_Player_Flask_Normal', np.concatenate([normal[..., :3], np.ones((SIZE, SIZE, 1))], -1), False)
    save('T_Player_Flask_Masks', np.stack([shade, aux[..., 0], aux[..., 1], np.ones((SIZE, SIZE))], -1), False)

    low.data.materials.clear()  # this also resets the slot of every face
    for s in SLOTS:
        low.data.materials.append(bpy.data.materials.new(s))
    low.data.polygons.foreach_set('material_index', [SLOTS.index(p.slot) for p in parts for _ in p.low[1]])
    low.data.transform(__import__('mathutils').Matrix.Scale(.01, 4))
    bpy.ops.object.select_all(action='DESELECT')
    low.select_set(True)
    bpy.context.view_layer.objects.active = low
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, 'SM_Player_Flask.fbx'), use_selection=True, object_types={'MESH'}, mesh_smooth_type='FACE',
                             use_tspace=False, use_mesh_modifiers=False, add_leaf_bones=False, bake_anim=False)
    print('FLASK done', OUT)


main()
