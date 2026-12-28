# Computes T_Dragon_Wounds, the places where the dragon loses its scales (Q-112). Between step 2 and step 3 of build_dragon_skin.py. Run with
# system Python (numpy, scipy, Pillow):
#   python SourceArt/Authoring/DragonSkin/make_dragon_wounds.py
# Reads mesh.json in context/out/build_dragon_skin/ and writes the picture next to it.
# Every wound is a curve on the skin of the reference pose, and a texel reads its distance to the curve in cm. So a wound crosses the seams
# of the UVs, and it does not stretch. The left and the right of the body share their UVs. So the picture holds the body twice: the right
# (x below 0 in the reference pose) in the left half, the left in the right half. The material picks the half by the side of the pixel.
#   R  wound, (SPAN - the level at which the texel opens) / SPAN. 0 never opens. The material parameter Wound Level goes from 0 (whole) to 1 (severe),
#      and 0.5 is the middle stage. A wound opens at its middle first and gets wider.
#   G  the skin around it, soaked with blood, in the same measure.
#   BA tilt of the normal inside the wound, and of the lifted scales around it.
import pathlib
import sys

import numpy as np
from scipy.spatial import cKDTree

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import make_dragon_skin_textures as skin    # noqa: E402

SPAN = 1.2          # levels in the channels. WOUND_MASK_CODE in build_dragon_skin.py must say the same.
TEXEL = 1.04        # cm on the body at 2048
FAR = 60.0          # cm. No wound reaches farther from its curve.
# Side (1 is the left of the dragon), level at which it opens, point near the skin, direction, length, half width at Wound Level 1. In cm.
# x is the distance from the middle, y is ahead, z is up. The two sides differ in place, direction and order, so they are no mirror images.
WOUNDS = [
    # chest
    (1, 0.08, (120, 660, 470), (0.35, -0.25, -1.0), 170, 10), (1, 0.49, (75, 690, 440), (0.6, -0.1, -0.9), 130, 9),
    (-1, 0.49, (130, 650, 500), (-0.5, 0.1, -1.0), 150, 10), (-1, 0.08, (85, 690, 450), (-0.15, -0.3, -1.0), 180, 10),
    # shoulder
    (1, 0.06, (330, 430, 520), (0.1, -0.8, -0.75), 190, 11), (1, 0.49, (330, 340, 560), (0.1, -0.5, -1.0), 150, 10),
    (-1, 0.06, (330, 360, 540), (0.1, 0.49, -0.9), 180, 11), (-1, 0.52, (330, 450, 500), (0.1, -0.95, -0.35), 150, 10),
    # foreleg
    (1, 0.10, (390, 250, 430), (0.0, -0.35, -1.0), 140, 9), (1, 0.10, (340, 340, 260), (0.1, -0.55, -1.0), 130, 8), (1, 0.48, (330, 200, 230), (0.0, 0.8, -0.8), 110, 8),
    (-1, 0.12, (390, 230, 390), (0.0, 0.7, -0.8), 120, 9), (-1, 0.48, (380, 270, 450), (0.0, -0.15, -1.0), 120, 8), (-1, 0.10, (340, 220, 270), (0.1, 0.75, -0.8), 130, 8), (-1, 0.50, (330, 340, 210), (0.0, -0.8, -0.5), 100, 8),
    # flank
    (1, 0.05, (215, 190, 560), (0.0, -1.0, -0.35), 260, 12), (1, 0.46, (205, 60, 640), (0.0, -0.85, -0.7), 210, 11), (1, 0.54, (215, 210, 480), (0.0, -0.8, 0.25), 170, 10),
    (-1, 0.49, (215, 230, 600), (0.0, -0.8, -0.65), 230, 12), (-1, 0.05, (205, 40, 520), (0.0, -1.0, 0.18), 250, 12), (-1, 0.54, (190, -90, 620), (0.0, 0.75, -0.75), 170, 10),
    # neck
    (1, 0.10, (150, 900, 640), (0.1, 0.35, -1.0), 170, 10), (1, 0.51, (150, 990, 580), (0.1, 0.2, -1.0), 140, 9),
    (-1, 0.49, (150, 860, 650), (0.1, 0.3, -1.0), 160, 10), (-1, 0.10, (140, 960, 600), (0.1, -0.65, -0.8), 170, 10),
    # root of the tail, seen from behind
    (1, 0.05, (150, -560, 450), (0.1, -1.0, -0.45), 280, 13), (1, 0.48, (130, -800, 440), (0.1, -0.45, -1.0), 190, 12), (1, 0.52, (150, -470, 380), (0.0, -1.0, 0.25), 210, 12),
    (-1, 0.48, (150, -600, 460), (0.1, -0.9, -0.6), 230, 12), (-1, 0.05, (140, -760, 420), (0.1, 0.95, 0.12), 270, 13), (-1, 0.52, (120, -960, 370), (0.1, -1.0, -0.5), 200, 11),
]


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-6)


