# Computes the textures of the dragon's skin (Q-108). Step 2 of 3, see build_dragon_skin.py. Run with system Python (numpy, scipy, Pillow):
#   python SourceArt/Authoring/DragonSkin/make_dragon_skin_textures.py
# Reads what export_dragon_skin() wrote to context/out/build_dragon_skin/ and writes the pictures next to it. The same input gives the same
# bytes: every random number has a fixed seed.
#   T_Dragon_<part>_C        color. The painted scales do not lie on the sculpted ones, so they are blurred away and the grooves of the
#                            normal map are drawn in their place. Then the parts are told apart: the hue of the paint comes back stronger,
#                            the horns turn to bright bone and the blotches of the wings return (Q-118). The mean brightness stays. Last, the
#                            colors of pieces of the UVs that meet on the same skin come together (Q-139).
#   T_Dragon_<part>_N        normal map. X comes from the alpha of the original (Q-107). Flat areas are raised a little.
#   T_Dragon_<part>_Surface  R occlusion of the grooves, G roughness, B specular scale (0.5 leaves it as it is), A bone: the horns and spikes
#                            that Horn Brightness changes. R of _Parts also has the teeth and the claws, and misses half of the horns.
#   T_Dragon_<part>_Parts    R horn and claws, G thick scales, B flesh and belly, A thin membrane.
#   T_Dragon_<part>_Stains   R ash, G wet, B rust.
#   T_Dragon_Body_E          the glow of the original, without the gray haze over the head and fainter in the grooves. None on the eyes: the
#                            gray there lay over the pupil and the iris, and the material makes their glow from the color (Q-113).
#   T_Dragon_Wing_E          the glow of the original, a gray haze on the membranes at the root of the wings, fainter and without the gray (Q-123).
#   T_Dragon_Detail_*        tiles for close range. R and G normal, B height. None of them has scales: a tile of scales repeats (Q-130).
# The skin differs by the part of the body (Q-130). The cheeks and the back of the jaw get large scales where the original paints
# them, the sides of the neck get more of the same kind, the snout gets wrinkles, and the rest stays smooth. They are in _C, _N and _Surface.
import json
import pathlib

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage
from scipy.sparse import coo_matrix, diags
from scipy.sparse.csgraph import dijkstra
from scipy.sparse.linalg import splu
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
# The original paints every piece of the UVs on its own, so the color breaks in a straight line where two pieces of the same skin meet (Q-139).
# Each way follows the breaks of the UVs from point to point, on the left of the reference pose in cm. The right shares its texels.
SEAMS = {
    'neck and shoulder': [((171, 707, 711), (167, 687, 702), (171, 641, 705), (197, 656, 646), (224, 620, 602), (252, 570, 558)),
                          ((171, 641, 705), (150, 622, 734), (116, 622, 743)), ((150, 622, 734), (220, 601, 721))],
    'shoulder and wing': [((119, 585, 763), (205, 545, 774), (260, 478, 816), (305, 463, 802), (319, 464, 777), (317, 468, 760), (327, 443, 729))],
    'chest and shoulder spikes': [((245, 573, 536), (231, 577, 505), (241, 579, 490), (221, 581, 474), (202, 582, 463))],
    'elbow and forearm': [((371, 262, 318), (384, 253, 376), (376, 229, 424), (395, 190, 419)), ((376, 229, 424), (362, 242, 431), (344, 251, 453), (335, 222, 461), (340, 187, 468), (341, 176, 460), (328, 169, 454))],
    'inside of the foreleg': [((335, 194, 307), (311, 184, 326), (319, 176, 341), (336, 150, 388))],
    'sole of the forefoot': [((330, 295, 94), (359, 335, 42), (400, 387, 29), (428, 404, 26))],
    'front of the wing arm': [((319, 464, 777), (371, 396, 799), (401, 355, 827), (438, 312, 855), (480, 273, 882), (511, 267, 908))],
    'spikes of the thigh': [((193, -328, 430), (167, -344, 500), (154, -340, 528)), ((167, -344, 500), (180, -351, 515)), ((131, -283, 601), (166, -272, 598), (194, -266, 565), (212, -276, 537), (223, -265, 506))],
    'belly and pelvis': [((0, -241, 330), (49, -247, 359), (69, -246, 391), (82, -253, 386)), ((69, -246, 391), (67, -202, 389), (77, -160, 399), (85, -123, 409))],
    'back of the wing and hip': [((122, -133, 646), (134, -131, 633), (150, -89, 616), (149, -46, 603), (138, -40, 569))],
    'under the root of the tail': [((69, -246, 391), (78, -285, 402), (115, -350, 458), (124, -370, 488))],
    'side of the tail': [((67, -1097, 268), (87, -1175, 268))],
}
SEAM_SIDE = 15.0            # cm. The color of a side is the mean this near to the break.
SEAM_REACH = 55.0           # cm over which the change of the color fades out
SEAM_BLEND = 11.0           # cm on each side in which the patterns of the two sides mix
# Here only the wing changes, over more cm. The thin wing takes more light than the dark scales it lies on, so half and half still leaves a pale rim.
SEAM_WING_FADES = {'back of the wing and hip': 28.0}
SEAM_FOLD = (70.0, 100.0)   # degrees. Along a sharper edge the patterns do not mix: there is no line on a flat surface to hide.
# The membranes at the root of the wing: the outline in texels of the 2048 picture, and the thickness in cm at which the membrane ends and is whole.
# The last line, if any, is where the membrane grows out of the body. The original paints only a blur there (Q-123).
WING_ROOTS = {
    'front, top': (((1290, 1130), (1350, 1140), (1620, 1470), (1760, 1420), (1770, 1500), (1620, 1650), (1520, 1600)), (80, 45)),
    'front, below': (((1080, 790), (1150, 725), (1340, 575), (1530, 480), (1610, 540), (1640, 720), (1500, 760), (1250, 800), (1080, 840)), (95, 55)),
    'back, below': (((1630, 390), (1990, 420), (1990, 560), (1900, 800), (1800, 800), (1775, 690), (1690, 520)), (150, 85), ((1922, 450), (1905, 560), (1858, 650), (1812, 735))),
    'back, top': (((1590, 1640), (1700, 1580), (1935, 1560), (1935, 1860), (1600, 1860)), (150, 85)),
}
# flatten: how much of the blotches goes. vein, crease, net: how dark. bulge, fold: height in texels of the normal map. veins: cm between the large ones.
WING_ROOT_LOOK = {'flatten': 0.90, 'vein': 0.70, 'crease': 0.60, 'net': 0.40, 'bulge': 3.6, 'fold': 3.2, 'veins': 42.0}
WING_GLOW, WING_GLOW_COLOR = 0.75, (170, 128, 104)     # the share of the original's glow that stays, and its color, on the whole wing
WING_TEXEL = 0.7            # cm at the size of the color
# The large spikes at the elbow and on the hind leg are part of the skin. They get the grain of a horn along their own axis (Q-123).
SPIKE_BONES, SPIKE_LOWEST = ('Lowerarm', 'Upperarm_l', 'Upperarm_r', 'Thigh', 'Tarsus'), 200.0     # cm above the ground
# relief: depth in texels of the normal map. smooth: how much of the sculpted bumps goes. crack, tone: how dark the cracks are, how much the fibres differ.
SPIKE_LOOK = {'relief': 2.4, 'smooth': 0.5, 'crack': 0.50, 'tone': 1.05}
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


