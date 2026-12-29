# Heaps sand against the foot of the rocks of the arena and strews small stones over it (spec Q-125). The rocks met the floor in a ruled line.
# Makes one mesh, SM_Arena_Drifts, a ring of sand that is computed from the rocks themselves, so no heap comes twice. Its material is M_Arena_Drift
# (build_arena_assets.py). The places of the stones go to context/out/arena/export/drifts.json. build_arena_scene.py places both, without collision.
# Run it after a change of the rocks in build_arena_scene.py, before build_dragon_arena.py, in the editor (execute_python), outside PIE:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); g['build']()
# The random numbers are seeded: a second run gives the same sand and the same stones. It takes about a minute.
import json
import math
import random

import unreal

SCENE = {'__name__': 'build_arena_scene'}
exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Arena/build_arena_scene.py', encoding='utf-8').read(), SCENE)
ASSETS = SCENE['ASSETS']
MESH = ASSETS['mesh_path']('SM_Drifts')
# The ring that is looked at, in cm from the centre. Nobody walks there: the player stops at 7500 (DA_Arena_Boundary). The sand rises from nothing at
# RISE[0] to its full height at RISE[1]. It is a film where the camera comes, which stays inside 8000.
INNER, OUTER = 7700.0, 9500.0
RISE = (7750.0, 8300.0)
# The cells of the map of the rocks: how many round the ring, how many outward. The mesh has FINER times as many each way, 15 cm a side.
AROUND, OUTWARD, FINER = 1800, 60, 2
# A cell is rock when these heights over the floor are inside one, in cm. The share of them is its value.
ROCK_HEIGHTS = (6.0, 30.0, 60.0)
# The map of the rocks is blurred over these lengths in cm. In a corner between rocks the blurred value is high and at a nose of a rock low, as sand lies.
NEAR_BLUR, WIDE_BLUR = 75.0, 270.0
# The height of the sand against a wall, from the poor places to the rich ones, the height of the thin skirt around it and how far the sand is sunk, in cm.
HEAP, SKIRT, SUNK = (12.0, 92.0), 21.0, 5.0
# The stones lie before the rocks and in the first gaps, up to STONE_OUTER cm from the centre.
STONES, STONE_OUTER, STONE_SEED = 12000, 9000.0, 125
# The radius of a stone in cm: the middle one, the spread of its logarithm, the smallest and the largest.
STONE_RADIUS = (4.4, 0.75, 1.5, 34.0)
STONE_KINDS = 9


def smooth(value, low, high):
    share = min(max((value - low) / (high - low), 0.0), 1.0)
    return share * share * (3.0 - 2.0 * share)


