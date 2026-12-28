# Computes the textures of the dragon's skin (Q-108). Step 2 of 3, see build_dragon_skin.py. Run with system Python (numpy, scipy, Pillow):
#   python SourceArt/Authoring/DragonSkin/make_dragon_skin_textures.py
# Reads what export_dragon_skin() wrote to context/out/build_dragon_skin/ and writes the pictures next to it. The same input gives the same
# bytes: every random number has a fixed seed.
#   T_Dragon_<part>_C        color. The painted scales do not lie on the sculpted ones, so they are blurred away and the grooves of the
#                            normal map are drawn in their place. Then the parts are told apart: the hue of the paint comes back stronger,
#                            the horns turn to bright bone and the blotches of the wings return (Q-118). The mean brightness stays.
#   T_Dragon_<part>_N        normal map. X comes from the alpha of the original (Q-107). Flat areas are raised a little.
#   T_Dragon_<part>_Surface  R occlusion of the grooves, G roughness, B specular scale (0.5 leaves it as it is), A bone: the horns and spikes
#                            that Horn Brightness changes. R of _Parts also has the teeth and the claws, and misses half of the horns.
#   T_Dragon_<part>_Parts    R horn and claws, G thick scales, B flesh and belly, A thin membrane.
#   T_Dragon_<part>_Stains   R ash, G wet, B rust.
#   T_Dragon_Body_E          the glow of the original, without the gray haze over the head and fainter in the grooves. None on the eyes: the
#                            gray there lay over the pupil and the iris, and the material makes their glow from the color (Q-113).
#   T_Dragon_Detail_*        tiles for close range. R and G normal, B height. None of them has scales: a tile of scales repeats (Q-130).
# The skin differs by the part of the body (Q-130). The cheeks and the back of the jaw get large scales where the original paints
# them, the sides of the neck get more of the same kind, the snout gets wrinkles, and the rest stays smooth. They are in _C, _N and _Surface.
import json
import pathlib
import sys

import numpy as np
from PIL import Image
from scipy import ndimage
from scipy.spatial import cKDTree

FOLDER = pathlib.Path(__file__).resolve().parents[3] / 'context/out/build_dragon_skin'
PARTS = ('Body', 'Wing')    # material slots 0 and 1
SIZE, COLOR_SIZE, MASK_SIZE, TILE_SIZE = 2048, 4096, 1024, 1024
LUMINANCE = np.array([0.2126, 0.7152, 0.0722], np.float32)
MAX_THICKNESS = 200.0       # cm
DETAIL_MEAN = 0.55          # mean height of the tiles. The same number is in build_dragon_skin.py.
# The stains are mixed in the material. SKIN_COLOR_CODE in build_dragon_skin.py must say the same. Here they only keep the mean brightness.
ASH, WET, RUST = ((1.05, 1.0, 0.93), 1.5, 0.034, 0.85), ((0.55, 0.50, 0.48), 0.85), ((1.5, 0.85, 0.55), 0.8)
# The material lifts what is darker than the first value with the second one, Skin Dark Curve.
DARK, DARK_CURVE = 0.2, 0.75
# The user chose the light one of three drafts (Q-118).
HUE_STRENGTH, HORN_GAIN, SHOULDER_GAIN, BLOTCHES = 1.2, 2.1, 1.275, 0.4
BRIGHTEST_BONE = 0.42       # linear. Brighter horns burn out in the sun of the arena.
MOUTH_SHELL = 436           # triangles in the lining of the mouth
# How strong the large scales and the wrinkles are (Q-130). relief: depth of the grooves in texels of the normal map. groove: how dark they are.
# line: the pale lines in the grooves, as the original paints them on the head. tone: how much a scale differs from the next one.
# wrinkle, fold: depth and darkness of the wrinkles of the snout.
SCALE_LOOKS = {'soft': {'relief': 2.8, 'groove': 0.50, 'line': 0.36, 'tone': 0.38, 'wrinkle': 3.5, 'fold': 0.40},
               'clear': {'relief': 4.0, 'groove': 0.65, 'line': 0.60, 'tone': 0.55, 'wrinkle': 7.0, 'fold': 0.75}}
SCALE_LOOK = 'clear'
SCALE_RADIUS = {'head': (5.5, 9.0), 'neck': (6.5, 17.0)}     # cm, the space around the middle of a scale. It changes slowly over the body.


def smooth(edge0, edge1, x):
    t = np.clip((x - edge0) / (edge1 - edge0), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    return a + (b - a) * t


def blur(image, sigma, **more):
    return ndimage.gaussian_filter(image.astype(np.float32), sigma, **more)


def blur_color(color, sigma):
    return np.dstack([blur(color[..., i], sigma) for i in range(3)])


def resize(image, size, how=Image.BICUBIC):
    return np.asarray(Image.fromarray(image.astype(np.float32)).resize((size, size), how))


def to_linear(c):
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4).astype(np.float32)