class Seams:
    # Pulls the colors of the two sides of SEAMS together. Works on the left half of the mesh, because the right has the same texels.
    # looks: for each part its color, and the other pictures whose patterns also mix.
    def __init__(self, mesh, looks):
        self.colors, self.others = [look['C'] for look in looks], [[look[name] for name in ('Surface', 'Stains', 'Parts')] for look in looks]
        left = np.nonzero((mesh.positions[mesh.triangles].mean(1)[:, 0] > -0.5) & (mesh.slots < len(PARTS)))[0]
        self.points, self.corners, self.slots = mesh.positions.astype(np.float64), mesh.triangles[left], mesh.slots[left]
        self.uvs = mesh.uvs[left] - np.floor(mesh.uvs[left].mean(1, keepdims=True))
        place = self.points[self.corners]
        self.middles = place.mean(1)
        cross = np.cross(place[:, 2] - place[:, 0], place[:, 1] - place[:, 0])
        size = np.linalg.norm(cross, axis=1)
        self.areas, self.normals = size / 2 + 1e-6, cross / np.maximum(size, 1e-9)[:, None]
        # Every edge has the two triangles beside it. It is a break when they do not meet in the UVs, or have two materials.
        beside = {}
        for i, corners in enumerate(self.corners):
            for k in range(3):
                a, b = sorted((corners[k], corners[(k + 1) % 3]))
                if a != b:
                    beside.setdefault((a, b), []).append(i)
        self.breaks, self.next_to = {}, [[] for _ in self.corners]
        for edge, pair in beside.items():
            if len(pair) != 2:
                continue
            i, j = pair
            if self.slots[i] != self.slots[j] or any(np.abs(self.uv(i, v) - self.uv(j, v)).max() > 1e-4 for v in edge):
                self.breaks[edge] = pair
            else:
                self.next_to[i].append(j)
                self.next_to[j].append(i)
        self.blends, self.shares = {}, {}
        for name, edge in ((name, edge) for name, ways in SEAMS.items() for way in ways for edge in self.along(way)):
            slots = self.slots[self.breaks[edge]]
            wing_only = name in SEAM_WING_FADES and slots[0] != slots[1]
            self.blends[edge] = SEAM_WING_FADES[name] if wing_only else SEAM_BLEND
            # How much of the way to the other side each side goes.
            self.shares[edge] = slots.astype(float) if wing_only else [0.5, 0.5]
        self.edges = sorted(self.blends)

    def corner(self, triangle, vertex):
        return list(self.corners[triangle]).index(vertex)

    def uv(self, triangle, vertex):
        return self.uvs[triangle][self.corner(triangle, vertex)]

    def along(self, way):
        # The shortest way over the breaks from each point to the next one.
        ends = np.array(list(self.breaks))
        count, length = len(self.points), np.linalg.norm(self.points[ends[:, 0]] - self.points[ends[:, 1]], axis=1)
        used = np.unique(ends)
        apart, stops = cKDTree(self.points[used]).query(np.array(way, float))
        if apart.max() > 2:
            raise RuntimeError('no break of the UVs at %s' % (way[int(apart.argmax())],))
        distance, before = dijkstra(coo_matrix((length, ends.T), (count, count)).tocsr(), directed=False, indices=used[stops], return_predecessors=True)
        for k, (start, stop) in enumerate(zip(used[stops], used[stops][1:])):
            if distance[k, stop] > 2 * np.linalg.norm(self.points[start] - self.points[stop]) + 20:
                raise RuntimeError('the breaks do not lead from %s to %s' % (way[k], way[k + 1]))
            while stop != start:
                yield tuple(sorted((int(before[k, stop]), int(stop))))
                stop = before[k, stop]

    def side(self, start, middle, reach):
        # The triangles around the start, without a step over a break.
        seen, todo = {start}, [start]
        while todo:
            for n in self.next_to[todo.pop()]:
                if n not in seen and np.linalg.norm(self.middles[n] - middle) < reach:
                    seen.add(n)
                    todo.append(n)
        return seen

    def two_sides(self, edge, reach):
        i, j = self.breaks[edge]
        middle = self.points[list(edge)].mean(0)
        a, b = self.side(i, middle, reach), self.side(j, middle, reach)
        return sorted(a - b) or [i], sorted(b - a) or [j]

    def texels(self, triangles):
        # Triangle, weights of its corners, row and column of every texel in these triangles.
        for i in triangles:
            x, y = self.uvs[i].T * COLOR_SIZE - 0.5
            x0, y0 = max(int(x.min()), 0), max(int(y.min()), 0)
            tx, ty = np.meshgrid(np.arange(x0, min(int(x.max()) + 2, COLOR_SIZE)), np.arange(y0, min(int(y.max()) + 2, COLOR_SIZE)))
            area = (y[1] - y[2]) * (x[0] - x[2]) + (x[2] - x[1]) * (y[0] - y[2])
            if not tx.size or abs(area) < 1e-6:
                continue
            a = ((y[1] - y[2]) * (tx - x[2]) + (x[2] - x[1]) * (ty - y[2])) / area
            b = ((y[2] - y[0]) * (tx - x[2]) + (x[0] - x[2]) * (ty - y[2])) / area
            weights = np.stack([a, b, 1 - a - b], -1)
            inside = weights.min(-1) > -0.02
            if inside.any():
                yield i, weights[inside], ty[inside], tx[inside]

    def level(self):
        # Its share of the difference to each side of a break. From there it fades over the mesh, and it does not cross another break unchanged.
        inner = np.array([[1, 1, 1], [4, 1, 1], [1, 4, 1], [1, 1, 4], [2, 2, 0.5], [0.5, 2, 2], [2, 0.5, 2]])
        at = (np.einsum('kc,tcu->tku', inner / inner.sum(1, keepdims=True), self.uvs) * COLOR_SIZE).astype(int) % COLOR_SIZE
        tone = np.zeros((len(self.corners), 3))
        for slot, color in enumerate(self.colors):
            own = self.slots == slot
            tone[own] = np.log(color[at[own, :, 1], at[own, :, 0]] + 0.004).mean(1)
        # A node is a corner of the UVs. The two sides of a break are two nodes at one point.
        corner = np.c_[self.corners.ravel(), np.repeat(self.slots, 3), (self.uvs.reshape(-1, 2) * COLOR_SIZE).round()].astype(int)
        _, first, node = np.unique(corner, axis=0, return_index=True, return_inverse=True)
        node, vertex, count = node.ravel().reshape(-1, 3), self.corners.ravel()[first], len(first)
        wanted, weight = np.zeros((count, 3)), np.zeros(count)
        for edge in self.edges:
            a, b = self.two_sides(edge, SEAM_SIDE)
            apart = np.average(tone[b], 0, self.areas[b]) - np.average(tone[a], 0, self.areas[a])
            length = np.linalg.norm(self.points[edge[0]] - self.points[edge[1]])
            for triangle, sign in zip(self.breaks[edge], (self.shares[edge][0], -self.shares[edge][1])):
                for v in edge:
                    k = node[triangle][self.corner(triangle, v)]
                    wanted[k] += sign * apart * length
                    weight[k] += length
        fixed = weight > 0
        wanted[fixed] /= weight[fixed][:, None]
        a, b = node[:, [0, 1, 2]].ravel(), node[:, [1, 2, 0]].ravel()
        near = 1 / np.maximum(((self.points[vertex[a]] - self.points[vertex[b]]) ** 2).sum(1), 4)
        order = np.argsort(vertex, kind='stable')
        same = vertex[order][1:] == vertex[order][:-1]
        p, q = order[1:][same], order[:-1][same]
        free_pair = ~(fixed[p] | fixed[q])
        a, b, near = np.r_[a, p[free_pair]], np.r_[b, q[free_pair]], np.r_[near, np.ones(free_pair.sum())]
        links = coo_matrix((np.r_[near, near], (np.r_[a, b], np.r_[b, a])), (count, count)).tocsr()
        system = (diags(np.asarray(links.sum(1)).ravel() + 3 / SEAM_REACH ** 2) - links).tocsr()
        free = ~fixed
        solve = splu(system[free][:, free].tocsc()).solve
        wanted[free] = np.stack([solve(links[free][:, fixed] @ wanted[fixed][:, c]) for c in range(3)], 1)
        change = wanted[node]
        total = [np.zeros((COLOR_SIZE, COLOR_SIZE, 4), np.float32) for _ in PARTS]
        for i, weights, row, column in self.texels(np.nonzero(np.abs(change).max((1, 2)) > 0.004)[0]):
            total[self.slots[i]][row, column] += np.c_[weights @ change[i], np.ones(len(row))]
        for color, sums in zip(self.colors, total):
            color *= np.exp(sums[..., :3] / np.maximum(sums[..., 3:], 1))

    def mix_patterns(self):
        # Close to a break a texel takes a part of the texel that lies as far on the other side. At the break the shares add up to one, so both sides are the same there.
        owners = [np.full((COLOR_SIZE, COLOR_SIZE), -1, np.int32) for _ in PARTS]
        beside = [self.two_sides(edge, self.blends[edge] + 30) for edge in self.edges]
        place, slot, rows, columns, triangle = [], [], [], [], []
        for i, weights, row, column in self.texels(sorted({t for pair in beside for side in pair for t in side})):
            new = owners[self.slots[i]][row, column] < 0
            owners[self.slots[i]][row[new], column[new]] = i
            place.append(weights[new] @ self.points[self.corners[i]])
            for values, value in ((rows, row[new]), (columns, column[new]), (slot, np.full(new.sum(), self.slots[i])), (triangle, np.full(new.sum(), i))):
                values.append(value)
        place, slot, rows, columns, triangle = (np.concatenate(x) for x in (place, slot, rows, columns, triangle))
        # One row for every texel: the color, then the channels of the smaller pictures there.
        pictures = [[self.colors[k], *self.others[k]] for k in range(len(PARTS))]
        paint = np.zeros((len(place), sum(picture.shape[2] for picture in pictures[0])), np.float32)
        for k, those in enumerate(pictures):
            here = slot == k
            paint[here] = np.concatenate([picture[rows[here] * len(picture) // COLOR_SIZE, columns[here] * len(picture) // COLOR_SIZE] for picture in those], 1)

        # Away from the break, in the plane of the triangle on each side.
        away, flat = {}, {}
        for edge in self.edges:
            a, b = self.points[list(edge)]
            along = (b - a) / np.linalg.norm(b - a)
            pair = self.breaks[edge]
            for side, i in enumerate(pair):
                out = self.points[self.corners[i]].sum(0) - a - b - a
                out = out - along * (out @ along)
                away[edge, side] = out / max(np.linalg.norm(out), 1e-6)
            flat[edge] = 1 - smooth(*SEAM_FOLD, np.degrees(np.arccos(np.clip(self.normals[pair[0]] @ self.normals[pair[1]], -1, 1))))
        best = np.full(len(place), np.inf)
        target, own, share = np.zeros_like(place), np.full(len(place), -1), np.zeros(len(place))
        tree = cKDTree(place)
        for n, edge in enumerate(self.edges):
            a, b = self.points[list(edge)]
            length = np.linalg.norm(b - a)
            near = np.array(tree.query_ball_point((a + b) / 2, length / 2 + self.blends[edge]))
            for side in (0, 1):
                mine = near[np.isin(triangle[near], beside[n][side])]
                t = np.clip((place[mine] - a) @ (b - a) / length ** 2, 0, 1)
                foot = a + t[:, None] * (b - a)
                distance = np.linalg.norm(place[mine] - foot, axis=1)
                closer = distance < np.minimum(best[mine], self.blends[edge])
                mine, foot, distance = mine[closer], foot[closer], distance[closer]
                best[mine], own[mine], share[mine] = distance, 2 * n + side, flat[edge]
                target[mine] = foot + distance[:, None] * away[edge, 1 - side]
        result = paint.copy()
        for n, edge in enumerate(self.edges):
            for side in (0, 1):
                mine = np.nonzero(own == 2 * n + side)[0]
                other = np.nonzero(np.isin(triangle, beside[n][1 - side]))[0]
                if not len(mine) or not len(other):
                    continue
                distance, near = cKDTree(place[other]).query(target[mine], k=4)
                weights = 1 / (distance + 0.05)
                there = (paint[other[near]] * weights[..., None]).sum(1) / weights.sum(1, keepdims=True)
                # An uneven width, so that the end of the mix is no second line.
                width = self.blends[edge] * (0.45 + 0.55 * Noise(51)(place[mine], 9, 2))
                part = self.shares[edge][side] * share[mine] * (1 - smooth(0, 1, best[mine] / width)) * smooth(6, 2, distance[:, 0])
                result[mine] = mix(paint[mine], there, part[:, None])
        for k, those in enumerate(pictures):
            here, channel = slot == k, 0
            for picture in those:
                size, last = len(picture), channel + picture.shape[2]
                texel = (rows[here] * size // COLOR_SIZE) * size + columns[here] * size // COLOR_SIZE
                count = np.bincount(texel, minlength=size * size)
                for c in range(channel, last):
                    change = np.bincount(texel, (result - paint)[here, c], size * size) / np.maximum(count, 1)
                    picture[..., c - channel] += change.reshape(size, size).astype(np.float32)
                channel = last

    def fill_borders(self, before):
        # Around the pieces of the UVs the texels follow the nearest one inside, or the smaller mips would bring the old color back.
        for slot, color in enumerate(self.colors):
            covered = np.zeros((COLOR_SIZE, COLOR_SIZE), bool)
            for _, _, row, column in self.texels(np.nonzero(self.slots == slot)[0]):
                covered[row, column] = True
            distance, (row, column) = ndimage.distance_transform_edt(~covered, return_indices=True)
            changed = np.abs(color - before[slot]).max(2) > 1e-6
            near = ~covered & (distance < 24) & changed[row, column]
            color[near] = color[row[near], column[near]]


def match_seams(mesh, looks):
    before = [look['C'].copy() for look in looks]
    seams = Seams(mesh, looks)
    seams.level()
    seams.mix_patterns()
    seams.fill_borders(before)


def streaks(flow_x, flow_y, seed, width, reach):
    # Noise smeared along the flow, with a mean of 0 and a deviation of 1.
    noise = blur(np.random.RandomState(seed).randn(*flow_x.shape), width)
    row, column = np.mgrid[:flow_x.shape[0], :flow_x.shape[1]].astype(np.float32)
    total = noise.copy()
    for sign in (-1, 1):
        y, x = row.copy(), column.copy()
        for _ in range(reach):
            x, y = (at + sign * 1.5 * ndimage.map_coordinates(flow, [y, x], order=1, mode='nearest') for at, flow in ((x, flow_x), (y, flow_y)))
            total += ndimage.map_coordinates(noise, [y, x], order=1, mode='nearest')
    return (total - total.mean()) / total.std()


def grow_veins(sheet, flow_x, flow_y, start, seed):
    # Veins from the arm and the body to the free edge. They follow the flow, bend, fork and get thinner, and a vein that meets another one ends in it. Returns points and half widths, in texels.
    random = np.random.RandomState(seed)
    rows, columns = np.nonzero(start)
    roots = []
    for i in random.permutation(len(rows)):
        if all(np.hypot(rows[i] - y, columns[i] - x) > WING_ROOT_LOOK['veins'] / WING_TEXEL * 0.75 for x, y in roots):
            roots.append((columns[i], rows[i]))
    todo = [(x, y, random.uniform(-0.3, 0.3), random.uniform(2.2, 3.8) / WING_TEXEL) for x, y in roots]
    points, widths = [], []
    taken, number = np.zeros(sheet.shape, np.int32), 0
    while todo:
        x, y, off, width = todo.pop(0)
        bend, since, number, own = 0.0, 0, number + 1, len(points)
        while width > 0.7 / WING_TEXEL:
            row, column = int(round(y)), int(round(x))
            if not (0 <= row < sheet.shape[0] and 0 <= column < sheet.shape[1]) or sheet[row, column] < 0.02:
                break
            if taken[row, column] not in (0, number) and len(points) - own > 30:
                break
            free = taken[max(row - 7, 0):row + 8, max(column - 7, 0):column + 8]
            free[free == 0] = number
            points.append((x, y))
            widths.append(width)
            # Off the flow by its own angle, which wanders and slowly comes back.
            bend = bend * 0.94 + random.randn() * 0.005
            off = np.clip(off * 0.988 + bend, -0.8, 0.8)
            angle = np.arctan2(flow_y[row, column], flow_x[row, column]) + off
            x, y, width, since = x + np.cos(angle), y + np.sin(angle), width * 0.9989, since + 1
            if since > 22 and random.rand() < 0.028:
                side, since = random.choice((-1, 1)), 0
                todo.append((x, y, off + side * random.uniform(0.45, 0.95), width * random.uniform(0.5, 0.75)))
                off, width = off - side * 0.15, width * 0.92
    return np.array(points), np.array(widths)


def wing_roots(mesh):
    # What the membranes at the root of the wing get: the share of every texel and a darkness at the size of the color, a relief at SIZE.
    look = WING_ROOT_LOOK
    field, _, covered = mesh.draw(1, np.c_[mesh.positions, mesh.thickness])
    # On the rim the two sides face away from each other no more, so it seems thick. It takes the thickness beside it.
    rim = covered & (ndimage.distance_transform_edt(covered) < 24)
    thickness = np.where(rim, ndimage.minimum_filter(np.where(covered, field[..., 3], MAX_THICKNESS), 61), field[..., 3])
    thickness = resize(blur(thickness, 3), COLOR_SIZE, Image.BILINEAR)
    place = np.abs(field[..., :3]) * (1, 0, 0) + field[..., :3] * (0, 1, 1)
    # Not where the colors of the wing and the body run into each other.
    ends = np.concatenate([np.linspace(a, b, 24) for name in ('back of the wing and hip', 'shoulder and wing') for way in SEAMS[name] for a, b in zip(way, way[1:])])
    free = smooth(8, 34, cKDTree(ends).query(place.reshape(-1, 3))[0].reshape(SIZE, SIZE))
    free = resize(free, COLOR_SIZE, Image.BILINEAR)
    inside = resize(covered.astype(np.float32), COLOR_SIZE, Image.BILINEAR) > 0.5
    share, dark, height = (np.zeros((COLOR_SIZE, COLOR_SIZE), np.float32) for _ in range(3))
    for seed, (outline, thick, *body_line) in enumerate(WING_ROOTS.values(), 61):
        k = COLOR_SIZE // SIZE
        drawn = Image.new('L', (COLOR_SIZE, COLOR_SIZE))
        ImageDraw.Draw(drawn).polygon([(x * k, y * k) for x, y in outline], fill=1)
        (left, top), (right, bottom) = np.min(outline, 0) * k - 40, np.max(outline, 0) * k + 40
        box = np.s_[max(top, 0):bottom, max(left, 0):right]
        near, body = blur(np.asarray(drawn)[box], 14), inside[box]
        line = Image.new('L', (COLOR_SIZE, COLOR_SIZE), 1)
        for points in body_line:
            ImageDraw.Draw(line).line([(x * k, y * k) for x, y in points], fill=0, width=6)
        from_body = ndimage.distance_transform_edt(np.asarray(line)[box]) if body_line else np.full(body.shape, 1e3)
        thin = smooth(*thick, thickness[box]) * body
        sheet = near * thin * free[box]
        # From the thick arm and from the body to the free edge.
        arm = body & ((thin < 0.12) | (near < 0.5) | (from_body < 6))
        to_arm, to_edge = (ndimage.distance_transform_edt(~mask) for mask in (arm, ~body & (from_body > 130)))
        way = blur(to_arm / np.maximum(to_arm + to_edge, 1), 30)
        flow_y, flow_x = np.gradient(way)
        length = np.maximum(np.hypot(flow_x, flow_y), 1e-7)
        flow_x, flow_y = blur(flow_x / length, 6), blur(flow_y / length, 6)
        points, widths = grow_veins(sheet, flow_x, flow_y, ((sheet > 0.15) & (sheet < 0.4)) | ((sheet > 0.5) & (from_body < 9)), seed)
        row, column = np.mgrid[:sheet.shape[0], :sheet.shape[1]]
        distance, nearest = cKDTree(points).query(np.stack([column, row], -1).reshape(-1, 2))
        across = (distance / widths[nearest]).reshape(sheet.shape)
        strong = np.clip(widths[nearest].reshape(sheet.shape) * WING_TEXEL / 2.4, 0.4, 1)
        vein = smooth(1.5, 0.3, across) * strong
        folds = 0.75 * streaks(flow_x, flow_y, seed, 4.5, 40) + 0.35 * streaks(flow_x, flow_y, seed + 10, 2.0, 20)
        crease = smooth(0.35, 1.9, -folds)
        # A net of small wrinkles between them.
        flat = np.dstack([column, row, 0 * row]) * WING_TEXEL
        net = sum(smooth(0.13, 0.02, np.abs(Noise(seed + k)(flat, 11, 2) - 0.5)) for k in (20, 30)) / 2
        value = (1 - look['vein'] * vein) * (1 - look['crease'] * crease) * (1 + 0.30 * np.clip(folds, 0, 2) - look['net'] * net)
        better = sheet > share[box]
        share[box] = np.maximum(share[box], sheet)
        dark[box] = np.where(better, value / np.average(value, weights=sheet), dark[box])
        bump = look['bulge'] * np.sqrt(np.clip(1 - (across / 1.6) ** 2, 0, 1)) * strong + look['fold'] * (0.35 * np.clip(folds, -2, 2) - 0.5 * crease - 0.4 * net)
        height[box] = np.where(better, bump * sheet, height[box])
    dark = np.where(share > 0, dark, 1)
    return share, dark, resize(height, SIZE, Image.BOX)


def save_wing_glow(roots):
    # The original glows gray, most of all on the four membranes, light over any pattern. All of the glow gets fainter and takes the color of skin.
    # Only at the roots are the veins dark in it.
    glow = to_linear(np.asarray(Image.open(FOLDER / 'T_Dragon_Wing_EM.tga').convert('RGB').resize((MASK_SIZE, MASK_SIZE))).astype(np.float32) / 255)
    left = luminance_of(glow) * WING_GLOW * mix(1, resize(roots[1], MASK_SIZE, Image.BOX), resize(roots[0], MASK_SIZE, Image.BOX))
    save('T_Dragon_Wing_E', *to_srgb(left[..., None] * hue(*WING_GLOW_COLOR)).transpose(2, 0, 1))


def dress_wing_roots(color, roots):
    # In place, and only there. The blotches go first: what is lighter than its wide surroundings gets darker, and the other way around.
    share, dark = roots[:2]
    light = luminance_of(color)

    def around(sigma):
        return blur(light * share, sigma) / np.maximum(blur(share, sigma), 1e-4)
    gain = (np.maximum(around(170), 1e-4) / np.maximum(around(9), 1e-4)) ** WING_ROOT_LOOK['flatten'] * dark
    gain = gain * (light * share).sum() / (light * gain * share).sum()
    gain = mix(1, gain, share)
    # Past the edge of the wing the texels follow the last one inside, for the smaller mips.
    distance, (row, column) = ndimage.distance_transform_edt(share <= 0, return_indices=True)
    color *= np.where((distance > 0) & (distance < 24), gain[row, column], gain)[..., None]


def leg_spikes(mesh):
    # The share of every texel in the spikes of the legs, at SIZE, and the grain of the horn at the size of the color, 0 in a crack and about 1 on a fibre.
    points, triangles = mesh.positions.astype(np.float64), mesh.triangles
    corners = points[triangles]
    middles, facing = corners.mean(1), np.cross(corners[:, 2] - corners[:, 0], corners[:, 1] - corners[:, 0])
    facing /= np.maximum(np.linalg.norm(facing, axis=1, keepdims=True), 1e-9)
    beside, around, at = {}, [set() for _ in points], [[] for _ in points]
    for i, triangle in enumerate(triangles):
        for a, b in zip(triangle, np.roll(triangle, -1)):
            at[a].append(i)
            if a != b:
                around[a].add(b)
                around[b].add(a)
                beside.setdefault((min(a, b), max(a, b)), []).append(i)
    # Over a crease that opens outward a spike ends: there it stands on the skin or on the next spike.
    next_to = [[] for _ in triangles]
    for i, j in (pair for pair in beside.values() if len(pair) == 2):
        crease = np.degrees(np.arccos(np.clip(facing[i] @ facing[j], -1, 1))) * np.sign((middles[j] - middles[i]) @ facing[i])
        if crease < 12:
            next_to[i].append(j)
            next_to[j].append(i)
    of_bone = [name.startswith(SPIKE_BONES) and 'Upperarm_Twist' not in name for name in mesh.bones]
    owner, best, spikes = np.full(len(triangles), -1), np.full(len(triangles), np.inf), []
    for tip in range(len(points)):
        if not (points[tip, 0] > 0 and points[tip, 2] > SPIKE_LOWEST and of_bone[mesh.bone[tip]] and around[tip]):
            continue
        run = points[list(around[tip])] - points[tip]
        size = np.linalg.norm(run, axis=1)
        axis = (run / size[:, None]).mean(0)
        if np.linalg.norm(axis) < 0.8:      # all the edges of a tip run the same way
            continue
        axis, reach = axis / np.linalg.norm(axis), min(4.0 * size.mean(), 95)
        seen, todo = set(at[tip]), list(at[tip])
        while todo:
            for n in next_to[todo.pop()]:
                if n not in seen and 0 < (middles[n] - points[tip]) @ axis < reach:
                    seen.add(n)
                    todo.append(n)
        seen = np.array(sorted(seen))
        # The axis of the whole spike, not only of its tip.
        offset = middles[seen] - points[tip]
        axis = np.average(offset, 0, np.linalg.norm(np.cross(corners[seen, 1] - corners[seen, 0], corners[seen, 2] - corners[seen, 0]), axis=1))
        axis /= np.linalg.norm(axis)
        length = min(((corners[seen] - points[tip]) @ axis).max(), reach)
        rank = np.linalg.norm(offset, axis=1) / length
        closer = rank < best[seen]
        owner[seen[closer]], best[seen[closer]] = len(spikes), rank[closer]
        spikes.append((points[tip], axis, length))
    print('spikes of the legs:', len(spikes))

    slots, mesh.slots = mesh.slots, np.where(owner >= 0, mesh.slots, 9)
    field, triangle, drawn = mesh.draw(0, mesh.positions)
    mesh.slots = slots
    apart = ndimage.distance_transform_edt(~drawn)
    drawn = apart < 1.5
    tips, axes, lengths = (np.array(x) for x in zip(*spikes))
    spike = owner[triangle]
    offset = field - tips[spike]
    along = (offset * axes[spike]).sum(2)
    out = np.linalg.norm(offset - along[..., None] * axes[spike], axis=2)
    share = drawn * smooth(1.0, 0.72, along / lengths[spike]) * smooth(1.0, 0.7, out / np.maximum(along + 6, 0.1))

    # Fibres from the tip to the root: a noise over the angle around the axis, long along it.
    side = np.cross(axes, (0, 0, 1.0))
    side /= np.linalg.norm(side, axis=1, keepdims=True)
    up = np.cross(axes, side)
    grain = np.ones((COLOR_SIZE, COLOR_SIZE), np.float32)
    rows, columns = np.nonzero(resize((share > 0).astype(np.float32), COLOR_SIZE, Image.BILINEAR) > 0.01)
    place = [ndimage.map_coordinates(field[..., i], [(rows + 0.5) * SIZE / COLOR_SIZE - 0.5, (columns + 0.5) * SIZE / COLOR_SIZE - 0.5], order=1, mode='nearest') for i in range(3)]
    k = spike[rows * SIZE // COLOR_SIZE, columns * SIZE // COLOR_SIZE]
    offset = np.stack(place, -1) - tips[k]
    along, a, b = ((offset * v[k]).sum(1) for v in (axes, side, up))
    wave = (Noise(71)(np.stack([a, b, along], -1), 30, 2) - 0.5) * 0.35      # the fibres are not quite straight
    angle = np.arctan2(b, a) + wave
    round_axis = np.stack([np.cos(angle) * 12 + 40 * k, np.sin(angle) * 12, along * 0.05], -1)
    fibre, crack = Noise(72)(round_axis, 3.0, 4), np.abs(Noise(73)(round_axis, 4.2, 2) - 0.5) * 2
    look = SPIKE_LOOK
    grain[rows, columns] = (1 + look['tone'] * 2 * (fibre - 0.5)) * (1 - look['crack'] * smooth(0.26, 0.02, crack))
    return blur(share, 0.7), grain


def dress_spikes(look, spikes):
    # In place, and only there. The mean light of the spikes stays.
    share, grain = spikes
    small = np.where(share > 0.002, share, 0)
    wide = resize(small, COLOR_SIZE, Image.BILINEAR)
    color, inside = look['C'], wide > 0
    light = luminance_of(color)
    gain = np.where(inside, grain, 1) * (light * wide).sum() / (light * grain * wide).sum()
    color *= mix(1, gain, wide)[..., None]
    fine = resize(np.clip(grain, 0, 1.3), SIZE, Image.BOX)
    rough, shine = look['Surface'][..., 1], look['Surface'][..., 2]
    look['Surface'][..., 1] = mix(rough, 0.56 - 0.20 * np.clip(fine, 0, 1), small)
    look['Surface'][..., 2] = mix(shine, 0.55 + 0.20 * np.clip(fine, 0, 1), small)
    # A horn takes neither the tile of the skin nor the stains nor a wound. It also takes no tile of the horn: that one runs
    # along the UVs, which is across most spikes. The bone keeps the wounds away.
    part = resize(small, MASK_SIZE, Image.BOX)
    look['Horn'] = look['Horn'] * (1 - part)
    look['Parts'], look['Stains'] = (look[name] * (1 - part)[..., None] for name in ('Parts', 'Stains'))
    look['Bone'] = np.maximum(look['Bone'], small)


def make_part(mesh, slot, part, roots=None, spikes=None):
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
    # The horn goes on its own, and the bone below, because the wounds read them.
    # The plates on the sides of the tail are loose pieces, but the grain of a horn looks like fur on them (Q-123).
    plate = horn * on(mesh.of_bones('Tail') & loose)
    pictures = {'Horn': resize(horn - plate, MASK_SIZE, Image.BOX), 'Parts': np.dstack([resize(m, MASK_SIZE, Image.BOX) for m in (scale + plate, flesh, membrane)])}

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
    if roots:
        slope_x, slope_y = slope_x + np.gradient(roots[2], axis=1), slope_y + np.gradient(roots[2], axis=0)
    if spikes:
        flat_share, bumps = 1 - SPIKE_LOOK['smooth'] * spikes[0], resize(spikes[1], SIZE, Image.BOX) * spikes[0] * SPIKE_LOOK['relief']
        slope_x, slope_y = slope_x * flat_share + np.gradient(bumps, axis=1), slope_y * flat_share + np.gradient(bumps, axis=0)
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
    pictures['Stains'] = np.dstack([resize(m, MASK_SIZE, Image.BOX) for m in (ash, wet, rust)])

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
    pictures['C'], bone = recolor(mesh, triangle, painted, small, position, up, horn, scale, membrane, (ash, wet, rust), covered, slot)
    pictures['Surface'], pictures['Bone'] = np.dstack([occlusion, rough, specular]).astype(np.float32), bone

    if slot == 0:
        glow = np.asarray(Image.open(FOLDER / 'T_Dragon_Body_EM.tga').convert('RGB').resize((MASK_SIZE, MASK_SIZE))).astype(np.float32) / 255
        kept = np.where(eye, 0, np.clip(shade, 0.35, 1.25) * (1 - 0.95 * blur(np.maximum(head, tongue), 4)))
        kept = resize(kept, MASK_SIZE, Image.BOX)
        save('T_Dragon_Body_E', *(glow[..., i] * kept for i in range(3)))

    regions = {'horn': (horn > 0.6) & (claw < 0.5), 'claw': claw > 0.6, 'scale': scale > 0.7, 'flesh': flesh > 0.6, 'membrane': membrane > 0.6, 'all': covered}
    regions = {name: m & covered for name, m in regions.items() if (m & covered).sum() > 50}
    return pictures, {name: {'share, %': round(100 * float(m.sum() / covered.sum()), 1), 'roughness mean': round(float(rough[m].mean()), 2),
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


def main():
    make_tiles()
    mesh = Mesh()
    looks, report, roots, spikes = [], {}, wing_roots(mesh), leg_spikes(mesh)
    for slot, part in enumerate(PARTS):
        look, report[part] = make_part(mesh, slot, part, *((roots, None) if part == 'Wing' else (None, spikes)))
        looks.append(look)
    # Last, because pieces of the body meet pieces of the wings.
    match_seams(mesh, looks)
    save_wing_glow(roots)
    dress_wing_roots(looks[PARTS.index('Wing')]['C'], roots)
    dress_spikes(looks[PARTS.index('Body')], spikes)
    for part, look in zip(PARTS, looks):
        save('T_Dragon_%s_C' % part, *to_srgb(look['C']).transpose(2, 0, 1))
        save('T_Dragon_%s_Surface' % part, *look['Surface'].transpose(2, 0, 1), look['Bone'])
        save('T_Dragon_%s_Parts' % part, look['Horn'], *look['Parts'].transpose(2, 0, 1))
        save('T_Dragon_%s_Stains' % part, *look['Stains'].transpose(2, 0, 1))
    (FOLDER / 'measurements.json').write_text(json.dumps(report, indent=1))
    print(json.dumps(report, indent=1))


if __name__ == '__main__':
    main()
