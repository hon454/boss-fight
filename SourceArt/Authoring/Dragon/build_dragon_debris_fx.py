# Builds the stone debris of the dragon's impacts (Q-156) in Content/_BossFight/Dragon/FX/Debris: the pieces SM_Debris_* and their atlas
# T_Debris_*, the material M_Dragon_Debris and the systems NS_Dragon_Debris*: Large, Medium and Small, and Small's
# kin Blast (the fireball) and Step (a paw).
# The cues that throw the debris are in build_dragon_slam_fx.py, build_dragon_dive_fx.py, build_dragon_landing_fx.py, build_dragon_ground_fx.py and
# build_dragon_patterns.py: run those after a new system.
# SourceArt/Authoring/Debris/debris_meshes.py makes the pieces and the atlas, in the generated sources (shared_sources.py).
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); await g['build'](call_tool)
# A rerun fills the same assets again.
#
# How a piece moves is solved when it is born: a throw, two bounces on the plane of the floor and rest on its flat side. Each frame only reads that
# solution at the piece's age, so it does not depend on the frame rate and needs no collision. The floor is the height of the system. Niagara's
# Collision module holds a piece as a ball, on which a slab cannot come to lie.
import importlib
import json
import sys

import unreal

HERE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon'
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import build_dragon_roar_fx as roar

importlib.reload(roar)
shared_sources = roar.shared_sources

EAL = unreal.EditorAssetLibrary
FOLDER = roar.FX + '/Debris'
SYSTEM = FOLDER + '/NS_Dragon_Debris'
MATERIAL = 'M_Dragon_Debris'
# The dust of the dive goes thin in front of the camera: gone up to 3 m, whole from 10 m (Q-135).
DUST = roar.FX + '/M_Dragon_DiveSlamDust'
SLABS, BLOCKS, CHIPS = [['SM_Debris_%s_%s' % (kind, end) for end in ends] for kind, ends in (('Slab', 'ABCD'), ('Block', 'ABC'), ('Chip', 'ABCD'))]
SOURCE = 'Debris/%s'
SOURCES = [SOURCE % name for name in ['meshes.json', *('T_Debris_%s.png' % end for end in ('BC', 'N', 'ORM')), *(name + '.fbx' for name in SLABS + BLOCKS + CHIPS)]]
PIECES = json.load(open(shared_sources.generated(SOURCES)[0], encoding='utf-8'))

