"""Fits the dragon's collision capsules by rule. Local Python (numpy, scipy); matplotlib only for the pictures.

    python fit_dragon_bodies.py <export.json> [--out dragon_bodies.json] [--pictures <folder>]

The export comes from build_dragon_bodies.py (export). Pose: the first frame of AS_Dragon_BattleReady, component space.

Rule
  * One capsule per large segment (torso, neck, head, jaw, leg and tail segments, wing arm bones), one per front palm and
    one per digit. Twigs such as the wing tips, fins and eyelids get none.
  * Axis candidates: bone to next bone, and the principal axis of the segment's own vertices (central 90, 80, 60 and 40 %).
  * Radius: the largest one, in 2 cm steps, whose surface stays within the threshold. A surface sample counts when it lies
    outside the mesh. Its deviation is the distance to the nearest mesh vertex.
  * The bone axis wins when its radius reaches THIN, so that neighbouring capsules meet at the joint. Otherwise the bone line
    runs along the skin, and the candidate that leaves the segment's own vertices least exposed (mean distance outside the
    capsule) wins. Ties go to the first one.
"""
import argparse, json, math, os
import numpy as np
from scipy import ndimage
from scipy.spatial import cKDTree

STEP, MIN_RADIUS, MAX_RADIUS = 2.0, 4.0, 400.0
THIN = 20.0
VOXEL, CLOSE = 8.0, 3
SPANS = (90, 80, 60, 40)
TAIL_END = 'TAIL_END'


def segments():
    """(body bone, axis from, axis to, bones whose vertices belong to the segment; None: the body bone and its unclaimed children)."""
    seg = [('Pelvis', 'Pelvis', 'Spine_01', None), ('Spine_01', 'Spine_01', 'Spine_02', None), ('Spine_02', 'Spine_02', 'Spine_03', None),
           ('Spine_03', 'Spine_03', 'Neck_01', None), ('Neck_01', 'Neck_01', 'Neck_02', None), ('Neck_02', 'Neck_02', 'Neck_03', None),
           ('Neck_03', 'Neck_03', 'Head', None), ('Head', 'Head', ('Nose_l', 'Nose_r'), None), ('Jaw', 'Jaw', 'Tongue_03', None)]
    for s in ('_l', '_r'):
        seg += [(a + s, a + s, b + s, None) for a, b in (
            ('Upperarm', 'Lowerarm'), ('Lowerarm', 'Hand'), ('Hand', 'Carpals'),
            ('Thigh', 'Calf'), ('Calf', 'Tarsus'), ('Tarsus', 'Ball'), ('Ball', 'Toe_02'),
            ('Wing_01', 'Wing_02'), ('Wing_02', 'Wing_03'))]
        seg.append(('Carpals' + s, None, None, ('Carpals' + s, 'MetaCarpals' + s)))
        seg += [(d + s, None, None, (d + s,)) for d in ('Middle_01', 'Index_01', 'Thumb_01', 'Toe_01', 'Toe_02', 'Toe_03')]
    seg += [('Tail_%02d' % k, 'Tail_%02d' % k, 'Tail_%02d' % (k + 1) if k < 8 else TAIL_END, None) for k in range(1, 9)]
    return seg


FEET = {'front_l': ('Carpals_l', 'MetaCarpals_l', 'Middle_01_l', 'Index_01_l', 'Thumb_01_l'), 'front_r': ('Carpals_r', 'MetaCarpals_r', 'Middle_01_r', 'Index_01_r', 'Thumb_01_r'),
        'hind_l': ('Toe_01_l', 'Toe_02_l', 'Toe_03_l'), 'hind_r': ('Toe_01_r', 'Toe_02_r', 'Toe_03_r')}


def rotate(q, v):
    u, w = np.asarray(q[:3], float), float(q[3])
    t = 2.0 * np.cross(u, np.asarray(v, float))
    return v + w * t + np.cross(u, t)


def unrotate(q, v):
    return rotate((-q[0], -q[1], -q[2], q[3]), v)


