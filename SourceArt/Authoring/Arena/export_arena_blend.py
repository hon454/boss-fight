"""Exports the chosen arena scene (layout_E1_hd.blend) for build_arena_assets.py and build_arena_scene.py. The blend file is not saved.

blender -b G:/BossFightShared/Models/DesertArena/blend/layout_E1_hd.blend --disable-autoexec -P export_arena_blend.py -- <export folder>
Writes mesh/*.fbx, tex/* (the textures of the rock modules), scene.json (rocks, lights, mist) and one json per kind of scatter.
Blender (x, y, z) in m becomes Unreal (x, -y, z) in cm. The placements in the json files are already in Unreal's.
"""
import json
import math
import os
import sys
import time

import bmesh
import bpy
import numpy as np
from mathutils import Euler, Matrix, Vector

OUT = sys.argv[sys.argv.index('--') + 1].rstrip('/\\') + '/'
MODULE_TRIANGLES = 300000
STONE_TRIANGLES = 1500
t0 = time.time()
D = bpy.data
sc = bpy.context.scene
os.makedirs(OUT + 'mesh', exist_ok=True)
os.makedirs(OUT + 'tex', exist_ok=True)
# Every rock module is exported at this height in m. The scale of an instance is its height over this.
BASE = 20.0
MODS = ('horn_1', 'horn_2', 'horn_3', 'horn_4', 'flat_1', 'flat_2', 'flat_3', 'flat_4', 'block_1', 'rubble_1')
F = Matrix.Diagonal((1, -1, 1, 1))

def ue(M):
    """Location in cm, quaternion (x, y, z, w) and scale of a matrix, mirrored to Unreal's left-handed space."""
    l, q, s = (F @ M @ F).decompose()
    return ([l.x * 100, l.y * 100, l.z * 100], [q.x, q.y, q.z, q.w], [s.x, s.y, s.z])

def fbx(me, name, scale=1.0):
    me = me.copy()
    me.transform(Matrix.Scale(scale, 4))
    o = D.objects.new(name, me)
    sc.collection.objects.link(o)
    bpy.ops.object.select_all(action='DESELECT')
    o.select_set(True)
    bpy.context.view_layer.objects.active = o
    me.materials.clear()
    bpy.ops.export_scene.fbx(filepath=OUT + f'mesh/{name}.fbx', use_selection=True, object_types={'MESH'}, mesh_smooth_type='OFF', use_mesh_modifiers=False, add_leaf_bones=False, bake_anim=False)
    D.objects.remove(o)
    return me

def reduce(me, n):
    if len(me.polygons) <= n:
        return me
    o = D.objects.new('tmp', me.copy())
    sc.collection.objects.link(o)
    m = o.modifiers.new('d', 'DECIMATE')
    m.ratio = n / len(me.polygons)
    m.use_collapse_triangulate = True
    r = D.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get()))
    D.objects.remove(o)
    r.shade_smooth()
    return r


info = {'base_height_m': BASE, 'modules': {}, 'rocks': [], 'scatter': {}, 'lights': [], 'mist': []}

def dump(im, name):
    if im.packed_file:
        open(OUT + 'tex/' + name + os.path.splitext(im.filepath or im.name.split('.')[0] + '.png')[1].lower(), 'wb').write(im.packed_file.data)
    else:
        open(OUT + 'tex/' + name + os.path.splitext(im.filepath)[1].lower(), 'wb').write(open(bpy.path.abspath(im.filepath), 'rb').read())


for n in MODS:
    me = D.meshes['T_' + n]
    for q in me.materials[0].node_tree.nodes:
        if q.type == 'TEX_IMAGE':
            for k in ('basecolor', 'normal'):
                if k in q.image.name:
                    dump(q.image, f'T_{n}_{k}')
    r = reduce(me, MODULE_TRIANGLES)
    info['modules'][n] = {'source': len(me.polygons), 'tris': len(r.polygons)}
    fbx(r, 'SM_' + n, BASE)
    print('MOD', n, len(me.polygons), len(r.polygons), round(time.time() - t0), flush=True)
for o in sc.objects:
    if o.type != 'MESH':
        continue
    n = o.data.name.split('.')[0]
    if n.startswith('T_'):
        p, q, s = ue(o.matrix_world)
        info['rocks'].append([n[2:], o.users_collection[0].name[2:], p, q, [v / BASE for v in s], float(o.get('sc', 1)), float(o.get('bare', 0))])