# --- Values. Lengths in m, times in s, angles in degrees, pairs are (from, to). Meshes, Count, Scale, Ring: how far from the middle a piece leaves the
# floor. Speed, Up: how fast and how steeply. Life: at its end the piece is gone. Small pieces go first, and each at a time of its own.
CLASSES = {
    'Small': {'Groups': {
        'Blocks': {'Meshes': [BLOCKS[2], SLABS[3], BLOCKS[1]], 'Count': 8, 'Scale': (0.5, 0.9), 'Ring': (1.1, 1.8), 'Speed': (2.8, 5.0), 'Up': (45, 74), 'Life': (6.0, 9.0)},
        'Chips': {'Meshes': CHIPS, 'Count': 26, 'Scale': (0.6, 1.3), 'Ring': (1.0, 1.9), 'Speed': (3.0, 6.6), 'Up': (42, 82), 'Life': (4.0, 7.0)},
        'Grit': {'Meshes': CHIPS[3:], 'Count': 44, 'Scale': (0.18, 0.45), 'Ring': (0.9, 1.9), 'Speed': (2.4, 6.8), 'Up': (30, 84), 'Life': (1.6, 3.0)}}},
    'Medium': {'Groups': {
        'Slabs': {'Meshes': SLABS[1:], 'Count': 10, 'Scale': (0.9, 1.6), 'Ring': (1.5, 2.5), 'Speed': (4.0, 6.4), 'Up': (48, 72), 'Life': (11.0, 15.0)},
        'Blocks': {'Meshes': BLOCKS, 'Count': 22, 'Scale': (0.6, 1.35), 'Ring': (1.2, 2.6), 'Speed': (4.5, 8.6), 'Up': (48, 78), 'Life': (9.0, 14.0)},
        'Chips': {'Meshes': CHIPS, 'Count': 70, 'Scale': (0.9, 2.2), 'Ring': (1.0, 2.7), 'Speed': (4.3, 10.5), 'Up': (44, 84), 'Life': (5.0, 9.0)},
        'Grit': {'Meshes': CHIPS[3:], 'Count': 90, 'Scale': (0.25, 0.65), 'Ring': (0.8, 2.7), 'Speed': (3.6, 11.0), 'Up': (36, 86), 'Life': (2.2, 4.0)}},
        'Dust': {'Column': {'Count': 18, 'Ring': (0.8, 2.4), 'Speed': (3.0, 7.0), 'Up': (50, 88), 'Size': (1.2, 3.4), 'Life': (0.9, 1.6), 'Opacity': 0.5, 'Delay': (0.05, 0.16)}}, 'DustShare': 1.0},
    'Large': {'Groups': {
        'Slabs': {'Meshes': SLABS[:3], 'Count': 20, 'Scale': (1.0, 1.7), 'Ring': (3.4, 6.2), 'Speed': (5.0, 8.6), 'Up': (50, 74), 'Life': (12.0, 15.0)},
        'Blocks': {'Meshes': BLOCKS, 'Count': 34, 'Scale': (0.8, 1.7), 'Ring': (3.0, 6.4), 'Speed': (6.0, 11.0), 'Up': (50, 80), 'Life': (10.0, 14.0)},
        'Chips': {'Meshes': CHIPS, 'Count': 120, 'Scale': (1.1, 3.0), 'Ring': (2.6, 6.6), 'Speed': (6.0, 14.0), 'Up': (46, 84), 'Life': (6.0, 10.0)},
        'Grit': {'Meshes': CHIPS[3:], 'Count': 170, 'Scale': (0.35, 1.0), 'Ring': (2.4, 6.6), 'Speed': (5.0, 14.0), 'Up': (38, 86), 'Life': (2.8, 4.8)}},
        'Dust': {'Column': {'Count': 30, 'Ring': (2.0, 5.2), 'Speed': (6.0, 16.0), 'Up': (58, 88), 'Size': (2.2, 6.5), 'Life': (1.2, 2.0), 'Opacity': 0.3, 'Delay': (0.05, 0.2)},
                 'Fingers': {'Count': 70, 'Ring': (3.4, 6.2), 'Speed': (9.0, 12.5), 'Up': (60, 80), 'Size': (0.7, 2.0), 'Life': (0.6, 1.2), 'Opacity': 0.34, 'Delay': (0.05, 0.6)}},
        'DustShare': 1.0},
}
# The debris of Small at other places. A value here stands instead of the group's own; times multiplies it.
def _like_small(times, **values):
    def changed(value, factor):
        return tuple(round(factor * side, 3) for side in value) if isinstance(value, tuple) else round(factor * value)
    return {name: {**group, **{key: changed(group[key], factor) for key, factor in times.items()}, **values} for name, group in CLASSES['Small']['Groups'].items()}


# The fireball's: faster, and from under the ball instead of around a paw. The ball bursts up to its own radius above the floor, or higher on the player,
# so its pieces leave the floor below it (FromFloor). FLOOR: the height of the arena's floor in cm. A ball that bursts higher than its blast
# reaches (FIRE_EXPLOSION_RADIUS) throws none.
FLOOR, BLAST_REACH = 0.0, 250.0
CLASSES['Blast'] = {'FromFloor': True, 'Groups': _like_small({'Speed': 1.4}, Ring=(0.15, 0.6))}
# A paw that comes down hard: half as many pieces, smaller ones, and gone sooner, because a rush sets down 13 paws in 3 s.
CLASSES['Step'] = {'Groups': _like_small({'Count': 0.5, 'Scale': 0.85, 'Life': 0.5})}
# Fingers: dust along the ways of this many fast pieces.
FINGERS = 7
SHADOWS = ('Slabs', 'Blocks')
# A piece fades where it lies, dithered, over the last seconds of its life (user, 2026-12-30: not sinking into the floor).
FADE = {'Slabs': 1.9, 'Blocks': 1.8, 'Chips': 1.5, 'Grit': 0.7}
GRAVITY = 981.0
# A piece is this many seconds into its throw when it is first drawn, so the first frame already shows an open crown.
LEAD = 0.03
# What a bounce leaves: of the speed up, of the speed along the floor, and of the first bounce's height speed for the second.
BOUNCE, SLIDE, SECOND = (0.16, 0.34), 0.55, 0.45
# A resting piece stands this share of its half thickness in the floor.
SETTLED = 0.12
# Shade: how much of the ambient occlusion goes into the color. Tint: the whole piece. A piece closer to the camera than NearFrom cm is gone and one
# more than NearLength behind that is whole, by the same dither as the end of its life. AirFrom and AirLength: the same for a piece in the air, which
# would hide the player, 4.8 m from the camera, as he dodges.
MATERIAL_VALUES = {'Tint': 1.0, 'Shade': 0.5, 'Specular': 0.25, 'NearFrom': 150.0, 'NearLength': 80.0, 'AirFrom': 400.0, 'AirLength': 80.0}
SHADE_OF_PIECES = (0.85, 1.1)
USER = {'Size': 1.0, 'Ahead': 0.0, 'Side0': 0.0, 'Ahead0': 0.0, 'Side1': 0.0, 'Ahead1': 0.0}