class Dragon:
    def __init__(self, d):
        self.names, self.parent = d['bones'], d['parents']
        self.ref = {n: (np.array(t[:3]), t[3:7]) for n, t in d['ref'].items()}
        self.pose = {n: (np.array(t[:3]), t[3:7]) for n, t in d['pose'].items()}
        V0, self.T = np.array(d['vertices'], float), np.array(d['triangles'], int)
        acc = np.zeros_like(V0)
        bone = np.array([w[0] for ws in d['weights'] for w in ws]); weight = np.array([w[1] for ws in d['weights'] for w in ws])
        vert = np.array([i for i, ws in enumerate(d['weights']) for _ in ws])
        for b in np.unique(bone):
            m, (tr, qr), (ti, qi) = bone == b, self.ref[self.names[b]], self.pose[self.names[b]]
            p = rotate(qi, unrotate(qr, V0[vert[m]] - tr)) + ti
            np.add.at(acc, vert[m], weight[m][:, None] * p)
        self.V = acc / np.bincount(vert, weights=weight, minlength=len(V0))[:, None]
        self.dominant = [self.names[max(ws, key=lambda w: w[1])[0]] for ws in d['weights']]
        self.tree = cKDTree(self.V)
        self._voxelize()

    def _voxelize(self):
        V, T = self.V, self.T
        pad = VOXEL * (CLOSE + 3)
        self.lo = V.min(0) - pad
        self.shape = ((V.max(0) + pad - self.lo) / VOXEL).astype(int) + 1
        wall = np.zeros(self.shape, bool)
        a, b, c = V[T[:, 0]], V[T[:, 1]], V[T[:, 2]]
        edge = np.maximum.reduce([np.linalg.norm(b - a, axis=1), np.linalg.norm(c - b, axis=1), np.linalg.norm(a - c, axis=1)])
        count = np.clip(np.ceil(edge / (VOXEL * 0.5)).astype(int), 1, 64)
        for n in np.unique(count):
            m = count == n
            g = np.array([(i / n, j / n) for i in range(n + 1) for j in range(n + 1 - i)])
            p = a[m][:, None] * (1 - g.sum(1))[None, :, None] + b[m][:, None] * g[None, :, :1] + c[m][:, None] * g[None, :, 1:]
            i = ((p.reshape(-1, 3) - self.lo) / VOXEL).astype(int)
            wall[i[:, 0], i[:, 1], i[:, 2]] = True
        solid = ndimage.binary_fill_holes(ndimage.binary_dilation(wall, iterations=CLOSE))
        self.solid = ndimage.binary_erosion(solid, iterations=CLOSE) | wall

    def inside(self, P):
        i = np.clip(((P - self.lo) / VOXEL).astype(int), 0, self.shape - 1)
        return self.solid[i[:, 0], i[:, 1], i[:, 2]]

    def deviation(self, A, B, r):
        P = surface(A, B, r)
        P = P[~self.inside(P)]
        return float(self.tree.query(P)[0].max()) if len(P) else 0.0

    def owned(self, body, bones, claimed):
        def owner(n):
            while n not in claimed and self.parent[n]:
                n = self.parent[n]
            return n
        return self.V[[(n in bones) if bones else (owner(n) == body) for n in self.dominant]]

    def point(self, name):
        if isinstance(name, tuple):
            return np.mean([self.pose[n][0] for n in name], axis=0)
        return self.pose[name][0]


def surface(A, B, r, around=24, along=10, cap=4):
    a = (B - A) / np.linalg.norm(B - A)
    h = np.array([1.0, 0, 0]) if abs(a[0]) < 0.9 else np.array([0, 1.0, 0])
    u = np.cross(a, h); u /= np.linalg.norm(u)
    w = np.cross(a, u)
    th = np.linspace(0, 2 * math.pi, around, endpoint=False)
    ring = np.outer(np.cos(th), u) + np.outer(np.sin(th), w)
    P = [A + (B - A) * k / (along - 1) + r * ring for k in range(along)]
    for end, sign in ((A, -1.0), (B, 1.0)):
        for phi in np.linspace(0, math.pi / 2, cap + 1)[1:-1]:
            P.append(end + sign * a * r * math.sin(phi) + r * math.cos(phi) * ring)
        P.append((end + sign * a * r)[None])
    return np.vstack(P)