def to_srgb(c):
    c = np.clip(c, 1e-9, 1)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)


def save(name, *channels):
    pixels = np.dstack([np.clip(np.round(c * 255), 0, 255).astype(np.uint8) for c in channels])
    Image.fromarray(pixels).save(FOLDER / (name + '.png'))


class Noise:
    # Value noise of a position in cm, so it does not break at the seams of the UVs. 0 to 1.
    def __init__(self, seed):
        self.grid = np.random.RandomState(seed).rand(64, 64, 64).astype(np.float32)

    def __call__(self, position, period, octaves=3):
        total, weight = 0, 0.5
        for k in range(octaves):
            at = [(position[..., i] / period * 2 ** k + 17 * k) % 64 for i in range(3)]
            total = total + weight * ndimage.map_coordinates(self.grid, at, order=1, mode='grid-wrap')
            weight *= 0.5
        return total / (1 - 0.5 ** octaves)


class Mesh:
    def __init__(self):
        data = json.loads((FOLDER / 'mesh.json').read_text())
        # Welded by position: the export splits vertices at the seams of the UVs.
        corners, self.triangles = np.array(data['vertices'], np.float32), np.array(data['triangles'])
        _, first, weld = np.unique(corners.round(1), axis=0, return_index=True, return_inverse=True)
        self.positions, self.triangles = corners[first], weld.ravel()[self.triangles]
        self.uvs, self.slots = np.array(data['uvs'], np.float64), np.array(data['materials'])
        self.bones, self.bone = data['bones'], np.array(data['bone'])[first]
        p = self.positions[self.triangles]
        face = np.cross(p[:, 2] - p[:, 0], p[:, 1] - p[:, 0])
        normals = np.zeros_like(self.positions)
        for i in range(3):
            np.add.at(normals, self.triangles[:, i], face)
        self.normals = normals / np.maximum(np.linalg.norm(normals, axis=1, keepdims=True), 1e-6)
        self.shell_sizes = self._shell_sizes()
        # Thickness: the distance to the nearest vertex that faces the other way.
        distance, near = cKDTree(self.positions).query(self.positions, k=48)
        opposite = (self.normals[:, None] * self.normals[near]).sum(2) < -0.3
        self.thickness = np.minimum(np.where(opposite, distance, 1e9).min(1), MAX_THICKNESS)

    def _shell_sizes(self):
        # Triangles in the connected piece of each triangle. Teeth, eyes and spikes are small pieces.
        root = np.arange(len(self.positions))
        while True:
            lowest, new = root[self.triangles].min(1), root.copy()
            for i in range(3):
                np.minimum.at(new, self.triangles[:, i], lowest)
            new = new[new]
            if (new == root).all():
                break
            root = new
        shell = root[self.triangles[:, 0]]
        return np.bincount(shell)[shell]

    def of_bones(self, *prefixes):
        # Per triangle: whether its first vertex follows one of these bones.
        wanted = [i for i, name in enumerate(self.bones) if name.startswith(prefixes)]
        return np.isin(self.bone[self.triangles[:, 0]], wanted)

    def draw(self, slot, values):
        # The vertex values and the triangle under every texel. Texels outside the islands take the nearest one inside.
        image = np.zeros((SIZE, SIZE, values.shape[1]), np.float32)
        owner = np.full((SIZE, SIZE), -1, np.int32)
        for i in np.nonzero(self.slots == slot)[0]:
            uv = self.uvs[i] - np.floor(self.uvs[i].mean(0))
            x, y = uv[:, 0] * SIZE - 0.5, uv[:, 1] * SIZE - 0.5
            x0, x1 = max(int(x.min()), 0), min(int(x.max()) + 2, SIZE)
            y0, y1 = max(int(y.min()), 0), min(int(y.max()) + 2, SIZE)
            area = (y[1] - y[2]) * (x[0] - x[2]) + (x[2] - x[1]) * (y[0] - y[2])
            if x1 <= x0 or y1 <= y0 or abs(area) < 1e-6:
                continue
            tx, ty = np.meshgrid(np.arange(x0, x1), np.arange(y0, y1))
            a = ((y[1] - y[2]) * (tx - x[2]) + (x[2] - x[1]) * (ty - y[2])) / area
            b = ((y[2] - y[0]) * (tx - x[2]) + (x[0] - x[2]) * (ty - y[2])) / area
            c = 1 - a - b
            inside = (a > -0.02) & (b > -0.02) & (c > -0.02)
            v = values[self.triangles[i]]
            image[y0:y1, x0:x1][inside] = (a[..., None] * v[0] + b[..., None] * v[1] + c[..., None] * v[2])[inside]
            owner[y0:y1, x0:x1][inside] = i
        row, column = ndimage.distance_transform_edt(owner < 0, return_distances=False, return_indices=True)
        return image[row, column], owner[row, column], owner >= 0