INT, QUAT = '/Script/Niagara.NiagaraInt32', '/Script/CoreUObject.Quat4f'


# --- The pieces

def textures():
    # A streamed texture is blurred the first time that the pieces are drawn, so these stay in memory (Q-089 saw it on the blood).
    settings = unreal.TextureCompressionSettings
    out = {}
    for end, srgb, compression in (('BC', True, settings.TC_DEFAULT), ('N', False, settings.TC_NORMALMAP), ('ORM', False, settings.TC_MASKS)):
        texture = roar._import(shared_sources.generated([SOURCE % ('T_Debris_%s.png' % end)])[0], FOLDER, 'T_Debris_' + end)
        for key, value in {'compression_settings': compression, 'srgb': srgb, 'flip_green_channel': False, 'never_stream': True}.items():
            texture.set_editor_property(key, value)
        EAL.save_loaded_asset(texture, False)
        out[end] = texture
    return out


def material(maps):
    g = roar._Graph(MATERIAL, {'blend_mode': unreal.BlendMode.BLEND_MASKED, 'opacity_mask_clip_value': 0.3333, 'two_sided': False, 'used_with_niagara_mesh_particles': True}, FOLDER)
    v = g.values(MATERIAL_VALUES)
    types = unreal.MaterialSamplerType
    color, normal, orm = [g.node('TextureSample', texture=maps[end], sampler_type=kind) for end, kind in (
        ('BC', types.SAMPLERTYPE_COLOR), ('N', types.SAMPLERTYPE_NORMAL), ('ORM', types.SAMPLERTYPE_MASKS))]
    base = g.code('return Color * Piece * Tint * lerp(1, Hollow, Shade);', 3,
                  {'Color': (color, 'RGB'), 'Piece': (g.node('ParticleColor'), 'R'), 'Tint': v['Tint'], 'Hollow': (orm, 'R'), 'Shade': v['Shade']})
    # The shadow goes with the first half of the fade, so that none stays without its stone. In the shadow's own pass the depth is not the eye's.
    near = g.code('return saturate((PixelZ - lerp(AirFrom, From, Settled)) / lerp(AirLength, Length, Settled));', 1,
                  {'PixelZ': g.node('PixelDepth'), 'From': v['NearFrom'], 'Length': v['NearLength'], 'AirFrom': v['AirFrom'], 'AirLength': v['AirLength'], 'Settled': (g.node('ParticleColor'), 'G')})
    left = (g.node('ParticleColor'), 'A')
    seen = g.node('ShadowReplace', {'Default': g.node('Multiply', {'A': left, 'B': near}), 'Shadow': g.code('return saturate(2 * Left - 1);', 1, {'Left': left})})
    dither = g.node('MaterialFunctionCall', material_function=EAL.load_asset('/Engine/Functions/Engine_MaterialFunctions02/Utility/DitherTemporalAA'))
    g.connect(seen, dither, 'Alpha Threshold')
    return g.finish({'MP_BASE_COLOR': base, 'MP_NORMAL': (normal, 'RGB'), 'MP_ROUGHNESS': (orm, 'G'), 'MP_AMBIENT_OCCLUSION': (orm, 'R'), 'MP_SPECULAR': v['Specular'],
                     'MP_OPACITY_MASK': dither})