class Skin:
    # The surface of the body in the reference pose: dense points with normals, without the loose pieces.
    def __init__(self, mesh):
        triangles = np.nonzero((mesh.slots == 0) & (mesh.shell_sizes > 1000))[0]
        corners = mesh.positions[mesh.triangles[triangles]]
        area = np.linalg.norm(np.cross(corners[:, 1] - corners[:, 0], corners[:, 2] - corners[:, 0]), axis=1) / 2
        random = np.random.RandomState(1)
        pick = np.repeat(np.arange(len(triangles)), np.maximum(1, np.ceil(area / 6)).astype(int))
        a, b = random.rand(len(pick)), random.rand(len(pick))
        a, b = np.where(a + b > 1, 1 - a, a), np.where(a + b > 1, 1 - b, b)
        weights = np.stack([a, b, 1 - a - b], 1)[..., None]
        self.points = (corners[pick] * weights).sum(1)
        self.normals = unit((mesh.normals[mesh.triangles[triangles[pick]]] * weights).sum(1))
        self.tree = cKDTree(self.points)

    def onto(self, p):
        _, near = self.tree.query(p)
        normal = self.normals[near]
        return p - normal * np.dot(p - self.points[near], normal), normal

    def walk(self, start, heading, length, turn, step=1.0):
        # turn in radians per cm bends the way.
        p, normal = self.onto(np.asarray(start, float))
        places, normals = [p], [normal]
        way = None
        for i in range(int(length / step)):
            wanted = np.asarray(heading, float) if way is None else way
            way = unit(wanted - normal * np.dot(wanted, normal))
            angle = turn * step
            way = way * np.cos(angle) + np.cross(normal, way) * np.sin(angle)
            p, normal = self.onto(p + way * step)
            places.append(p)
            normals.append(normal)
        return np.array(places), np.array(normals)


class Curves:
    def __init__(self):
        self.points, self.normals, self.values = [], [], []

    def add(self, points, normals, half_width, start):
        self.points.append(points)
        self.normals.append(normals)
        self.values.append(np.stack(np.broadcast_arrays(np.asarray(half_width, float), start), 1))

    def nearest(self, places, facing, wobble):
        # The level at which every place opens, and its distance from the middle of the wound in half widths.
        points, normals, values = (np.concatenate(x) for x in (self.points, self.normals, self.values))
        opens, middle = np.full(len(places), 9.0, np.float32), np.full(len(places), 9.0, np.float32)
        tree = cKDTree(points)
        near = np.nonzero(tree.query(places, distance_upper_bound=FAR)[0] < FAR)[0]
        distance, index = tree.query(places[near], k=24, distance_upper_bound=FAR)
        found = index < len(points)
        index = np.where(found, index, 0)
        # Not through a thin part to its other side.
        found &= (normals[index] * facing[near][:, None]).sum(2) > 0.1
        across = np.where(found, distance / np.maximum(values[index, 0], 0.05), 9.0) * wobble[near][:, None]
        level = values[index, 1] + (1 - values[index, 1]) * across ** 1.5
        best = level.argmin(1)
        rows = np.arange(len(near))
        opens[near], middle[near] = level[rows, best], across[rows, best]
        return opens, middle


def taper(n, sharp):
    t = np.linspace(0, 1, n)
    return np.clip(4 * t * (1 - t), 0, 1) ** sharp


