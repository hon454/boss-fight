# Makes the stone debris of the dragon's impacts: eleven pieces of the arena's floor slabs and one atlas for all of them.
#   blender -b --factory-startup --python debris_meshes.py
# Reads one scan (rock_face_03, CC0, Poly Haven), the same one that the arena's floor uses. Everything else is computed here, with fixed seeds.
# Writes to Debris in the generated sources (shared_sources.py), from where Dragon/build_dragon_debris_fx.py imports:
#   SM_Debris_<name>.fbx     the pieces, Z up, the origin in the middle of the piece, the worn top of a slab at +Z
#   T_Debris_BC|N|ORM.png    2048, N in DirectX style. ORM: ambient occlusion, roughness, 0
#   meshes.json              triangles and sizes
# and context/out/debris_meshes/debris.blend, the pieces with the baked material, to look at.
import json
import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector

ROOT = os.path.dirname(os.path.abspath(__file__)).replace('\\', '/').rsplit('/SourceArt/', 1)[0]
sys.path.insert(0, ROOT + '/SourceArt/Authoring')
import shared_sources

GENERATED, OUT = shared_sources.generated_path('Debris'), ROOT + '/context/out/debris_meshes'
SCAN = shared_sources.shared_root() + '/Models/DesertArena/scans/rock_face_03/'
SIZE = 2048

# name: kind, seed, length x width x thickness in m, triangles, texels per m against the slabs
PIECES = {
    'Slab_A': ('slab', 11, (1.30, 0.95, 0.24), 560, 1.0),
    'Slab_B': ('slab', 23, (1.05, 0.72, 0.20), 480, 1.0),
    'Slab_C': ('slab', 37, (0.82, 0.60, 0.17), 400, 1.1),
    'Slab_D': ('slab', 45, (0.64, 0.34, 0.14), 320, 1.2),
    'Block_A': ('block', 53, (0.72, 0.58, 0.50), 480, 1.0),
    'Block_B': ('block', 61, (0.52, 0.40, 0.33), 360, 1.2),
    'Block_C': ('block', 74, (0.38, 0.27, 0.24), 300, 1.3),
    'Chip_A': ('chip', 83, (0.20, 0.15, 0.08), 60, 2.2),
    'Chip_B': ('chip', 97, (0.17, 0.10, 0.09), 48, 2.2),
    'Chip_C': ('chip', 104, (0.15, 0.12, 0.05), 40, 2.2),
    'Chip_D': ('chip', 118, (0.12, 0.07, 0.06), 28, 2.2),
}


# --- Noise

def _hash(i, seed):
    n = (i[..., 0] * 73856093) ^ (i[..., 1] * 19349663) ^ (i[..., 2] * 83492791) ^ (seed * 2654435761 & 0x7fffffff)
    n = (n ^ (n >> 13)) * 1274126177 & 0x7fffffff
    return ((n ^ (n >> 16)) & 0xffff) / 65535.0


def value_noise(p, seed):
    i = np.floor(p).astype(np.int64)
    f = p - i
    f = f * f * f * (f * (f * 6 - 15) + 10)
    out = np.zeros(len(p))
    for corner in range(8):
        o = np.array([corner & 1, corner >> 1 & 1, corner >> 2 & 1])
        out += np.prod(np.where(o, f, 1 - f), axis=1) * _hash(i + o, seed)
    return out * 2 - 1


def fbm(p, frequency, octaves, seed, rough=0.5):
    out = np.zeros(len(p))
    for o in range(octaves):
        out += rough ** o * value_noise(p * frequency * 2 ** o + 17.3 * o, seed + o)
    return out


def facets(p, normal, count, tilt, rng):
    """The height of a surface that broke along planes: every point belongs to the nearest seed, and each seed has a plane of its own."""
    low, high = p.min(0), p.max(0)
    seeds = low + rng.random((count, 3)) * (high - low)
    near = np.argmin(((p[:, None] - seeds[None]) ** 2).sum(2), axis=1)
    slopes = rng.normal(0, tilt, (count, 3))
    away = p - seeds[near]
    away -= normal * (away * normal).sum(1)[:, None]
    return (away * slopes[near]).sum(1) + rng.normal(0, tilt * 0.10 * (high - low).max() / count ** (1 / 3), count)[near]