def outside(P, A, B, r):
    """Signed distance from points to a capsule surface."""
    d = B - A
    t = np.clip((P - A) @ d / (d @ d), 0, 1)
    return np.linalg.norm(P - (A + t[:, None] * d), axis=1) - r


def candidates(dragon, body, start, end, own):
    if start:
        A = dragon.point(start)
        if end == TAIL_END:
            d = dragon.point('Tail_08') - dragon.point('Tail_07')
            d /= np.linalg.norm(d)
            yield 'bones', A, A + d * max(float(((own - A) @ d).max()) * 0.8, 50.0)
        else:
            yield 'bones', A, dragon.point(end)
    c = own.mean(0)
    u = np.linalg.svd(own - c, full_matrices=False)[2][0]
    u *= np.sign(u[np.argmax(np.abs(u))])
    s = (own - c) @ u
    for span in SPANS:
        lo, hi = np.percentile(s, (100 - span) / 2), np.percentile(s, (100 + span) / 2)
        yield 'vertices_%d' % span, c + u * lo, c + u * hi


def fit(dragon, threshold):
    seg = segments()
    claimed = {s[0] for s in seg} | {b for s in seg if s[3] for b in s[3]}
    out = []
    for body, start, end, bones in seg:
        own, best = dragon.owned(body, bones, claimed), None
        tried = []
        for axis, A, B in candidates(dragon, body, start, end, own):
            r, dev = None, dragon.deviation(A, B, MIN_RADIUS)
            tried.append([axis, round(dev, 1)])
            for n in np.arange(MIN_RADIUS, MAX_RADIUS + STEP, STEP):
                d = dragon.deviation(A, B, n)
                if d > threshold:
                    break
                r, dev = float(n), d
            if r is None:
                continue
            cost = float(np.maximum(outside(own, A, B, r), 0).mean())
            if best is None or cost < best['cost'] - 1e-6:
                best = {'bone': body, 'axis': axis, 'A': A, 'B': B, 'radius': r, 'length': float(np.linalg.norm(B - A)), 'deviation': dev, 'cost': cost}
            if axis == 'bones' and r >= THIN:
                break
        out.append(best or {'bone': body, 'radius': None, 'tried': tried})
    return out


def to_bone(dragon, b):
    """Capsule centre and Z axis in the bone's space, and the rotator whose Z axis is that axis."""
    t, q = dragon.pose[b['bone']]
    c, z = unrotate(q, (b['A'] + b['B']) / 2 - t), unrotate(q, (b['B'] - b['A']) / b['length'])
    h = np.array([1.0, 0, 0]) if abs(z[0]) < 0.9 else np.array([0, 1.0, 0])
    x = np.cross(h, z); x /= np.linalg.norm(x)
    y = np.cross(z, x)
    pitch, yaw = math.atan2(x[2], math.hypot(x[0], x[1])), math.atan2(x[1], x[0])
    sy = np.array([-math.sin(yaw), math.cos(yaw), 0.0])
    sz = np.array([-math.sin(pitch) * math.cos(yaw), -math.sin(pitch) * math.sin(yaw), math.cos(pitch)])
    roll = math.atan2(z @ sy, y @ sy)
    return [round(float(v), 3) for v in c], [round(math.degrees(v), 3) for v in (pitch, yaw, roll)], [round(float(v), 5) for v in z]


def feet(dragon, bodies):
    dom, res = np.array(dragon.dominant), {}
    for foot, bones in FEET.items():
        P = dragon.V[np.isin(dom, bones)]
        o = np.min([outside(P, b['A'], b['B'], b['radius']) for b in bodies], axis=0)
        res[foot] = {'vertices': len(P), 'max': round(float(o.max()), 1), 'median': round(float(np.median(o)), 1)}
    return res