def meshes(stone):
    out = {}
    for name in PIECES:
        task, options = unreal.AssetImportTask(), unreal.FbxImportUI()
        for key, value in {'import_mesh': True, 'import_as_skeletal': False, 'import_materials': False, 'import_textures': False, 'mesh_type_to_import': unreal.FBXImportType.FBXIT_STATIC_MESH}.items():
            options.set_editor_property(key, value)
        data = options.static_mesh_import_data
        for key, value in {'combine_meshes': True, 'auto_generate_collision': False, 'generate_lightmap_u_vs': False, 'normal_import_method': unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS}.items():
            data.set_editor_property(key, value)
        for key, value in {'filename': shared_sources.generated([SOURCE % (name + '.fbx')])[0], 'destination_path': FOLDER, 'destination_name': name, 'replace_existing': True, 'automated': True, 'save': False, 'options': options}.items():
            task.set_editor_property(key, value)
        roar.AT.import_asset_tasks([task])
        mesh = EAL.load_asset(FOLDER + '/' + name)
        nanite = mesh.get_editor_property('nanite_settings')
        nanite.set_editor_property('enabled', False)
        mesh.set_editor_property('nanite_settings', nanite)
        mesh.set_material(0, stone)
        box = mesh.get_bounding_box()
        size = [box.max.x - box.min.x, box.max.y - box.min.y, box.max.z - box.min.z]
        if any(abs(a - b) > 1.0 for a, b in zip(size, PIECES[name]['size_cm'])):
            raise RuntimeError('%s came in at %s cm' % (name, size))
        EAL.save_loaded_asset(mesh, False)
        out[name] = mesh.get_num_triangles(0)
    return out


# --- The systems. Values with a P. in front are the piece's own.

# The time makes every impact differ from the last one.
_SEED = 'floor(frac(Engine.Time * 0.37) * 997.0)'
_OWN = 'float(Particles.UniqueID)'


def _random(index, own=_OWN):
    # Niagara's frac keeps the sign on the CPU.
    return 'abs(frac(sin((%s + 1.0 + %s) * %.4f) * 43758.5453))' % (own, _SEED, 12.9898 + 7.31 * index)


# The pieces of two groups have the same numbers. Without a seed of its own for each group they leave in the same directions, one inside another.
def _apart(values, group):
    seed = '(%s + %.1f)' % (_SEED, 137.0 * group)
    if isinstance(values, dict):
        return {key: _apart(value, group) for key, value in values.items()}
    if isinstance(values, (list, tuple)):
        return type(values)(_apart(value, group) for value in values)
    return values.replace(_SEED, seed) if isinstance(values, str) else values


def _between(pair, share, unit=1.0):
    return 'lerp(%.5f, %.5f, %s)' % (pair[0] * unit, pair[1] * unit, share)


def _turned(a, b):
    # The rotation b, then a.
    return 'float4({0}.w * {1}.xyz + {1}.w * {0}.xyz + cross({0}.xyz, {1}.xyz), {0}.w * {1}.w - dot({0}.xyz, {1}.xyz))'.format(a, b)


def _after(time, start):
    return 'max(%s - %s, 0.0)' % (time, start)


# Which of the two middles a piece leaves from.
_SECOND = '(float(Particles.UniqueID) - 2.0 * floor(float(Particles.UniqueID) / 2.0))'
_MIDDLE = ('(Engine.Owner.SystemXAxis * lerp(User.Side0, User.Side1, {0}) + Engine.Owner.SystemYAxis * (User.Ahead + lerp(User.Ahead0, User.Ahead1, {0})))').format(_SECOND)


def _around(own=_OWN):
    return '(6.2831853 * frac(%s * 0.618034 + %s * 0.013))' % (own, _SEED)


def _start(ring, own=_OWN, from_floor=False):
    """Where a piece leaves the floor, from the system's place. Position does not take a value from a parameter module, so the first module sets it."""
    radius = 'User.Size * sqrt(%s)' % _between([side ** 2 for side in ring], _random(20, own), 10000.0)
    down = ' - float3(0.0, 0.0, Engine.Owner.Position.z - %.1f)' % FLOOR if from_floor else ''
    return {'UsePositionOffset': roar._number(1, '/Script/Niagara.NiagaraBool'),
            'Position Offset': roar._hlsl('{0} + {1} * float3(cos({2}), sin({2}), 0.0)'.format(_MIDDLE, radius, _around(own)) + down)}