def read_slopes(part):
    # The original keeps X in alpha and Y in green.
    pixels = np.asarray(Image.open(FOLDER / ('T_Dragon_%s_NM.tga' % part)).convert('RGBA').resize((SIZE, SIZE))).astype(np.float32) / 127.5 - 1
    x, y = pixels[..., 3], pixels[..., 1]
    z = np.sqrt(np.clip(1 - x * x - y * y, 0.06, 1))
    return -x / z, -y / z


def integrate(slope_x, slope_y, covered):
    # The height whose slopes fit best (Frankot and Chellappa).
    edge = covered * blur(covered, 1.5)
    fx = np.fft.fftfreq(SIZE) * 2 * np.pi
    fy = fx[:, None]
    square = fx ** 2 + fy ** 2
    square[0, 0] = 1
    spectrum = (-1j * fx * np.fft.fft2(slope_x * edge) - 1j * fy * np.fft.fft2(slope_y * edge)) / square
    return np.real(np.fft.ifft2(spectrum)).astype(np.float32)


def painted_scales(luminance):
    # The net of pale lines that the original paints on the head. Returns the lines and the middle of every scale between them.
    light = blur(luminance, 1.2)
    around = blur(light, 14)
    line = smooth(0.05, 0.50, (light - around) / (around + 0.002)) > 0.35
    pieces, _ = ndimage.label(line, np.ones((3, 3)))
    sizes = np.bincount(pieces.ravel())
    sizes[0] = 0
    net = sizes[pieces] > 240       # the net hangs together, the speckles of the paint do not
    inside = blur(ndimage.distance_transform_edt(~net), 1.5)
    return net, (inside > 4) & (inside < 24) & (inside == ndimage.maximum_filter(inside, 17))


def grow_scales(position, region, radius, middles, seed):
    # Scales of uneven size: every texel belongs to the nearest of a set of points. The middles come first. The rest fill the region, as far from
    # each other as radius says. Returns the distance to the edge of the scale in cm and a random number for the scale.
    random = np.random.RandomState(seed)
    inside = np.argwhere(region > 0.02)
    first = np.argwhere(middles & (region > 0.02))
    picked = tuple(np.concatenate([first, inside[random.choice(len(inside), 60000)]]).T)
    points = np.zeros((0, 3), np.float32)
    for i, (at, space) in enumerate(zip(position[picked], radius[picked])):
        space = 4.0 if i < len(first) else space
        if not len(points) or ((points - at) ** 2).sum(1).min() > space * space:
            points = np.concatenate([points, at[None]])
    where = region > 0
    bend = np.stack([Noise(seed + 2 + i)(position[where], 9, 2) for i in range(3)], -1) - 0.5
    distance, near = cKDTree(points).query(position[where] + bend * 3, k=5)
    apart = np.linalg.norm(points[near[:, 1:]] - points[near[:, :1]], axis=2)
    border, own = np.full_like(region, 99), np.full_like(region, 0.5)
    border[where] = ((distance[:, 1:] ** 2 - distance[:, :1] ** 2) / (2 * np.maximum(apart, 0.1))).min(1)
    own[where] = random.rand(len(points))[near[:, 0]]
    return border, own


def cheek_spikes(mesh, across, ahead, high):
    # 1 on the spikes of the cheeks and the jaw. Their tips are the vertices whose edges all run the same way, forward into the head.
    edges = np.unique(np.sort(np.concatenate([mesh.triangles[:, [i, (i + 1) % 3]] for i in range(3)]), 1), axis=0)
    edges = edges[edges[:, 0] != edges[:, 1]]
    run = mesh.positions[edges[:, 1]] - mesh.positions[edges[:, 0]]
    length = np.linalg.norm(run, axis=1)
    total, reach, count = np.zeros_like(mesh.positions), np.zeros(len(mesh.positions)), np.zeros(len(mesh.positions))
    for end, sign in ((0, 1), (1, -1)):
        np.add.at(total, edges[:, end], sign * run / length[:, None])
        np.add.at(reach, edges[:, end], length)
        np.add.at(count, edges[:, end], 1)
    mean = total / np.maximum(count, 1)[:, None]
    sharp = np.linalg.norm(mean, axis=1)
    x, y, z = mesh.positions.T
    spikes = np.zeros_like(high)
    for i in np.nonzero((sharp > 0.86) & (mean[:, 1] > 0.6 * sharp) & (x > 0) & (y > 1080) & (y < 1400) & (z > 230) & (z < 400))[0]:
        axis, size = mean[i] / sharp[i], 3 * reach[i] / count[i]
        offset = np.dstack([across, ahead, high]) - mesh.positions[i]
        along = offset @ axis
        beside = np.linalg.norm(offset - along[..., None] * axis, axis=2) / np.maximum(along + 6, 0.1)
        spikes = np.maximum(spikes, smooth(size, size * 0.6, along) * smooth(0.75, 0.5, beside) * (along > -6))
    return spikes