def manifest(dragon, source, threshold):
    bodies = fit(dragon, threshold)
    made = [b for b in bodies if b['radius']]
    rows = []
    for b in made:
        centre, rotation, axis = to_bone(dragon, b)
        rows.append({'bone': b['bone'], 'shape': 'capsule', 'radius': b['radius'], 'length': round(b['length'], 1), 'center': centre, 'rotation_pyr': rotation,
                     'axis': axis, 'axis_rule': b['axis'], 'deviation': round(b['deviation'], 1),
                     'bottom': round(float(min(b['A'][2], b['B'][2]) - b['radius']), 1),
                     'component_a': [round(float(v), 1) for v in b['A']], 'component_b': [round(float(v), 1) for v in b['B']]})
    return {'mesh': source['mesh'], 'pose': source['animation'] + ' frame 0', 'threshold_cm': threshold, 'body_count': len(rows),
            'failed': [{'bone': b['bone'], 'tried': b['tried']} for b in bodies if not b['radius']], 'toes_outside_cm': feet(dragon, made), 'bodies': rows}


def pictures(dragon, data, folder):
    import matplotlib
    matplotlib.use('Agg')
    import matplotlib.pyplot as plt
    from matplotlib.collections import PolyCollection
    from matplotlib.patches import Polygon
    from scipy.spatial import ConvexHull
    os.makedirs(folder, exist_ok=True)
    V, T, dom = dragon.V, dragon.T, np.array(dragon.dominant)
    views = {'side': (1, 2), 'front': (0, 2), 'below': (0, 1)}
    foot = {f: V[np.isin(dom, b)] for f, b in FEET.items()}
    shots = [(v, v, None) for v in views] + [('%s_%s' % (f, v), v, P) for f, P in foot.items() for v in ('side', 'below')]
    for name, view, focus in shots:
        i, j = views[view]
        P = V if focus is None else focus
        pad = 60 if focus is None else 90
        fig, ax = plt.subplots(figsize=(16, 10), dpi=100)
        ax.add_collection(PolyCollection(V[T][:, :, [i, j]], facecolors=(.5, .5, .5, .06 if focus is None else .15), edgecolors='none'))
        for n, b in enumerate(data['bodies']):
            S = surface(np.array(b['component_a']), np.array(b['component_b']), b['radius'])[:, [i, j]]
            c = plt.get_cmap('tab20')(n % 20)
            ax.add_patch(Polygon(S[ConvexHull(S).vertices], closed=True, facecolor=c[:3] + (.25,), edgecolor=c, lw=1.4))
        if j == 2:
            ax.axhline(0, color='k', lw=.8); ax.axhline(177.6, color='tab:red', lw=.8, ls='--')
        ax.set_xlim(P[:, i].min() - pad, P[:, i].max() + pad); ax.set_ylim(P[:, j].min() - pad, P[:, j].max() + pad); ax.set_aspect('equal')
        ax.set_title('%s: %d bodies, threshold %g cm (dashed: player capsule top 177.6 cm)' % (name, data['body_count'], data['threshold_cm']))
        fig.savefig(os.path.join(folder, 'shape_%s.png' % name), bbox_inches='tight'); plt.close(fig)


if __name__ == '__main__':
    here = os.path.dirname(os.path.abspath(__file__))
    a = argparse.ArgumentParser()
    a.add_argument('export'); a.add_argument('--out', default=os.path.join(here, 'dragon_bodies.json')); a.add_argument('--pictures'); a.add_argument('--threshold', type=float)
    a = a.parse_args()
    source = json.load(open(a.export, encoding='utf-8'))
    dragon = Dragon(source)
    data = manifest(dragon, source, a.threshold or source['threshold_cm'])
    with open(a.out, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(data, f, indent=1); f.write('\n')
    if a.pictures:
        pictures(dragon, data, a.pictures)
    print(json.dumps({k: data[k] for k in ('body_count', 'failed', 'toes_outside_cm')}))
    for b in data['bodies']:
        print('%-14s r %5.0f  L %5.0f  dev %4.1f  bottom %6.1f  %s' % (b['bone'], b['radius'], b['length'], b['deviation'], b['bottom'], b['axis_rule']))