def step(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


# --- The shapes

def cut(bm, point, normal):
    geometry = bm.verts[:] + bm.edges[:] + bm.faces[:]
    bmesh.ops.bisect_plane(bm, geom=geometry, plane_co=point, plane_no=normal, clear_outer=True)
    bmesh.ops.holes_fill(bm, edges=[e for e in bm.edges if e.is_boundary])


def body(kind, size, rng):
    """The clean solid: a box, cut by planes. A slab keeps its flat top and is cut steeply at the sides. A block is cut from all sides."""
    l, w, t = size
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0, matrix=Matrix.Diagonal((l * 1.25, w * 1.25, t, 1)))
    if kind == 'slab':
        count = rng.integers(6, 8)
        turns = np.sort((np.arange(count) + rng.uniform(-0.36, 0.36, count)) / count * 2 * math.pi)
        for a in turns:
            reach = rng.uniform(0.74, 1.0)
            out = Vector((math.cos(a), math.sin(a), rng.normal(0.0, 0.26)))
            cut(bm, Vector((math.cos(a) * l / 2 * reach, math.sin(a) * w / 2 * reach, 0)), out)
        # The slab came off its bed along slanted planes, so it is thin at one end.
        for _ in range(3):
            a = rng.uniform(0, 2 * math.pi)
            cut(bm, Vector((0, 0, -t * rng.uniform(0.32, 0.46))), Vector((math.cos(a) * rng.uniform(0.05, 0.2), math.sin(a) * rng.uniform(0.05, 0.2), -1)))
    else:
        # Uneven directions and depths: even ones make a ball.
        count = 10 if kind == 'block' else 7
        for n in range(count):
            z = 1 - 2 * (n + 0.5) / count
            a = n * 2.39996 + rng.uniform(-0.9, 0.9)
            r = math.sqrt(1 - z * z)
            d = Vector((r * math.cos(a), r * math.sin(a), z * 0.8 + rng.uniform(-0.25, 0.25))).normalized()
            reach = rng.uniform(0.50, 0.92)
            cut(bm, Vector((d.x * l / 2 * reach, d.y * w / 2 * reach, d.z * t / 2 * reach)), Vector((d.x / l, d.y / w, d.z / t)))
    return bm


def new_object(name, mesh):
    o = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(o)
    return o


def select(*objects):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[-1]


def apply(o, kind, **values):
    m = o.modifiers.new('m', kind)
    for key, value in values.items():
        setattr(m, key, value)
    select(o)
    bpy.ops.object.modifier_apply(modifier=m.name)


def coords(mesh, normals=False):
    p = np.empty(len(mesh.vertices) * 3)
    mesh.vertices.foreach_get('co', p)
    if not normals:
        return p.reshape(-1, 3)
    n = np.empty(len(mesh.vertices) * 3)
    mesh.vertex_normals.foreach_get('vector', n)
    return p.reshape(-1, 3), n.reshape(-1, 3)