print('ROCKS', len(info['rocks']))
# Stones, tufts and twigs: a point cloud each, with a rotation and a size per point.
for o in sc.objects:
    if not (o.modifiers and o.modifiers[0].type == 'NODES'):
        continue
    src = next((x for x in o.modifiers[0].node_group.nodes if x.type == 'OBJECT_INFO')).inputs['Object'].default_value
    me = o.data
    N = len(me.vertices)
    co, ro, si = (np.empty(N * 3, 'f'), np.empty(N * 3, 'f'), np.empty(N, 'f'))
    me.vertices.foreach_get('co', co)
    me.attributes['rot'].data.foreach_get('vector', ro)
    me.attributes['size'].data.foreach_get('value', si)
    co, ro = (co.reshape(-1, 3), ro.reshape(-1, 3))
    q = np.array([(lambda z: (z.x, z.y, z.z, z.w))((F.to_3x3() @ Euler(r).to_matrix() @ F.to_3x3()).to_quaternion()) for r in ro], 'f')
    json.dump([[round(float(v), 4) for v in r] for r in np.concatenate([co * np.array([100, -100, 100]), q, si[:, None]], 1)], open(OUT + o.name + '.json', 'w'))
    r = reduce(src.data, STONE_TRIANGLES if 'Stone' in o.name else 10 ** 9)
    fbx(r, 'SM_' + o.name)
    info['scatter'][o.name] = {'count': N, 'tris': sum((len(p.vertices) - 2 for p in r.polygons)), 'source': len(src.data.polygons)}
    print('SCATTER', o.name, info['scatter'][o.name], flush=True)
for o in sc.objects:
    if o.type != 'LIGHT':
        continue
    l = o.data
    p, _, _ = ue(o.matrix_world)
    d = o.matrix_world.to_3x3() @ Vector((0, 0, -1))
    cloud = 0.0
    if l.use_nodes:
        z = next((q for q in l.node_tree.nodes if q.type == 'TEX_NOISE'), None)
        cloud = z.inputs['Scale'].default_value if z else 0.0
    info['lights'].append(dict(name=o.name, type=l.type, pos=p, dir=[d.x, -d.y, d.z], energy=l.energy, color=list(l.color), angle=math.degrees(l.spot_size) if l.type == 'SPOT' else math.degrees(l.angle), soft=getattr(l, 'shadow_soft_size', 0), cloud=cloud))
for o in D.collections['E_Mist'].objects:
    m = o.data.materials[0].node_tree
    e = next((q for q in m.nodes if q.type == 'EMISSION')).inputs[0].default_value
    nm = 'SM_' + o.name.replace('.', '_')
    fbx(o.data, nm)
    info['mist'].append([nm, list(e)[:3]])
fbx(D.objects['Ground'].data, 'SM_Ground')
# The floor of the fight: a flat grid of 1 m cells, its rim pulled onto the outline of the floor in the scene.
P = np.empty(len(D.meshes['Floor'].vertices) * 3, 'f')
D.meshes['Floor'].vertices.foreach_get('co', P)
P = P.reshape(-1, 3)
az = (np.degrees(np.arctan2(P[:, 1], P[:, 0])) % 360).astype(int)
lim = np.zeros(360)
np.maximum.at(lim, az, np.hypot(P[:, 0], P[:, 1]))
n = 197
ax = np.linspace(-98, 98, n)
X, Y = np.meshgrid(ax, ax, indexing='ij')
rr = np.hypot(X, Y)
aa = (np.degrees(np.arctan2(Y, X)) % 360).astype(int)
L = lim[aa]
k = np.where(rr > L, L / np.maximum(rr, 1e-06), 1.0)
V = np.stack([X * k, Y * k, X * 0], 2).reshape(-1, 3)
inside = rr <= L
q = []
for i in range(n - 1):
    for j in range(n - 1):
        if inside[i:i + 2, j:j + 2].any():
            q.append((i * n + j, (i + 1) * n + j, (i + 1) * n + j + 1, i * n + j + 1))
me = D.meshes.new('F')
me.from_pydata(V.tolist(), [], q)
ul = me.uv_layers.new(name='UVMap')
vi = np.empty(len(me.loops), 'i4')
me.loops.foreach_get('vertex_index', vi)
ul.data.foreach_set('uv', ((V[vi, :2] + 98) / 196).astype('f4').ravel())
bm = bmesh.new()
bm.from_mesh(me)
loose = [v for v in bm.verts if not v.link_faces]
bmesh.ops.delete(bm, geom=loose, context='VERTS')
bmesh.ops.dissolve_degenerate(bm, dist=0.0001, edges=bm.edges)
bmesh.ops.triangulate(bm, faces=bm.faces)
bm.to_mesh(me)
fbx(me, 'SM_Floor')
json.dump(info, open(OUT + 'scene.json', 'w'))
print('DONE', round(time.time() - t0), 'lights', len(info['lights']))