def _steps(steps):
    return [[(name.replace('P.', 'Particles.'), kind, text.replace('P.', 'Particles.')) for name, kind, text in step] for step in steps]


def _birth(v):
    f, f3, f4 = roar.FLOAT, roar.VECTOR3, QUAT
    halves = [[side / 2.0 for side in PIECES[name]['size_cm']] for name in v['Meshes']]
    half = ' + '.join('float3(%.2f, %.2f, %.2f) * float(P.MeshIndex == %d)' % (*sides, n) for n, sides in enumerate(halves))
    return _steps([
        # Large pieces are few.
        [('P.MeshIndex', INT, 'int(%s * %.3f)' % (_random(1), len(halves) - 0.001)), ('P.Big', f, 'pow(%s, 2.2)' % _random(2)),
         ('P.Around', f, '%s + (%s - 0.5) * 0.5' % (_around(), _random(3))),
         ('P.Lift', f, _between(v['Up'], 'pow(%s, 0.8)' % _random(4), 0.01745329)), ('P.Keep', f, _between(BOUNCE, _random(5))),
         ('P.Lifetime', f, _between(v['Life'], _random(6))), ('P.Bright', f, _between(SHADE_OF_PIECES, _random(7))), ('P.Color', roar.COLOR, 'float4(1.0, 1.0, 1.0, 1.0)'),
         ('P.Shift', f3, 'float3(0.0, 0.0, 0.0)'), ('P.Velocity', f3, 'float3(0.0, 0.0, 0.0)')],
        # The larger a piece is in its range, the slower it leaves.
        [('P.Wide', f, 'User.Size * %s' % _between(v['Scale'], 'P.Big')),
         ('P.Speed', f, 'sqrt(User.Size) * %s' % _between(v['Speed'], 'pow(%s, 1.5) * (1.0 - 0.55 * P.Big)' % _random(8), 100.0)),
         ('P.Way', f, 'P.Around + (%s + %s - 1.0) * 0.5' % (_random(9), _random(10)))],
        [('P.Half', f3, 'P.Wide * (%s)' % half), ('P.Scale', f3, 'float3(1.0, 1.0, 1.0) * P.Wide'),
         ('P.Throw', f3, 'P.Speed * float3(cos(P.Lift) * cos(P.Way), cos(P.Lift) * sin(P.Way), sin(P.Lift))'),
         ('P.Axis', f3, 'normalize(float3(-sin(P.Way), cos(P.Way), 0.0) + 0.9 * float3(%s - 0.5, %s - 0.5, %s - 0.5))' % tuple(_random(n) for n in (11, 12, 13))),
         # A slab lifts off as it lay, only tilted. The others tumble from the start.
         ('P.Begin', f4, 'normalize(float4(%s))' % (', '.join('0.36 * (%s - 0.5)' % _random(n) for n in (14, 15)) + ', sin(%s * 3.1416), cos(%s * 3.1416)' % (_random(16), _random(16))
                                                     if 'Slab' in v['Meshes'][0] else ', '.join('%s - 0.5' % _random(n) for n in (14, 15, 16, 17)) + ' + 0.01'))],
        [('P.Spin', f, '(0.6 + 0.8 * %s) * min(260.0 / max(P.Half.x, 9.0), 17.0)' % _random(18)), ('P.Land', f, '2.0 * P.Throw.z / %.1f' % GRAVITY)],
        [('P.Arc', f4, 'float4(P.Axis * sin(0.5 * P.Spin * P.Land), cos(0.5 * P.Spin * P.Land))')],
        [('P.Struck', f4, _turned('P.Arc', 'P.Begin'))],
        # Where the piece's own Z points as it strikes the floor. The shortest turn takes it straight up or straight down.
        [('P.Pole', f3, 'float3(2.0 * (P.Struck.x * P.Struck.z + P.Struck.w * P.Struck.y), 2.0 * (P.Struck.y * P.Struck.z - P.Struck.w * P.Struck.x), '
                        '1.0 - 2.0 * (P.Struck.x * P.Struck.x + P.Struck.y * P.Struck.y))')],
        [('P.Fall', f4, 'normalize(float4(P.Pole.y * (P.Pole.z < 0.0 ? -1.0 : 1.0), -P.Pole.x * (P.Pole.z < 0.0 ? -1.0 : 1.0), 0.0, 1.0 + abs(P.Pole.z)))'),
         # The two bounces last long enough to turn at 9 radians a second.
         ('P.Hop', f, 'max(P.Keep * P.Throw.z, %.2f * acos(min(abs(P.Pole.z), 1.0)))' % (GRAVITY / (2.0 * (1.0 + SECOND) * 9.0)))],
        [('P.Flat', f4, _turned('P.Fall', 'P.Struck')), ('P.Again', f, 'P.Land + 2.0 * P.Hop / %.1f' % GRAVITY), ('P.Rest', f, 'P.Land + %.4f * P.Hop' % (2.0 * (1.0 + SECOND) / GRAVITY))],
        [('P.MeshOrientation', f4, 'P.Begin')],
    ])