def sculpt(name, kind, seed, size):
    """The detailed piece. The attribute 'worn' is 1 on the old top of the floor and 0 where the stone broke."""
    rng = np.random.default_rng(seed)
    l, w, t = size
    big = (l * w * t) ** (1 / 3)
    bm = body(kind, size, rng)
    if kind == 'slab':
        # A bite out of the outline: slabs do not break into convex pieces only.
        other = body('block', (l * 0.55, w * 0.55, t * 4), rng)
        a = rng.uniform(0, 2 * math.pi)
        bmesh.ops.translate(other, verts=other.verts, vec=(math.cos(a) * l * 0.60, math.sin(a) * w * 0.60, 0))
        bite = bpy.data.meshes.new('bite')
        other.to_mesh(bite)
        other.free()
    mesh = bpy.data.meshes.new(name + '_high')
    bm.to_mesh(mesh)
    bm.free()
    high = new_object(name + '_high', mesh)
    if kind == 'slab':
        tool = new_object('bite', bite)
        apply(high, 'BOOLEAN', object=tool, operation='DIFFERENCE', solver='EXACT')
        bpy.data.objects.remove(tool)
    apply(high, 'REMESH', mode='VOXEL', voxel_size=max(size) / (170 if kind != 'chip' else 70))
    p, n = coords(high.data, True)
    top = p[:, 2].max()
    worn = step(0.80, 0.94, n[:, 2]) * step(-0.10 * t, -0.03 * t, p[:, 2] - top) if kind != 'chip' else step(0.86, 0.96, n[:, 2]) * step(-0.12 * t, -0.04 * t, p[:, 2] - top)
    if kind == 'block':
        worn *= 1.0 if seed % 2 else 0.0
    # The broken faces: big planes, small planes on them, the beds of the sandstone, then grain.
    beds = p[:, 2] + 0.03 * big * fbm(p, 2.2 / big, 2, seed + 40)
    ledge = value_noise(np.stack([np.full(len(p), 3.7), np.full(len(p), 1.9), beds / (0.075 * big if kind != 'chip' else 0.3 * big)], 1), seed + 50)
    flat = np.sqrt(np.clip(1 - n[:, 2] ** 2, 0, 1))
    # A block is a few large planes with hard edges between them: much relief on it reads as crumpled paper.
    planes, chips, bed = (0.15, 0.20, 0.028) if kind == 'slab' else (0.07, 0.09, 0.010)
    broken = (facets(p, n, 26, planes, rng) + 0.7 * facets(p, n, 130, chips, rng) + bed * big * np.sign(ledge) * np.abs(ledge) ** 0.45 * flat
              + 0.012 * big * fbm(p, 9 / big, 4, seed + 60, 0.55))
    old = 0.007 * big * fbm(p, 3 / big, 5, seed + 70, 0.6) - 0.020 * big * step(0.20, 0.55, fbm(p, 4.2 / big, 3, seed + 80))
    p2 = p + n * (broken * (1 - worn) + old * worn)[:, None]
    high.data.vertices.foreach_set('co', p2.ravel())
    high.data.update()
    # Two passes take the stairs of the planes off without rounding the edges.
    apply(high, 'SMOOTH', factor=0.35, iterations=1)
    layer = high.data.attributes.new('worn', 'FLOAT', 'POINT')
    layer.data.foreach_set('value', worn.astype(np.float32))
    for polygon in high.data.polygons:
        polygon.use_smooth = True
    return high


def close(mesh):
    """The reduction can leave a triangle out."""
    bm = bmesh.new()
    bm.from_mesh(mesh)
    open_edges = [e for e in bm.edges if e.is_boundary]
    if open_edges:
        bmesh.ops.holes_fill(bm, edges=open_edges)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    left = [e for e in bm.edges if not e.is_manifold]
    if left:
        raise RuntimeError('%s still has %d open edges' % (mesh.name, len(left)))
    print(mesh.name, 'open edges closed:', len(open_edges))
    bm.to_mesh(mesh)
    bm.free()


def reduce(high, name, triangles):
    low = new_object('SM_Debris_' + name, high.data.copy())
    low.data.name = low.name
    count = sum(len(p.vertices) - 2 for p in low.data.polygons)
    apply(low, 'DECIMATE', ratio=triangles / count, use_collapse_triangulate=True)
    close(low.data)
    apply(low, 'TRIANGULATE')
    middle = coords(low.data)
    middle = Vector((middle.min(0) + middle.max(0)) / 2)
    for o in (high, low):
        o.data.transform(Matrix.Translation(-middle))
    for name_ in [a.name for a in low.data.attributes if a.name == 'worn']:
        low.data.attributes.remove(low.data.attributes[name_])
    return low


def unwrap(lows):
    for low, density in lows:
        select(low)
        bpy.ops.object.mode_set(mode='EDIT')
        bpy.ops.mesh.select_all(action='SELECT')
        bpy.ops.uv.smart_project(angle_limit=math.radians(52), island_margin=0.0, area_weight=0.3, correct_aspect=False, scale_to_bounds=False)
        bpy.ops.uv.select_all(action='SELECT')
        bpy.ops.uv.average_islands_scale()
        bpy.ops.object.mode_set(mode='OBJECT')
        # The same texels per m on every piece, times its density.
        me = low.data
        uv = np.empty(len(me.loops) * 2)
        me.uv_layers.active.data.foreach_get('uv', uv)
        uv = uv.reshape(-1, 2)
        tri = uv.reshape(-1, 3, 2)
        a, b = tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]
        area = np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]).sum() / 2
        uv *= density * math.sqrt(sum(p.area for p in me.polygons) / area) * 0.1
        me.uv_layers.active.data.foreach_set('uv', uv.ravel())
    objects = [low for low, _ in lows]
    select(*objects)
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True, scale=True, margin_method='FRACTION', margin=0.0025, shape_method='CONCAVE')
    bpy.ops.uv.seams_from_islands(mark_seams=True, mark_sharp=True)
    bpy.ops.object.mode_set(mode='OBJECT')
    for low in objects:
        for polygon in low.data.polygons:
            polygon.use_smooth = True