def wrinkles(position, seed):
    # Folds that run along the snout. 0 in a fold, 1 between them.
    bend = (Noise(seed)(position, 26, 2) - 0.5)[..., None] * np.array([9, 0, 9], np.float32)
    at = (position + bend) / np.array([1, 5, 1], np.float32)
    return smooth(0, 0.20, np.abs(Noise(seed + 1)(at, 7.5, 2) - 0.5) * 2) * 0.65 + smooth(0, 0.24, np.abs(Noise(seed + 2)(at, 3.6, 2) - 0.5) * 2) * 0.35


def stain(color, ash, wet, rust):
    grey = (color * LUMINANCE).sum(2, keepdims=True)
    color = mix(color, grey * np.array(ASH[0], np.float32) * ASH[1] + ASH[2], ash[..., None] * ASH[3])
    color = mix(color, color * np.array(WET[0], np.float32), wet[..., None] * WET[1])
    return mix(color, color * np.array(RUST[0], np.float32), rust[..., None] * RUST[1])


def luminance_of(color):
    return (color * LUMINANCE).sum(-1)


def hue(*srgb):
    # A color of luminance 1.
    color = to_linear(np.array(srgb, np.float32) / 255)
    return color / luminance_of(color)


def recolor(mesh, triangle, painted, paint, position, up, horn, scale, membrane, stains, covered, slot):
    # Keeps the light and dark of painted and gives it the hue of paint, the original. Works at SIZE and scales the finer picture by the result.
    # Returns the color and the bone, without the teeth and the eyes.
    before = np.dstack([resize(painted[..., i], SIZE, Image.BOX) for i in range(3)])
    paint_light, soft_paint = luminance_of(paint), blur_color(paint, 4)
    light = luminance_of(soft_paint)
    warm = (soft_paint[..., 0] - soft_paint[..., 2]) / (light + 0.004)
    ivory = smooth(0.022, 0.075, soft_paint[..., 0]) * smooth(0.35, 0.75, warm)
    nothing = np.zeros((SIZE, SIZE), np.float32)

    def on(*bones):
        return mesh.of_bones(*bones)[triangle]

    def region(sigma, *bones):
        return blur(on(*bones), sigma)
    if slot == 0:
        shell = mesh.shell_sizes[triangle]
        loose, head = shell <= 1000, on('Head', 'Jaw')
        eye = on('Eye_l', 'Eye_r') & loose
        across, down = np.meshgrid(np.arange(SIZE) / SIZE, np.arange(SIZE) / SIZE)
        lip = blur((across > 0.095) & (across < 0.17) & (down > 0.18) & (down < 0.27), 2)
        whole = eye | on('Tongue') | (loose & head) | (shell == MOUTH_SHELL)
        kept = np.maximum.reduce([np.clip(blur(whole, 1.2) * 1.6, 0, 1), whole, lip])
        # The paint of the horns is dark at their roots, so close to the head less ivory is enough. Not around the eyes.
        from_eye = np.linalg.norm(np.abs(position) - np.abs(position[eye]).mean(0), axis=2)
        away = smooth(14, 26, from_eye)
        roots = smooth(0.009, 0.032, soft_paint[..., 0]) * smooth(0.25, 0.6, warm) * on('Head') * away * (position[..., 2] > 300)
        bone = np.maximum(ivory * region(3, 'Head', 'Jaw', 'Neck') * np.where(head, away, 1), blur(roots, 2)) * (1 - lip)
        bone = np.maximum(bone, ivory * region(3, 'Spine_03', 'Neck_01'))
        shoulder = ivory * region(3, 'Clavicle', 'Upperarm', 'Chest', 'UpperChest', 'Wing_Clavicle', 'Wing_01', 'Lowerarm') * (1 - bone)
        claw = horn * (light < 0.02)
        snout = region(10, 'Head', 'Jaw') * (1 - bone)
        neck = region(18, 'Neck', 'Spine_03') * smooth(-0.75, 0, up) * (1 - bone)
        limb = region(12, 'Upperarm', 'Lowerarm', 'Hand', 'Carpals', 'Meta', 'Middle', 'Index', 'Thumb', 'Tarsus', 'Calf', 'Ball', 'Toe', 'Thigh', 'Clavicle')
        limb = limb * (1 - shoulder) * (1 - claw) * (1 - bone) * np.where(on('Thigh'), 0.5, 1)
        pink = nothing
    else:
        kept = claw = snout = neck = limb = nothing
        bone = horn
        shoulder = ivory * region(3, 'Wing_01', 'Wing_Clav', 'Upperarm', 'Clavicle') * (1 - bone)
        pink = np.clip(membrane + 0.35 * scale, 0, 1) * (1 - bone) * (1 - shoulder)

    tone = soft_paint / (light[..., None] + 0.0015)
    tone = tone / np.maximum(luminance_of(tone), 0.2)[..., None]
    tone = np.clip(1 + (tone - 1) * HUE_STRENGTH, 0.12, 5)
    tone[..., 1] = np.minimum(tone[..., 1], (tone[..., 0] + tone[..., 2]) / 2 + 0.03)   # never green
    for target, share in ((hue(92, 58, 76), 0.055 * neck), (hue(148, 84, 78), 0.07 * limb), (hue(56, 60, 76), 0.09 * snout), (hue(180, 114, 82), 0.07 * shoulder),
                          (hue(156, 137, 138), 0.15 * pink), (hue(226, 203, 172), bone), (1, claw)):
        tone = mix(tone, target, np.clip(share, 0, 1)[..., None])
    tone = tone / luminance_of(tone)[..., None]

    def around(image, sigma):
        return blur(image * covered, sigma) / np.maximum(blur(covered, sigma), 0.05)
    blotch = np.clip(around(light, 5) / (around(paint_light, 190) + 1e-4), 0.55, 1.7) ** BLOTCHES
    gain = (1 + (HORN_GAIN - 1) * bone + (SHOULDER_GAIN - 1) * shoulder) * mix(1, blotch, membrane)
    after = tone * (luminance_of(before) * gain)[..., None]
    after = after * np.minimum(1, BRIGHTEST_BONE / np.maximum(luminance_of(after), 1e-4))[..., None]
    after = mix(after, before, kept[..., None])

    def seen(color):
        value = np.maximum(luminance_of(stain(color, *stains))[covered], 1e-4)
        return (value * np.maximum(1, (value / DARK) ** (DARK_CURVE - 1))).mean()
    # The skin gives back the light that the horns took.
    rest, wanted = ((1 - bone) * (1 - kept))[..., None], seen(before)
    for _ in range(4):
        after = after * mix(1, (wanted / seen(after)) ** 1.3, rest)

    def full(image):
        return resize(image, COLOR_SIZE, Image.BILINEAR)[..., None]
    light_after = luminance_of(after)
    ratio = np.clip(full(light_after / np.maximum(luminance_of(before), 1e-5)), 0, 6)
    tone = np.dstack([full(after[..., i] / np.maximum(light_after, 1e-5)) for i in range(3)])
    return mix(tone * luminance_of(painted)[..., None] * ratio, painted, full(kept)), bone * (1 - kept)