def _flight(fade):
    f, f3, f4 = roar.FLOAT, roar.VECTOR3, QUAT
    # Each arc is below 0 outside its own time, so the highest of them is the height.
    arc = '(%s * {0} - %.1f * {0} * {0})' % ('%s', GRAVITY / 2.0)
    arcs = [arc.replace('%s', speed).format(time) for speed, time in (('P.Throw.z', 'P.Clock'), ('P.Hop', '(P.Clock - P.Land)'), ('%.3f * P.Hop' % SECOND, '(P.Clock - P.Again)'))]
    along = 'min(P.Clock, P.Land) + {0} * clamp(P.Clock - P.Land, 0.0, P.Again - P.Land) + {1} * clamp(P.Clock - P.Again, 0.0, P.Rest - P.Again) + {2} * (1.0 - exp(-9.0 * {3}))'.format(
        SLIDE, SLIDE ** 2, SLIDE ** 3 / 9.0, _after('P.Clock', 'P.Rest'))
    return _steps([
        [('P.Clock', f, 'P.Age + %.3f' % LEAD)],
        [('P.Along', f, along), ('P.Rise', f, 'max(max(%s, %s), max(%s, 0.0))' % tuple(arcs)),
         ('P.Arc', f4, 'float4(P.Axis * sin(0.5 * P.Spin * P.Clock), cos(0.5 * P.Spin * P.Clock))'),
         ('P.Settle', f, 'saturate((P.Clock - P.Land) / max(P.Rest - P.Land, 0.01))'), ('P.Gone', f, 'saturate(1.0 - (P.Lifetime - P.Age) / %.2f)' % fade)],
        [('P.Air', f4, _turned('P.Arc', 'P.Begin')), ('P.Ground', f4, 'lerp(P.Struck, P.Flat, P.Settle * (2.0 - P.Settle))')],
        [('P.MeshOrientation', f4, 'normalize(P.Clock < P.Land ? P.Air : P.Ground)')],
        # How the floor's up lies in the piece.
        [('P.Pole', f3, 'float3(2.0 * (P.MeshOrientation.x * P.MeshOrientation.z - P.MeshOrientation.w * P.MeshOrientation.y), 2.0 * (P.MeshOrientation.y * P.MeshOrientation.z + P.MeshOrientation.w * P.MeshOrientation.x), '
                        '1.0 - 2.0 * (P.MeshOrientation.x * P.MeshOrientation.x + P.MeshOrientation.y * P.MeshOrientation.y))')],
        # The piece as a disc: how far it reaches below its middle.
        [('P.Reach', f, '0.9 * sqrt(P.Half.x * P.Half.x * P.Pole.x * P.Pole.x + P.Half.y * P.Half.y * P.Pole.y * P.Pole.y) + P.Half.z * abs(P.Pole.z)')],
        [('P.Aim', f3, 'float3(P.Throw.x * P.Along, P.Throw.y * P.Along, max(P.Rise + P.Half.z, P.Reach) - %.3f * P.Half.z * P.Settle)' % SETTLED),
         # The material reads the shade, how settled the piece is and how much of it is left.
         ('P.Color', roar.COLOR, 'float4(P.Bright, P.Settle, 0.0, 1.0 - P.Gone)')],
        [('P.Velocity', f3, '(P.Aim - P.Shift) / max(Engine.DeltaTime, 0.0001)')],
        [('P.Shift', f3, 'P.Aim')],
    ])