# --- The bake

class Nodes:
    def __init__(self, tree):
        self.t = tree
        tree.nodes.clear()

    def n(self, kind, inputs=None, **values):
        node = self.t.nodes.new('ShaderNode' + kind)
        for key, value in values.items():
            setattr(node, key, value)
        for key, value in (inputs or {}).items():
            socket = node.inputs[key]
            if isinstance(value, bpy.types.NodeSocket):
                self.t.links.new(value, socket)
            else:
                socket.default_value = value
        return node

    def math(self, op, a, b=0.0):
        return self.n('Math', {0: a, 1: b}, operation=op).outputs[0]

    def ramp(self, x, a, b, low=0.0, high=1.0):
        return self.n('MapRange', {'Value': x, 'From Min': a, 'From Max': b, 'To Min': low, 'To Max': high}, interpolation_type='SMOOTHSTEP').outputs[0]

    def mix(self, factor, a, b, blend='MIX'):
        node = self.n('Mix', data_type='RGBA', blend_type=blend)
        for index, value in ((0, factor), (6, a), (7, b)):
            if isinstance(value, bpy.types.NodeSocket):
                self.t.links.new(value, node.inputs[index])
            else:
                node.inputs[index].default_value = value if index == 0 else (*value, 1.0)
        return node.outputs[2]


def stone_material(offset, big):
    """The colors of the arena's floor (floor.hlsl): the scan with less saturation, sand in its hollows, the whole darkened as the game's floor is.
    The broken faces are fresh stone: lighter and warmer, with the beds of the sandstone across them."""
    m = bpy.data.materials.new('stone')
    m.use_nodes = True
    k = Nodes(m.node_tree)
    place = k.n('VectorMath', {0: k.n('TexCoord').outputs['Object'], 1: offset}, operation='ADD').outputs[0]
    face = k.n('TexImage', {0: k.n('VectorMath', {0: place, 'Scale': 1 / 2.0}, operation='SCALE').outputs[0]}, projection='BOX', projection_blend=0.25)
    face.image = bpy.data.images.load(SCAN + 'Diffuse.jpg', check_existing=True)
    color = k.n('HueSaturation', {'Saturation': 0.62, 'Value': 1.12, 'Color': face.outputs[0]}).outputs[0]
    worn = k.n('Attribute', attribute_name='worn').outputs['Fac']

    def noise(scale, detail=4.0, w=0.0):
        return k.n('TexNoise', {'Vector': place, 'W': w, 'Scale': scale, 'Detail': detail}, noise_dimensions='4D').outputs[0]
    # The worn top.
    old = k.mix(k.ramp(noise(1.6), 0.40, 0.66, 0.0, 0.55), color, k.mix(1.0, color, (0.58, 0.55, 0.52), 'MULTIPLY'))
    old = k.mix(1.0, old, (0.86, 0.77, 0.68), 'MULTIPLY')
    sand = k.mix(noise(3.0, w=3.0), (0.27, 0.198, 0.116), (0.40, 0.298, 0.172))
    old = k.mix(k.ramp(noise(5.0, w=7.0), 0.46, 0.66, 0.0, 0.85), old, sand)
    # The fresh breaks.
    height = k.n('SeparateXYZ', {0: place}).outputs[2]
    bands = k.n('TexNoise', {'Vector': k.n('CombineXYZ', {0: k.math('MULTIPLY', noise(1.2, 2.0, 11.0), 0.6), 2: k.math('MULTIPLY', height, 9.0 / max(big, 0.25))}).outputs[0], 'Scale': 1.0, 'Detail': 3.0}).outputs[0]
    new = k.mix(1.0, color, (2.05, 1.86, 1.60), 'MULTIPLY')
    new = k.mix(k.ramp(bands, 0.42, 0.62, 0.0, 0.5), new, k.mix(1.0, new, (0.66, 0.54, 0.44), 'MULTIPLY'))
    new = k.mix(k.ramp(noise(26.0, 3.0, 5.0), 0.5, 0.7, 0.0, 0.35), new, k.mix(1.0, new, (1.35, 1.32, 1.25), 'MULTIPLY'))
    color = k.mix(worn, new, old)
    # Edges are chipped and pale, hollows hold dirt.
    point = k.n('NewGeometry').outputs['Pointiness']
    color = k.mix(k.ramp(point, 0.505, 0.60, 0.0, 0.55), color, k.mix(1.0, color, (1.5, 1.45, 1.36), 'MULTIPLY'))
    color = k.mix(k.ramp(point, 0.40, 0.495, 0.75, 0.0), color, k.mix(1.0, color, (0.42, 0.36, 0.31), 'MULTIPLY'))
    color = k.mix(1.0, color, (0.69, 0.645, 0.63), 'MULTIPLY')
    rough = k.n('Mix', {0: worn, 2: 0.86, 3: 0.93}).outputs[0]
    k.n('OutputMaterial', {0: k.n('Emission', {0: color}).outputs[0]}, name='color')
    k.n('OutputMaterial', {0: k.n('Emission', {0: rough}).outputs[0]}, name='rough')
    lit = k.n('BsdfDiffuse')
    k.n('OutputMaterial', {0: lit.outputs[0]}, name='lit')
    return m