def make_part(mesh, slot, part):
    field, triangle, covered = mesh.draw(slot, np.c_[mesh.positions, mesh.normals, mesh.thickness])
    # Mirrored: the user chose the stains from pictures made with the left and the right this way around.
    position, up, thickness = field[..., :3] * np.array([1, -1, 1], np.float32), field[..., 5], field[..., 6]
    slope_x, slope_y = read_slopes(part)
    height = integrate(slope_x, slope_y, covered)

    # Relief against the surroundings, at three sizes. Below 0 is a groove, above 0 a bump.
    def relief(sigma):
        r = height - blur(height * covered, sigma) / np.maximum(blur(covered, sigma), 0.05)
        return np.clip(r / (r[covered].std() + 1e-6), -3, 3)
    fine, middle, large = relief(3), relief(9), relief(26)
    # Flat skin: little relief around the texel.
    energy = np.sqrt(blur(middle ** 2 * covered, 22) / np.maximum(blur(covered, 22), 0.05))

    color = to_linear(np.asarray(Image.open(FOLDER / ('T_Dragon_%s.tga' % part)).convert('RGB').resize((COLOR_SIZE, COLOR_SIZE))).astype(np.float32) / 255)
    small = np.dstack([resize(color[..., i], SIZE, Image.BOX) for i in range(3)])
    luminance = (small * LUMINANCE).sum(2)

    # The parts. They cannot be told apart by color alone, so bones, loose pieces and the thickness help.
    def on(triangles):
        return triangles[triangle]
    loose = mesh.shell_sizes <= 1000
    eye, tongue = on(mesh.of_bones('Eye_l', 'Eye_r') & loose), on(mesh.of_bones('Tongue'))
    soft = ~(eye | tongue)
    ivory = smooth(0.05, 0.16, blur(small[..., 0], 2)) * smooth(0.012, 0.05, blur(small[..., 0] - small[..., 2], 2))
    if slot == 0:
        digits = ('Hand', 'Carpals', 'MetaCarpals', 'Middle', 'Index', 'Thumb', 'Tarsus', 'MetaTarsus', 'Ball', 'Toe')
        claw = on(mesh.of_bones(*digits)) * smooth(0.013, 0.004, blur(luminance, 2.5))
        head = blur(on(mesh.of_bones('Head', 'Jaw')) & soft, 6)
        horn = np.maximum.reduce([(on(loose) & soft).astype(np.float32), claw, (head > 0.5) * ivory])
        membrane = on(mesh.of_bones('Fin', 'Tail')) * smooth(60, 18, thickness)
    else:
        claw, head, horn = np.zeros((SIZE, SIZE), np.float32), np.zeros((SIZE, SIZE), np.float32), ivory
        membrane = smooth(66, 34, blur(thickness, 3))
    horn = blur(horn, 1.2) * soft
    membrane = blur(membrane, 3) * (1 - horn) * soft
    down, pale = smooth(0.25, -0.45, blur(up, 6)), smooth(0.02, 0.06, blur(luminance, 14))
    pink = smooth(0.02, 0.10, blur((small[..., 0] - small[..., 1]) / (luminance + 0.004), 4) * 0.25)
    flesh = np.maximum(down * pale, pink * 0.6) * (1 - 0.8 * head) * (1 - horn) * (1 - membrane) * soft
    scale = np.clip(1 - flesh - horn - membrane, 0, 1) * soft
    flat = smooth(0.85, 0.35, energy) * blur(scale * (1 - head), 8) * soft

    # A membrane shows only its fine grooves, or the skin beside its bones turns into thick black lines.
    bumps = fine * 0.35 + middle * 0.4 + large * 0.45
    bumps = mix(bumps, (fine * 0.55 + middle * 0.45) * 0.8, np.clip(membrane * 1.2, 0, 1))
    worn = smooth(0.6, 2.4, fine * 0.6 + middle * 0.5) * (1 - membrane * 0.6)
    peak, gap = smooth(-0.2, 1.6, bumps), smooth(0.1, -1.5, bumps) * (1 - 0.35 * membrane)
    patches, broad = Noise(3)(position, 22), Noise(5)(position, 140)

    # Rough in the grooves, worn smooth on the bumps, and a base of its own for every part.
    weight = np.maximum(horn + scale + flesh + membrane, 0.2)
    rough = (horn * mix(0.44, 0.26, peak) + scale * mix(0.62, 0.26, peak) + flesh * mix(0.60, 0.46, peak) + membrane * mix(0.68, 0.54, peak)) / weight
    rough = np.where(claw > 0.5, mix(0.32, 0.15, peak), rough)
    rough += gap * 0.27 * (1 - 0.4 * horn) - worn * 0.10 * (scale + flesh * 0.5)
    rough += ((patches - 0.5) * 0.16 + (broad - 0.5) * 0.12) * (1 - 0.5 * horn)
    rough = np.clip(np.where(eye, 0.12, np.where(tongue, 0.34, rough)), 0.12, 0.95)
    occlusion = np.where(eye, 1, np.clip(1 - 0.62 * gap - 0.25 * smooth(0.3, -2.0, large), 0.18, 1))
    specular = np.where(eye, 0.7, np.clip(0.50 + 0.30 * horn + (0.36 * scale + 0.06 * flesh) * peak + 0.28 * worn - 0.34 * gap, 0, 1))
    save('T_Dragon_%s_Parts' % part, *(resize(m, MASK_SIZE, Image.BOX) for m in (horn, scale, flesh, membrane)))

    gain = 1.1 + 0.6 * flat + 0.25 * head
    if slot == 0:
        look = SCALE_LOOKS[SCALE_LOOK]
        # From the nose back: the snout, the cheeks and the jaw behind the mouth, the neck. The brow above the eyes and the spikes stay smooth.
        ahead, high = -position[..., 1], position[..., 2]
        bare = (1 - horn) * (1 - membrane) * soft
        on_head = blur(on(mesh.of_bones('Head', 'Jaw')) & soft, 3)
        cheek = on_head * bare * smooth(1398, 1360, ahead) * smooth(405, 372, high + (ahead - 1300) * 0.12)
        cheek = cheek * (1 - cheek_spikes(mesh, np.abs(position[..., 0]), ahead, high))
        snout = on_head * bare * smooth(1385, 1425, ahead)
        neck = blur(on(mesh.of_bones('Neck')), 12) * bare * smooth(0.75, 0.35, up) * smooth(-0.85, -0.5, up) * smooth(640, 740, ahead)
        neck = neck * smooth(2.2, 1.2, energy) * smooth(40, 85, blur(thickness, 4))     # not on the frill
        # At the size of the color, so that the edges stay sharp at close range.
        net, middles = painted_scales((color * LUMINANCE).sum(2))
        there = np.dstack([resize(np.abs(position)[..., i], COLOR_SIZE, Image.BILINEAR) for i in range(3)])
        scaly = resize(np.maximum(cheek, neck), COLOR_SIZE, Image.BILINEAR)
        radius = mix(*SCALE_RADIUS['neck'], smooth(0.25, 0.75, Noise(32)(there, 45, 2)))
        radius = mix(radius, mix(*SCALE_RADIUS['head'], smooth(0.25, 0.75, Noise(33)(there, 25, 2))), resize(on_head, COLOR_SIZE, Image.BILINEAR))
        border, own = grow_scales(there, scaly, radius, middles, 31)
        groove = smooth(1.3, 0.2, border) * scaly
        dome = (1 - np.clip(1 - border / 3.5, 0, 1) ** 3) * scaly
        on_net = net & (scaly > 0.5)
        if not on_net.any():
            raise RuntimeError('No painted net in the scaly parts; its color would turn the whole body black')
        net_color = np.median(color[on_net], 0)
        folds = (1 - wrinkles(np.abs(position), 41)) * snout
        plates = resize(dome, SIZE, Image.BOX) * look['relief'] - folds * look['wrinkle']
        slope_x, slope_y = slope_x + np.gradient(plates, axis=1), slope_y + np.gradient(plates, axis=0)
        rough = np.clip(rough + (0.20 * resize(groove, SIZE, Image.BOX) + 0.15 * folds) * look['groove'], 0.12, 0.95)
    nx, ny = -slope_x * gain, -slope_y * gain
    nz = 1 / np.sqrt(1 + nx * nx + ny * ny)
    save('T_Dragon_%s_N' % part, nx * nz * 0.5 + 0.5, ny * nz * 0.5 + 0.5, nz * 0.5 + 0.5)

    # The stains follow the position on the body: ash settles on top, the underside is wet, rust sits in the grooves.
    wide, medium, narrow = Noise(11)(position, 300, 4), Noise(13)(position, 70, 4), Noise(17)(position, 28)
    top = smooth(0.1, 0.8, up)
    bare = (1 - horn) * soft
    ash = smooth(0.44, 0.57, wide * 0.55 + medium * 0.45 + 0.10 * top - 0.02) * top * bare * (0.45 + 0.55 * peak)
    wet = smooth(0.42, 0.54, wide * 0.35 + medium * 0.65 + 0.08 * down) * smooth(0.2, -0.3, up) * bare * (1 - membrane * 0.7)
    rust = smooth(0.50, 0.60, medium * 0.5 + narrow * 0.5) * gap * soft
    save('T_Dragon_%s_Stains' % part, *(resize(m, MASK_SIZE, Image.BOX) for m in (ash, wet, rust)))

    # Color. On the head the paint is a net of scales that is not there, so more of it goes, and the pale smears around the eye with it.
    def full(image):
        return resize(image, COLOR_SIZE)
    skin = (scale + flesh) * soft
    calm = mix(blur_color(color, 11), blur_color(color, 36), full(head)[..., None])
    tone = np.median(small[(head > 0.5) & (horn < 0.2) & covered], 0) if slot == 0 else np.zeros(3, np.float32)
    calm = mix(calm, tone * full(1.1 + 0.8 * patches)[..., None], 0.55 * full(head)[..., None])
    painted = mix(color, calm, np.clip(full(skin * (0.62 + 0.33 * head)), 0, 1)[..., None])
    if slot == 0:
        shades = 1 + 2 * (own - 0.5) * scaly * look['tone']
        painted = painted * (shades * (1 - look['groove'] * groove) * full(1 + look['fold'] * (0.4 * snout - 1.2 * folds)))[..., None]
        # The pale line lies in the middle of its groove and has the color of the painted one.
        painted = mix(painted, net_color, (smooth(0.6, 0.2, border) * scaly * look['line'])[..., None])
    shade = 1 - 0.62 * gap + 0.55 * peak * (1 - 0.5 * flesh) + 0.85 * worn + (patches - 0.5) * 0.35 * skin
    painted = painted * full(np.where(soft, shade, 1))[..., None]
    grey = (painted * LUMINANCE).sum(2, keepdims=True)
    painted = mix(painted, grey * np.array([1.12, 1.0, 0.86], np.float32), 0.35 * full(peak * scale * (0.4 + 0.6 * broad))[..., None])
    keratin = np.array([0.0050, 0.0040, 0.0033], np.float32) * full(0.5 + peak + 0.6 * patches)[..., None]
    painted = mix(painted, np.maximum(painted, keratin), full(blur(claw, 1))[..., None])
    inside, stains = full(covered) > 0.5, [full(m) for m in (ash, wet, rust)]
    wanted = (color * LUMINANCE).sum(2)[inside].mean()
    for _ in range(3):
        painted = painted * (wanted / (stain(painted, *stains) * LUMINANCE).sum(2)[inside].mean())
    painted = np.where(full(eye)[..., None] > 0.5, color, painted)
    painted, bone = recolor(mesh, triangle, painted, small, position, up, horn, scale, membrane, (ash, wet, rust), covered, slot)
    save('T_Dragon_%s_Surface' % part, occlusion, rough, specular, bone)
    save('T_Dragon_%s_C' % part, *(to_srgb(painted[..., i]) for i in range(3)))

    if slot == 0:
        glow = np.asarray(Image.open(FOLDER / 'T_Dragon_Body_EM.tga').convert('RGB').resize((MASK_SIZE, MASK_SIZE))).astype(np.float32) / 255
        kept = np.where(eye, 0, np.clip(shade, 0.35, 1.25) * (1 - 0.95 * blur(np.maximum(head, tongue), 4)))
        kept = resize(kept, MASK_SIZE, Image.BOX)
        save('T_Dragon_Body_E', *(glow[..., i] * kept for i in range(3)))

    regions = {'horn': (horn > 0.6) & (claw < 0.5), 'claw': claw > 0.6, 'scale': scale > 0.7, 'flesh': flesh > 0.6, 'membrane': membrane > 0.6, 'all': covered}
    regions = {name: m & covered for name, m in regions.items() if (m & covered).sum() > 50}
    return {name: {'share, %': round(100 * float(m.sum() / covered.sum()), 1), 'roughness mean': round(float(rough[m].mean()), 2),
                   'roughness deviation of 255': round(float(255 * rough[m].std()))} for name, m in regions.items()}