async def _pieces(s, name, v, from_floor):
    spawn, update, group = 'ParticleSpawnScript', 'ParticleUpdateScript', list(FADE).index(name)
    await s.add(name, 'UpwardMeshBurst')
    await s.remove_modules(name, spawn, ('AddVelocity', 'InitialMeshOrientation'))
    await s.remove_modules(name, update, ('GravityForce', 'UpdateMeshOrientation', 'Drag', 'ScaleColor', 'ScaleMeshSize', 'SolveForcesAndVelocity'))
    count = roar._hlsl('Engine.Owner.Position.z < %.1f ? %d : 0' % (FLOOR + BLAST_REACH, v['Count'])) if from_floor else roar._number(v['Count'], INT)
    await s.set(name, 'EmitterUpdateScript', 'SpawnBurst_Instantaneous', {'Spawn Count': count})
    await s.set(name, 'EmitterUpdateScript', 'EmitterState', {'Life Cycle Mode': roar.SELF, 'Loop Behavior': roar.ONCE, 'Loop Duration': roar._number(v['Life'][1] + 0.2)})
    await s.set(name, spawn, 'InitializeParticle', _apart(_start(v['Ring'], from_floor=from_floor), group))
    for step in _apart(_birth(v), group):
        await s.write(name, spawn, step)
    for step in _flight(FADE[name]):
        await s.write(name, update, step)
    await s.add_module(name, update, '/Niagara/Modules/Solvers/SolveForcesAndVelocity')
    renderer = await s.call(roar.T + 'GetRendererData', rendererRef={'system': s.ref, 'emitterName': name, 'rendererIndex': 0})
    first = json.loads(renderer['propertyValues'])['Meshes'][0]
    await s.render(name, {'Meshes': [{**first, 'mesh': {'refPath': '%s/%s.%s' % (FOLDER, mesh, mesh)}} for mesh in v['Meshes']], 'bOverrideMaterials': False, 'bCastShadows': name in SHADOWS},
                   ('ScaleBinding', 'MeshOrientationBinding', 'MeshIndexBinding', 'ColorBinding', 'VelocityBinding'))