def use_output(material, name):
    for node in material.node_tree.nodes:
        if node.type == 'OUTPUT_MATERIAL':
            node.is_active_output = node.name == name


def bake(pairs):
    scene = bpy.context.scene
    scene.render.engine = 'CYCLES'
    try:
        preferences = bpy.context.preferences.addons['cycles'].preferences
        preferences.compute_device_type = 'OPTIX'
        preferences.get_devices()
        for device in preferences.devices:
            device.use = device.type == 'OPTIX'
        scene.cycles.device = 'GPU'
    except Exception as error:
        print('no GPU', error)
    images = {name: bpy.data.images.new('T_Debris_' + name, SIZE, SIZE, alpha=False, is_data=name != 'BC', float_buffer=name == 'BC_') for name in ('BC', 'N', 'AO', 'R')}
    target = bpy.data.materials.new('target')
    target.use_nodes = True
    node = target.node_tree.nodes.new('ShaderNodeTexImage')
    target.node_tree.nodes.active = node
    settings = scene.render.bake
    settings.use_selected_to_active, settings.use_clear, settings.margin, settings.margin_type = True, False, 10, 'EXTEND'
    settings.normal_g = 'NEG_Y'
    scene.world = scene.world or bpy.data.worlds.new('w')
    for name, kind, output, samples in (('N', 'NORMAL', 'lit', 8), ('AO', 'AO', 'lit', 64), ('BC', 'EMIT', 'color', 16), ('R', 'EMIT', 'rough', 4)):
        scene.cycles.samples = samples
        node.image = images[name]
        for low, high, size in pairs:
            use_output(high.data.materials[0], output)
            low.data.materials.clear()
            low.data.materials.append(target)
            select(high, low)
            reach = 0.07 * max(size)
            bpy.ops.object.bake(type=kind, use_selected_to_active=True, cage_extrusion=reach, max_ray_distance=reach * 2.2, use_clear=False, margin=10)
    out = {}
    for name, image in images.items():
        pixels = np.empty(SIZE * SIZE * 4, np.float32)
        image.pixels.foreach_get(pixels)
        out[name] = pixels.reshape(SIZE, SIZE, 4)
    orm = np.ones((SIZE, SIZE, 4), np.float32)
    orm[..., 0], orm[..., 1], orm[..., 2] = out['AO'][..., 0], out['R'][..., 0], 0.0
    # Where no piece lies: the mean color, so that far mips do not darken the edges.
    images['ORM'] = bpy.data.images.new('T_Debris_ORM', SIZE, SIZE, alpha=False, is_data=True)
    images['ORM'].pixels.foreach_set(orm.ravel())
    empty = out['BC'][..., :3].sum(2) == 0
    out['BC'][empty, :3] = out['BC'][~empty, :3].mean(0)
    images['BC'].pixels.foreach_set(out['BC'].ravel())
    empty = out['N'][..., :3].sum(2) == 0
    out['N'][empty, :3] = (0.5, 0.5, 1.0)
    images['N'].pixels.foreach_set(out['N'].ravel())
    for name in ('BC', 'N', 'ORM'):
        images[name].filepath_raw = GENERATED + '/T_Debris_%s.png' % name
        images[name].file_format = 'PNG'
        images[name].save()
    print('mean color, sRGB', np.round(out['BC'][~empty, :3].mean(0), 3), 'used', round(1 - empty.mean(), 3))
    return images