def torn_patches(body, places, facing, side, fine, warp):
    # Whole scales come off. A scale is the cell of a point on the skin, and it goes when the middle of the cell is close enough to the wound.
    random = np.random.RandomState(7)
    order = random.permutation(len(body.points))[:9000]
    grid = {}
    centers = []
    for i in order:                              # points at least 13 cm apart
        p = body.points[i]
        key = tuple((p // 13).astype(int))
        if any(np.linalg.norm(p - q) < 13 for a in (-1, 0, 1) for b in (-1, 0, 1) for c in (-1, 0, 1) for q in grid.get((key[0] + a, key[1] + b, key[2] + c), ())):
            continue
        grid.setdefault(key, []).append(p)
        centers.append(p)
    centers = np.array(centers)
    own, cells = random.rand(len(centers)), cKDTree(centers)
    curves = Curves()
    for number, (of_side, start, at, way, length, width) in enumerate(WOUNDS):
        if of_side == side:
            points, normals = body.walk(np.array(at, float) * (side, 1, 1), np.array(way, float) * (side, 1, 1), length * 0.85, 0.0015)
            curves.add(points, normals, width * 3.0 * (0.35 + 0.65 * taper(len(points), 0.7)), start)
    opens, middle = curves.nearest(places, facing, 0.88 + 0.24 * fine)
    near = np.nonzero(opens < 1.6)[0]
    distance, cell = cells.query(places[near] + warp[near], k=2)
    # The level of a scale is the mean of its texels, moved a little.
    count = np.bincount(cell[:, 0], minlength=len(centers))
    mean = np.bincount(cell[:, 0], opens[near], len(centers)) / np.maximum(count, 1) + (own - 0.5) * 0.22
    scales = np.full(len(places), 9.0, np.float32)
    scales[near] = np.maximum(mean[cell[:, 0]], 0.04)
    edge, rise, wall = np.full(len(places), 99.0, np.float32), np.zeros(len(places), np.float32), np.zeros(len(places), np.float32)
    edge[near] = distance[:, 1] - distance[:, 0]    # cm to the border of the scale, twice
    # The scale beside it lies higher and throws the border into the dark.
    wall[near] = np.exp(-(edge[near] / 5) ** 2) * np.clip((mean[cell[:, 1]] - mean[cell[:, 0]]) * 4, 0, 1)
    # A scale stands up on the side of the wound.
    from_wound = np.minimum(middle[near], 2.5)
    rise[near] = np.bincount(cell[:, 0], from_wound, len(centers))[cell[:, 0]] / count[cell[:, 0]] - from_wound
    return scales, edge, rise, wall


def encode(level):
    return np.clip(1 - level / SPAN, 0, 1)


def tilt_of(height):
    # R and G of a normal map for a height in cm.
    dx, dy = np.gradient(height, axis=1) / TEXEL, np.gradient(height, axis=0) / TEXEL
    z = 1 / np.sqrt(1 + dx * dx + dy * dy)
    return -dx * z * 0.5 + 0.5, -dy * z * 0.5 + 0.5


def make():
    mesh = skin.Mesh()
    body = Skin(mesh)
    slots, across = mesh.slots.copy(), mesh.positions[mesh.triangles][..., 0]
    halves = []
    for side in (-1, 1):
        mesh.slots = np.where((across * side).max(1) >= 0, slots, 9)     # a triangle on the middle line is in both halves
        field, triangle, _ = mesh.draw(0, np.c_[mesh.positions, mesh.normals])
        places, facing = field[..., :3].reshape(-1, 3), unit(field[..., 3:6].reshape(-1, 3))
        attached = ((mesh.shell_sizes > 1000) & ~mesh.of_bones('Eye', 'Tongue', 'Jaw'))[triangle].ravel()
        image = lambda x: x.reshape(field.shape[:2])
        warp = np.stack([skin.Noise(31 + i)(places, 11) - 0.5 for i in range(3)], 1) * 15
        scales, edge, rise, wall = torn_patches(body, places, facing, side, skin.Noise(21)(places, 9), warp)
        fibre = skin.smooth(0.3, 0.7, skin.Noise(29)(places * np.array([1, 0.2, 1], np.float32), 5))
        socket = np.exp(-(edge / 3.5) ** 2)
        depth = np.where(scales < 9, 4.0 * np.clip(scales, 0, 1.4) + 1.8 * fibre - 1.2 * socket - 3.5 * wall + 24 * rise, 7)
        wound, around = (encode(np.where(attached, x, 9)) for x in (scales + 0.06 * socket, scales - 0.10 - 0.5 * (fibre - 0.5) + 0.7 * wall))
        halves.append([image(wound), image(around), *tilt_of(skin.blur(image(depth), 0.8))])
        print('side', side, 'done', flush=True)
    skin.save('T_Dragon_Wounds', *(np.concatenate(pair, 1) for pair in zip(*halves)))


if __name__ == '__main__':
    make()