async def _dust(s, name, v):
    spawn, update = 'ParticleSpawnScript', 'ParticleUpdateScript'
    f, f3 = roar.FLOAT, roar.VECTOR3
    fingers = name == 'Fingers'
    # The puffs of a finger share its way and stand along it, each where the piece was at its delay.
    own = 'floor(float(Particles.UniqueID) / %.1f)' % (v['Count'] / FINGERS) if fingers else _OWN
    share = '(frac(float(P.UniqueID) / %.1f))' % (v['Count'] / FINGERS) if fingers else _random(5)
    await s.add(name, 'Minimal')
    await s.add_module(name, 'EmitterUpdateScript', '/Niagara/Modules/Emitter/SpawnBurst_Instantaneous')
    await s.set(name, 'EmitterUpdateScript', 'SpawnBurst_Instantaneous', {'Spawn Count': roar._hlsl('int(User.Dust * %d.0 + 0.5)' % v['Count'])})
    await s.set(name, 'EmitterUpdateScript', 'EmitterState', {'Life Cycle Mode': roar.SELF, 'Loop Behavior': roar.ONCE, 'Loop Duration': roar._number(v['Life'][1] + v['Delay'][1] + 0.2)})
    await s.set(name, spawn, 'InitializeParticle', _start(v['Ring'], own))
    for step in _steps([
        [('P.Around', f, _around(own)), ('P.Lift', f, _between(v['Up'], _random(1, own), 0.01745329)),
         ('P.Speed', f, 'sqrt(User.Size) * ' + _between(v['Speed'], _random(2, own), 100.0)), ('P.Delay', f, _between(v['Delay'], share)), ('P.Live', f, _between(v['Life'], _random(6))),
         ('P.Wide', f, 'User.Size * (0.75 + 0.45 * %s)' % _random(7)), ('P.SpriteRotation', f, '(%s - 0.5) * %s' % (_random(8), '360.0' if fingers else '60.0')),
         ('P.Color', roar.COLOR, 'float4(1.0, 1.0, 1.0, 0.0)'), ('P.SpriteSize', roar.VECTOR2, 'float2(1.0, 1.0)'), ('P.Velocity', f3, 'float3(0.0, 0.0, 0.0)'),
         ('P.Shift', f3, 'float3(0.0, 0.0, 0.0)')],
        [('P.Lifetime', f, 'P.Delay + P.Live'), ('P.Throw', f3, 'P.Speed * float3(cos(P.Lift) * cos(P.Around), cos(P.Lift) * sin(P.Around), sin(P.Lift))')],
        [('P.SubImageIndex', f, '0.0')],
    ]):
        await s.write(name, spawn, step)
    # Column: air holds the dust back. Fingers: the puff stays where the piece left it and drifts up.
    way = 'P.Throw * P.Delay + float3(0.0, 0.0, 0.10 * P.Throw.z * P.Clock - %.1f * P.Delay * P.Delay)' % (GRAVITY / 2.0) if fingers else 'P.Throw * ((1.0 - exp(-3.6 * P.Clock)) / 3.6)'
    old = 'saturate(P.Clock / P.Live)'
    fade = '%.3f * %s * (1.0 - %s)%s' % (v['Opacity'], roar._smooth(0.0, 0.1, old), roar._smooth(0.35, 1.0, old), ' * (1.0 - 0.6 * %s)' % share if fingers else '')
    size = 'P.Wide * %s' % _between(v['Size'], 'pow(%s, 0.6)' % old, 100.0)
    for step in _steps([
        [('P.Clock', f, 'max(P.Age - P.Delay, 0.0)')],
        [('P.Aim', f3, 'float3(0.0, 0.0, 12.0) + ' + way), ('P.Color', roar.COLOR, 'float4(1.0, 1.0, 1.0, %s)' % fade), ('P.SubImageIndex', f, old + ' * 63.0'),
         ('P.SpriteSize', roar.VECTOR2, 'float2(1.0, 1.0) * ' + size)],
        [('P.Velocity', f3, '(P.Aim - P.Shift) / max(Engine.DeltaTime, 0.0001)')],
        [('P.Shift', f3, 'P.Aim')],
    ]):
        await s.write(name, update, step)
    await s.add_module(name, update, '/Niagara/Modules/Solvers/SolveForcesAndVelocity')
    await s.render(name, {'Material': {'refPath': '%s.%s' % (DUST, DUST.split('/')[-1])}, 'SubImageSize': {'x': 8.0, 'y': 8.0}, 'bSubImageBlend': True, 'SortMode': 'ViewDistance',
                          'Alignment': 'Unaligned', 'FacingMode': 'FaceCamera', 'PivotInUVSpace': {'x': 0.5, 'y': 0.6}},
                   ('ColorBinding', 'SubImageIndexBinding', 'SpriteSizeBinding', 'SpriteRotationBinding'))


async def system(call_tool, name):
    v = CLASSES[name]
    s = roar._System(call_tool, 'NS_Dragon_Debris' + name, FOLDER)
    await s.reset({**USER, 'Dust': v.get('DustShare', 0.0)})
    for group, values in v['Groups'].items():
        await _pieces(s, group, values, v.get('FromFloor', False))
    for layer, values in v.get('Dust', {}).items():
        await _dust(s, layer, values)
    # One module of each script is enough to bring a new compile of all of them. The last ones: nothing else reads what they write.
    last = {(module['emitterName'], module['scriptName']): module for module in s.written}
    s.written = list(last.values())
    # The bounds stay the pieces' own: a cue on the root moves on with the dragon, and fixed bounds with it, while the pieces stay.
    return await s.finish(50.0 * v['Groups']['Chips']['Ring'][1], height=FLOOR + 100.0 if v.get('FromFloor') else 5000.0)


async def build(call_tool, names=tuple(CLASSES)):
    shared_sources.generated(SOURCES)
    maps = textures()
    out = {'material': material(maps).get_name()}
    out['triangles'] = meshes(EAL.load_asset(FOLDER + '/' + MATERIAL))
    for name in names:
        out[name] = await system(call_tool, name)
    return out