def baked_material(images):
    m = bpy.data.materials.new('M_Debris')
    m.use_nodes = True
    k = Nodes(m.node_tree)
    color, normal, orm = [k.n('TexImage', image=bpy.data.images.load(GENERATED + '/T_Debris_%s.png' % name)) for name in ('BC', 'N', 'ORM')]
    normal.image.colorspace_settings.name = orm.image.colorspace_settings.name = 'Non-Color'
    # The map has the green of DirectX.
    s = k.n('SeparateColor', {0: normal.outputs[0]})
    gl = k.n('CombineColor', {0: s.outputs[0], 1: k.math('SUBTRACT', 1.0, s.outputs[1]), 2: s.outputs[2]}).outputs[0]
    o = k.n('SeparateColor', {0: orm.outputs[0]})
    shade = k.mix(1.0, color.outputs[0], k.n('CombineColor', {0: o.outputs[0], 1: o.outputs[0], 2: o.outputs[0]}).outputs[0], 'MULTIPLY')
    b = k.n('BsdfPrincipled', {'Base Color': k.mix(0.5, color.outputs[0], shade), 'Roughness': o.outputs[1], 'Normal': k.n('NormalMap', {'Color': gl}).outputs[0], 'Specular IOR Level': 0.25})
    k.n('OutputMaterial', {0: b.outputs[0]})
    return m


def main():
    for folder in (GENERATED, OUT):
        os.makedirs(folder, exist_ok=True)
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o)
    pairs, lows, facts = [], [], {}
    for index, (name, (kind, seed, size, triangles, density)) in enumerate(PIECES.items()):
        high = sculpt(name, kind, seed, size)
        low = reduce(high, name, triangles)
        big = (size[0] * size[1] * size[2]) ** (1 / 3)
        high.data.materials.clear()
        low.data.materials.clear()
        high.data.materials.append(stone_material((index * 3.17 + 0.4, index * 1.93, index * 0.71), big))
        for o in (high, low):
            o.location = (index * 3.0, 0, 0)
        pairs.append((low, high, size))
        lows.append((low, density))
        p = coords(low.data)
        facts[low.name] = {'triangles': len(low.data.polygons), 'size_cm': [round(float(v) * 100, 1) for v in p.max(0) - p.min(0)]}
        print(low.name, facts[low.name], len(high.data.polygons), flush=True)
    bpy.context.view_layer.update()
    unwrap(lows)
    images = bake(pairs)
    material = baked_material(images)
    for low, high, _ in pairs:
        low.data.materials.clear()
        low.data.materials.append(material)
        bpy.data.objects.remove(high)
        low.location = (0, 0, 0)
        select(low)
        # As in Arena/export_arena_blend.py.
        bpy.ops.export_scene.fbx(filepath=GENERATED + '/%s.fbx' % low.name, use_selection=True, object_types={'MESH'}, mesh_smooth_type='OFF', use_mesh_modifiers=False, add_leaf_bones=False, bake_anim=False)
    for block in (bpy.data.meshes, bpy.data.materials, bpy.data.images):
        for item in [i for i in block if not i.users]:
            block.remove(item)
    json.dump(facts, open(GENERATED + '/meshes.json', 'w'), indent=1)
    bpy.ops.wm.save_as_mainfile(filepath=OUT + '/debris.blend', compress=True)
    print('done', sum(f['triangles'] for f in facts.values()))


if __name__ == '__main__':
    main()