def lattice(x, y, seed):
    number = (x * 374761393 + y * 668265263 + seed * 1442695041) & 0xFFFFFFFF
    number = ((number ^ (number >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((number ^ (number >> 16)) & 0xFFFF) / 65535.0


def noise(x, y, size, seed):
    """Smooth noise from 0 to 1 with bumps about size cm wide."""
    x, y = x / size, y / size
    column, row = math.floor(x), math.floor(y)
    across, down = smooth(x - column, 0.0, 1.0), smooth(y - row, 0.0, 1.0)
    top = lattice(column, row, seed) * (1 - across) + lattice(column + 1, row, seed) * across
    bottom = lattice(column, row + 1, seed) * (1 - across) + lattice(column + 1, row + 1, seed) * across
    return top * (1 - down) + bottom * down


def place_of(turn, step):
    """The place of a point of the map of the rocks. Both numbers may lie between two points."""
    angle, radius = 2 * math.pi * turn / AROUND, INNER + (OUTER - INNER) * step / OUTWARD
    return radius * math.cos(angle), radius * math.sin(angle)


def inside_tests():
    spatial = unreal.GeometryScript_MeshSpatial
    options = unreal.GeometryScriptSpatialQueryOptions()
    tests = {}

    def test_of(module):
        if module not in tests:
            asset = unreal.load_asset(ASSETS['mesh_path']('SM_' + module))
            mesh = unreal.DynamicMesh()
            request = unreal.GeometryScriptMeshReadLOD()
            request.set_editor_property('lod_type', unreal.GeometryScriptLODType.SOURCE_MODEL)
            unreal.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(asset, mesh, unreal.GeometryScriptCopyMeshFromAssetOptions(), request)
            tree = next(value for value in spatial.build_bvh_for_mesh(mesh) if isinstance(value, unreal.GeometryScriptDynamicMeshBVH))
            tests[module] = (asset.get_bounds(), lambda point: any(value is True for value in spatial.is_point_inside_mesh(mesh, tree, point, options)))
        return tests[module]

    return test_of


def map_rocks(rocks):
    """How much of each point of the map is rock, from 0 to 1: a list of AROUND rows of OUTWARD + 1 values."""
    test_of = inside_tests()
    found = {}
    for rock in rocks:
        if rock[1] == 'Far':
            continue
        place = SCENE['transform'](*rock[2:5])
        bounds, inside = test_of(rock[0])
        middle, reach = place.transform_location(bounds.origin), bounds.sphere_radius * max(rock[4])
        distance = math.hypot(middle.x, middle.y)
        if distance - reach > OUTER or distance + reach < INNER or abs(middle.z) > reach + max(ROCK_HEIGHTS):
            continue
        turn, spread = math.atan2(middle.y, middle.x) / (2 * math.pi) * AROUND, reach / INNER / (2 * math.pi) * AROUND + 1
        first = max(math.floor((distance - reach - INNER) / (OUTER - INNER) * OUTWARD), 0)
        last = min(math.ceil((distance + reach - INNER) / (OUTER - INNER) * OUTWARD), OUTWARD)
        for around in range(math.floor(turn - spread), math.ceil(turn + spread) + 1):
            for step in range(first, last + 1):
                x, y = place_of(around, step)
                if math.hypot(x - middle.x, y - middle.y) > reach:
                    continue
                for bit, height in enumerate(ROCK_HEIGHTS):
                    key = (around % AROUND, step)
                    if found.get(key, 0) >> bit & 1:
                        continue
                    point = place.inverse_transform_location(unreal.Vector(x, y, height))
                    offset = point - bounds.origin
                    if abs(offset.x) < bounds.box_extent.x and abs(offset.y) < bounds.box_extent.y and abs(offset.z) < bounds.box_extent.z and inside(point):
                        found[key] = found.get(key, 0) | 1 << bit
    return [[bin(found.get((around, step), 0)).count('1') / len(ROCK_HEIGHTS) for step in range(OUTWARD + 1)] for around in range(AROUND)]


def blur(rows, length):
    size = (OUTER - INNER) / OUTWARD
    reach = math.ceil(2.5 * length / size)
    weights = [math.exp(-0.5 * (offset * size / length) ** 2) for offset in range(-reach, reach + 1)]
    total = sum(weights)
    weights = [(offset, weight / total) for offset, weight in zip(range(-reach, reach + 1), weights)]
    outward = [[sum(weight * row[min(max(step + offset, 0), OUTWARD)] for offset, weight in weights) for step in range(OUTWARD + 1)] for row in rows]
    return [[sum(weight * outward[(around + offset) % AROUND][step] for offset, weight in weights) for step in range(OUTWARD + 1)] for around in range(AROUND)]


def between(rows, turn, step):
    around, inner = math.floor(turn), min(math.floor(step), OUTWARD - 1)
    a, b = turn - around, step - inner
    low, high = rows[around % AROUND], rows[(around + 1) % AROUND]
    return (low[inner] * (1 - b) + low[inner + 1] * b) * (1 - a) + (high[inner] * (1 - b) + high[inner + 1] * b) * a


def height_at(near, wide, turn, step):
    """The height of the sand over the plane in cm. Below 0 it lies under the floor."""
    x, y = place_of(turn, step)
    # Bent by up to 150 cm to and fro, so the sand runs out in tongues and not along the line of the rocks.
    bent = step + ((noise(x, y, 420.0, 7) - 0.5) * 230.0 + (noise(x, y, 150.0, 8) - 0.5) * 70.0) * OUTWARD / (OUTER - INNER)
    close, around = between(near, turn, min(max(bent, 0.0), OUTWARD)), between(wide, turn, min(max(bent, 0.0), OUTWARD))
    rich = 0.6 * noise(x, y, 640.0, 1) + 0.4 * noise(x, y, 260.0, 2)
    heap = (HEAP[0] + (HEAP[1] - HEAP[0]) * smooth(rich, 0.25, 0.8)) * smooth(close, 0.05, 0.85) ** 1.2
    skirt = SKIRT * smooth(around, 0.03, 0.45) * smooth(noise(x, y, 230.0, 3), 0.15, 0.75)
    rough = (noise(x, y, 90.0, 4) - 0.5) * 5.0 + (noise(x, y, 38.0, 5) - 0.5) * 2.0
    return (heap + skirt + rough) * smooth(math.hypot(x, y) + (noise(x, y, 520.0, 9) - 0.5) * 420.0, *RISE) * smooth(math.hypot(x, y), RISE[0], RISE[0] + 150.0) - SUNK


def build_mesh(rock, near, wide):
    turns, steps = AROUND * FINER, OUTWARD * FINER
    heights = [[height_at(near, wide, around / FINER, step / FINER) for step in range(steps + 1)] for around in range(turns)]
    numbers, vertices, normals, triangles = {}, [], [], []

    def number_of(around, step):
        around %= turns
        if (around, step) not in numbers:
            x, y = place_of(around / FINER, step / FINER)
            radius = math.hypot(x, y)
            inner, outer = max(step - 1, 0), min(step + 1, steps)
            outward = (heights[around][outer] - heights[around][inner]) / ((outer - inner) * (OUTER - INNER) / steps)
            sideways = (heights[(around + 1) % turns][step] - heights[around - 1][step]) / (4 * math.pi * radius / turns)
            normal = unreal.Vector(-outward * x / radius + sideways * y / radius, -outward * y / radius - sideways * x / radius, 1.0)
            numbers[around, step] = len(vertices)
            vertices.append(unreal.Vector(x, y, heights[around][step]))
            normals.append(normal.normal())
        return numbers[around, step]

    for around in range(turns):
        for step in range(steps):
            corners = ((around, step), (around, step + 1), (around + 1, step + 1), (around + 1, step))
            if max(heights[turn % turns][outward] for turn, outward in corners) < -3.0 or between(near, around / FINER, step / FINER) > 0.985:
                continue
            a, b, c, d = (number_of(*corner) for corner in corners)
            triangles += [unreal.IntVector(a, c, b), unreal.IntVector(a, d, c)]
    buffers = unreal.GeometryScriptSimpleMeshBuffers()
    buffers.set_editor_properties({'vertices': vertices, 'normals': normals, 'triangles': triangles, 'uv0': [unreal.Vector2D(v.x / 200, v.y / 200) for v in vertices]})
    mesh = unreal.DynamicMesh()
    unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh, buffers)
    save_mesh(mesh)
    return len(triangles), max(max(row) for row in heights)


def save_mesh(mesh):
    if not unreal.EditorAssetLibrary.does_asset_exist(MESH):
        options = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
        options.set_editor_properties({'enable_recompute_normals': False, 'enable_recompute_tangents': False, 'enable_collision': False})
        unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(mesh, MESH, options)
    else:
        options = unreal.GeometryScriptCopyMeshToAssetOptions()
        options.set_editor_properties({'enable_recompute_normals': False, 'enable_recompute_tangents': False})
        unreal.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(mesh, unreal.load_asset(MESH), options, unreal.GeometryScriptMeshWriteLOD())
    asset = unreal.load_asset(MESH)
    nanite = asset.get_editor_property('nanite_settings')
    nanite.set_editor_property('enabled', True)
    unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).set_nanite_settings(asset, nanite, apply_changes=True)
    asset.set_material(0, unreal.load_asset(ASSETS['material_path']('M_Arena_Drift')))
    if not unreal.EditorAssetLibrary.save_loaded_asset(asset, False):
        raise RuntimeError('cannot save ' + MESH)


def strew(rock, near, wide):
    """The stones: for each kind a list of (x, y, z, quaternion (x, y, z, w), scale), in cm from the centre."""
    rng = random.Random(STONE_SEED)
    sizes = [unreal.load_asset(ASSETS['mesh_path']('SM_HStone_%d' % kind)).get_bounds() for kind in range(STONE_KINDS)]
    rows = [[] for _ in range(STONE_KINDS)]
    middle, spread, smallest, largest = STONE_RADIUS
    placed = 0
    while placed < STONES:
        turn, step = rng.uniform(0, AROUND), rng.uniform(0, (STONE_OUTER - INNER) / (OUTER - INNER) * OUTWARD)
        x, y = place_of(turn, step)
        close = between(near, turn, step)
        chance = smooth(close, 0.02, 0.35) * smooth(noise(x, y, 330.0, 6), 0.25, 0.75) * smooth(math.hypot(x, y), *RISE)
        if rng.random() > chance or between(rock, turn, step) > 0.3:
            continue
        radius = min(max(middle * math.exp(rng.gauss(0.0, spread)) * (0.7 + 0.8 * close), smallest), largest)
        kind = rng.randrange(STONE_KINDS)
        scale = radius / (sum(sizes[kind].box_extent.to_tuple()) / 3)
        # The meshes are thinnest upright. A stone lies on its flat side, turned any way and tipped a little.
        half_yaw, half_tip, toward = rng.uniform(0.0, math.pi), rng.gauss(0.0, 0.17), rng.uniform(0.0, 2 * math.pi)
        spin = unreal.MathLibrary.multiply_quat_quat(unreal.Quat(math.cos(toward) * math.sin(half_tip), math.sin(toward) * math.sin(half_tip), 0.0, math.cos(half_tip)),
                                                     unreal.Quat(0.0, 0.0, math.sin(half_yaw), math.cos(half_yaw)))
        # Sunk to a third. Beside the sand it lies on the floor.
        z = max(height_at(near, wide, turn, step), 0.0) + sizes[kind].box_extent.z * scale * 0.35
        rows[kind].append([round(value, 4) for value in (x, y, z, spin.x, spin.y, spin.z, spin.w, scale)])
        placed += 1
    return rows


def build():
    rocks, _ = SCENE['all_rocks'](ASSETS['scene']())
    rock = map_rocks(rocks)
    near, wide = blur(rock, NEAR_BLUR), blur(rock, WIDE_BLUR)
    triangles, highest = build_mesh(rock, near, wide)
    stones = strew(rock, near, wide)
    with open(ASSETS['EXPORT'] + 'drifts.json', 'w') as file:
        json.dump({'rocks': SCENE['mark_of'](rocks), 'stones': stones}, file)
    return {'triangles': triangles, 'highest_cm': round(highest, 1), 'stones': sum(map(len, stones)), 'rock_share': round(sum(map(sum, rock)) / AROUND / (OUTWARD + 1), 3)}