def make_tiles():
    x, y = np.meshgrid(np.arange(TILE_SIZE) / TILE_SIZE, np.arange(TILE_SIZE) / TILE_SIZE)

    def cells(seed, count, jitter, stretch):
        # Distances to the nearest two points of a jittered honeycomb, in cells.
        random = np.random.RandomState(seed)
        grid = np.stack(np.meshgrid(np.arange(count), np.arange(count)), -1).reshape(-1, 2).astype(float)
        grid[:, 0] += 0.5 * (grid[:, 1] % 2)
        points = ((grid + 0.5 + (random.rand(*grid.shape) - 0.5) * jitter) / count) % 1
        around = np.concatenate([points + (i, j) for i in (-1, 0, 1) for j in (-1, 0, 1)])
        distance, _ = cKDTree(around * (1, stretch)).query(np.stack([x, y], -1).reshape(-1, 2) * (1, stretch), k=2)
        return (distance.reshape(TILE_SIZE, TILE_SIZE, 2) * count).transpose(2, 0, 1)

    def grain(seed, lowest, falloff, stretch=1.0):
        spectrum = np.fft.fft2(np.random.RandomState(seed).randn(TILE_SIZE, TILE_SIZE))
        fx = np.fft.fftfreq(TILE_SIZE) * TILE_SIZE
        k = np.hypot(fx * stretch, fx[:, None] / stretch)
        image = np.real(np.fft.ifft2(spectrum * np.where(k >= lowest, 1 / np.maximum(k, 1) ** falloff, 0)))
        return image / image.std()

    def finish(name, height, sigma, strength, contrast=None):
        height = blur(height, sigma, mode='wrap')
        dx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) / 2 * strength * TILE_SIZE / 256
        dy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) / 2 * strength * TILE_SIZE / 256
        z = 1 / np.sqrt(1 + dx * dx + dy * dy)
        low, high = np.percentile(height, [1, 99])
        height = np.clip((height - low) / (high - low), 0, 1)
        if contrast:
            height = (height - height.mean()) * contrast + DETAIL_MEAN
        save('T_Dragon_Detail_' + name, -dx * z * 0.5 + 0.5, -dy * z * 0.5 + 0.5, height)

    # Thick skin: pores and fine creases, without cells. It only keeps the smooth parts from a blur at close range.
    near, second = cells(1, 34, 1.0, 1.3)
    cracks = np.clip(1 - (second - near) / 0.22, 0, 1) * smooth(-0.6, 0.9, grain(3, 5, 1.8))
    creases = np.clip(1 - np.abs(grain(2, 16, 1.7)) * 5, 0, 1)
    finish('Skin', 0.06 * grain(4, 50, 0.9) - 0.40 * cracks - 0.35 * creases, 0.9, 7, 0.75)
    near, second = cells(6, 30, 1.0, 1.6)
    finish('Leather', 0.8 * np.clip((second - near) / 0.3, 0, 1) ** 0.7 - 0.25 * np.clip(1 - np.abs(grain(7, 6, 1.7, 1.4)) * 2.2, 0, 1) + 0.10 * grain(8, 20, 1.0), 1.3, 5)
    finish('Horn', 0.35 * grain(9, 10, 1.1, 5) + 0.10 * grain(10, 20, 1.0) - 0.5 * np.clip(1 - np.abs(grain(12, 4, 1.6, 3)) * 5, 0, 1), 1.1, 4)


def main(parts):
    make_tiles()
    mesh = Mesh()
    report = {part: make_part(mesh, PARTS.index(part), part) for part in parts}
    (FOLDER / 'measurements.json').write_text(json.dumps(report, indent=1))
    print(json.dumps(report, indent=1))


if __name__ == '__main__':
    main(sys.argv[1:] or PARTS)
