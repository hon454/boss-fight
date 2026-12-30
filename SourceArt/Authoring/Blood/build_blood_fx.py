# Builds the blood of a hit (spec Q-088) in Content/_BossFight/Shared/FX/Blood: the system NS_Blood_Stream, jets with a little mist, and its
# materials. The user chose it among three drafts on 2026-12-25.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); await g['build'](call_tool)
# A rerun fills the same assets again.
#
# Spawn the system at the hit with its X axis along the cut and its Z axis up, and set User.Seed to a random number, or every hit looks the
# same. User.Scale makes the whole effect larger or smaller. The textures are copies of those of the Fab assets, which
# stay as they are. The copies are always loaded whole: a texture that streams waits at 64 x 64 until it is seen, so the first blood of a fight,
# and the first after a while without any, had blurred edges for its first 0.1 s (measured on 2026-12-25).
import importlib
import os
import sys

import unreal

HERE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon'
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import build_dragon_roar_fx as roar

importlib.reload(roar)
EAL, AT = unreal.EditorAssetLibrary, unreal.AssetToolsHelpers.get_asset_tools()
FOLDER = '/Game/_BossFight/Shared/FX/Blood'

# --- Values. The colours are linear and unlit. Dark is the thick part, Bright the thin part.
COLORS = {'Dark': (0.013, 0.0002, 0.0002), 'Bright': (0.085, 0.0014, 0.0012)}
# Texture, channel of the mask, cells across, and how hard the edge is: 1 is the texture as it is.
SHEETS = {
    'Puff': ('/Game/_ThirdParty/DragonAndFlameFX/Texture/T_Smoke_01', 'A', 4, 1.0),
    'Splash': ('/Game/_ThirdParty/DarkSoulsFX/Texture/T_WaterSplash2x2', 'R', 2, 3.0),
    'Spray': ('/Game/_ThirdParty/ArrowTrail/Texture/T_WaterSpark', 'A', 4, 1.5),
}
# Count particles start within Spread cm (along the cut, across it, up) and fly at Speed (the least and the most, cm/s) along the cut, up to
# Cone away from it: 1 is 45 degrees. Lift is added upwards. Size is the width and the length in cm, Grow what the size is multiplied by over
# the life. Hold is the part of the life at full opacity. Erode eats the edge of the mask away towards the end of the life.
# Align is 'Velocity' for sprites that turn along their flight, 'Foot' for those that lie along their first way and grow out of their lower end,
# and None for a random turn.
LAYERS = {
    'Haze': {'Sheet': 'Puff', 'Count': 5, 'Spread': (12.0, 8.0, 12.0), 'Speed': (60.0, 300.0), 'Cone': 0.4, 'Lift': 20.0, 'Size': (40.0, 40.0), 'Grow': 1.5, 'Life': 0.4,
             'Opacity': 0.6, 'Drag': 5.0, 'Gravity': 0.0, 'Hold': 0.45, 'Erode': 0.35, 'Align': None},
    'Spray': {'Sheet': 'Spray', 'Count': 3, 'Spread': (0.0, 4.0, 4.0), 'Speed': (60.0, 140.0), 'Cone': 0.4, 'Lift': 0.0, 'Size': (110.0, 195.0), 'Grow': 1.25, 'Life': 0.54,
              'Opacity': 1.0, 'Drag': 3.0, 'Gravity': 200.0, 'Hold': 0.6, 'Erode': 0.3, 'Align': 'Foot'},
    'Jet': {'Sheet': 'Splash', 'Count': 8, 'Spread': (12.0, 8.0, 10.0), 'Speed': (300.0, 850.0), 'Cone': 0.4, 'Lift': 130.0, 'Size': (55.0, 110.0), 'Grow': 1.4, 'Life': 0.495,
            'Opacity': 1.0, 'Drag': 2.2, 'Gravity': 800.0, 'Hold': 0.5, 'Erode': 0.6, 'Align': 'Velocity'},
    'Drops': {'Sheet': None, 'Count': 44, 'Spread': (8.0, 8.0, 10.0), 'Speed': (300.0, 1000.0), 'Cone': 0.45, 'Lift': 170.0, 'Size': (3.2, 20.0), 'Grow': 0.7, 'Life': 0.46,
              'Opacity': 1.0, 'Drag': 1.2, 'Gravity': 980.0, 'Hold': 0.8, 'Erode': 0.0, 'Align': 'Velocity'},
}


# --- Materials

class _Graph(roar._Graph):
    def __init__(self, name):
        path = FOLDER + '/' + name
        if EAL.does_asset_exist(path):
            self.material = EAL.load_asset(path)
            roar.MEL.delete_all_material_expressions(self.material)
        else:
            self.material = AT.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
        for key, value in {'blend_mode': unreal.BlendMode.BLEND_TRANSLUCENT, 'shading_model': unreal.MaterialShadingModel.MSM_UNLIT, 'used_with_niagara_sprites': True}.items():
            self.material.set_editor_property(key, value)

    def color(self, name):
        return self.node('VectorParameter', parameter_name=name, default_value=unreal.LinearColor(*COLORS[name], 1.0))

    def blood(self, mask, thin, fade_distance):
        particle = self.node('ParticleColor')
        color = self.code('return lerp(Dark, Bright, saturate(Thin));', 3, {'Dark': (self.color('Dark'), ''), 'Bright': (self.color('Bright'), ''), 'Thin': thin})
        alpha = self.node('Multiply', {'A': mask, 'B': (particle, 'A')})
        return self.finish({'MP_EMISSIVE_COLOR': color, 'MP_OPACITY': self.node('Multiply', {'A': alpha, 'B': self.node('DepthFade', fade_distance_default=fade_distance)})})


def _pixels(texture, name):
    folder = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()) + 'BloodFX/'
    os.makedirs(folder, exist_ok=True)
    task = unreal.AssetExportTask()
    task.set_editor_properties({'object': texture, 'exporter': unreal.TextureExporterTGA(), 'filename': folder + name + '.tga', 'automated': True, 'prompt': False,
                                'replace_identical': True})
    if not unreal.Exporter.run_asset_export_task(task):
        raise RuntimeError('could not export ' + texture.get_path_name())
    with open(task.filename, 'rb') as file:
        return task.filename, file.read()


def texture_copy(sheet):
    name = 'T_Blood_' + sheet
    path = FOLDER + '/' + name
    source = EAL.load_asset(SHEETS[sheet][0])
    texture = EAL.load_asset(path) if EAL.does_asset_exist(path) else EAL.duplicate_asset(SHEETS[sheet][0], path)
    if not source or not texture:
        raise RuntimeError('could not copy ' + SHEETS[sheet][0])
    filename, pixels = _pixels(source, name)
    if pixels != _pixels(texture, name + '_Copy')[1]:
        # An import over the asset keeps the object, and with it every reference to it.
        task = unreal.AssetImportTask()
        task.set_editor_properties({'filename': filename, 'destination_path': FOLDER, 'destination_name': name, 'automated': True, 'replace_existing': True, 'save': False,
                                    'factory': unreal.TextureFactory()})
        AT.import_asset_tasks([task])
        texture = EAL.load_asset(path)
        if pixels != _pixels(texture, name + '_Copy')[1]:
            raise RuntimeError('the copy differs from ' + SHEETS[sheet][0])
    for key in ('srgb', 'compression_settings', 'mip_gen_settings', 'lod_group', 'address_x', 'address_y', 'filter'):
        texture.set_editor_property(key, source.get_editor_property(key))
    texture.set_editor_property('never_stream', True)
    EAL.save_loaded_asset(texture, True)
    return texture


def sheet_material(sheet):
    _, channel, _, hardness = SHEETS[sheet]
    g = _Graph('M_Blood_' + sheet)
    cell = g.node('ParticleSubUV', texture=texture_copy(sheet), blend=True)
    v = g.values({'Hardness': hardness})
    # Param1 of the particle eats the edge of the mask away.
    mask = g.code('return saturate((Cell - Erode) * Hardness / max(1 - Erode, 0.05));', 1, {'Cell': (cell, channel), 'Erode': (g.node('DynamicParameter'), 'Param1'), 'Hardness': v['Hardness']})
    thin = g.code('return %s;' % ('Cell * 0.9' if sheet == 'Splash' else '1.0 - 0.75 * Cell'), 1, {'Cell': (cell, channel)})
    return g.blood(mask, thin, 18.0 if sheet == 'Puff' else 4.0).get_name()


def drop_material():
    # A drop drawn from its UV: round at the head, thin at the tail.
    g = _Graph('M_Blood_Drop')
    uv = g.node('TextureCoordinate')
    mask = g.code('''float2 P = UV * 2 - 1;
float Wide = P.y < -0.3 ? sqrt(saturate(1 - pow((P.y + 0.3) / 0.7, 2))) : pow(saturate(1 - (P.y + 0.3) / 1.3), 1.5);
return smoothstep(0.0, 0.25, Wide * 0.85 - abs(P.x));''', 1, {'UV': uv})
    return g.blood(mask, g.node('Constant', r=0.3), 2.0).get_name()


# --- Niagara

def _random(index):
    # frac() of a negative number is negative on the CPU, so without abs() half of the particles would lie outside the ranges.
    return 'abs(frac(sin((float(Particles.UniqueID) + 1.0) * %.4f + User.Seed * 17.31) * 43758.5453))' % (12.9898 + 7.31 * index)


def _between(low, high, index):
    return 'lerp(%s, %s, %s)' % (low, high, _random(index))


async def _layer(s, layer, v):
    cut, across, up = 'Engine.Owner.SystemXAxis', 'Engine.Owner.SystemYAxis', 'Engine.Owner.SystemZAxis'
    angle, tilt = '(%s * 6.2831853)' % _random(1), '(%.3f * sqrt(%s))' % (v['Cone'], _random(2))
    way = 'normalize(%s + (%s * cos(%s) + %s * sin(%s)) * %s)' % (cut, across, angle, up, angle, tilt)
    place = '(%s)' % ' + '.join('%s * ((%s - 0.5) * %.1f)' % (axis, _random(3 + i), 2.0 * spread) for i, (axis, spread) in enumerate(zip((cut, across, up), v['Spread'])))

    await s.add(layer, 'Minimal')
    await s.add_module(layer, 'EmitterUpdateScript', '/Niagara/Modules/Emitter/SpawnBurst_Instantaneous')
    await s.add_module(layer, 'ParticleUpdateScript', '/Niagara/Modules/Update/Forces/GravityForce')
    await s.add_module(layer, 'ParticleUpdateScript', '/Niagara/Modules/Update/Forces/Drag')
    await s.add_module(layer, 'ParticleUpdateScript', '/Niagara/Modules/Solvers/SolveForcesAndVelocity')
    await s.set(layer, 'EmitterUpdateScript', 'SpawnBurst_Instantaneous', {'Spawn Count': roar._number(v['Count'], '/Script/Niagara.NiagaraInt32')})
    await s.set(layer, 'EmitterUpdateScript', 'EmitterState', {'Life Cycle Mode': roar.SELF, 'Loop Behavior': roar.ONCE, 'Loop Duration': roar._number(1.4 * v['Life'] + 0.2)})
    await s.set(layer, 'ParticleUpdateScript', 'GravityForce', {'Gravity': roar._hlsl('float3(0.0, 0.0, -%.1f)' % v['Gravity'])})
    await s.set(layer, 'ParticleUpdateScript', 'Drag', {'Drag': roar._number(v['Drag'])})
    await s.set(layer, 'ParticleSpawnScript', 'InitializeParticle', {'UsePositionOffset': roar._number(1, '/Script/Niagara.NiagaraBool'),
                                                                     'Position Offset': roar._hlsl(place + ' * User.Scale')})
    cells = SHEETS[v['Sheet']][2] ** 2 if v['Sheet'] else 1
    # The splashes and the puffs are single pictures; the spray is a film.
    film = v['Sheet'] == 'Spray'
    scale = '(User.Scale * %s)' % _between(0.65, 1.35, 5)
    spawn = [('Particles.Velocity', roar.VECTOR3, '(%s * %s + float3(0, 0, %.1f * %s)) * User.Scale' % (way, _between(*v['Speed'], 6), v['Lift'], _random(7))),
             ('Particles.Lifetime', roar.FLOAT, '%.3f * %s' % (v['Life'], _between(0.7, 1.3, 8))),
             ('Particles.Color', roar.COLOR, 'float4(1.0, 1.0, 1.0, %.3f)' % v['Opacity']),
             ('Particles.DynamicMaterialParameter', roar.VECTOR4, 'float4(0, 0, 0, 0)'),
             ('Particles.SubImageIndex', roar.FLOAT, '0.0' if film else 'floor(%s * %d.0)' % (_random(9), cells)),
             ('Particles.SpriteSize', roar.VECTOR2, 'float2(%.1f, %.1f) * %s' % (*v['Size'], scale))]
    if v['Align'] == 'Foot':
        spawn.append(('Particles.SpriteAlignment', roar.VECTOR3, way))
    elif not v['Align']:
        spawn.append(('Particles.SpriteRotation', roar.FLOAT, _random(10) + ' * 360.0'))
    await s.write(layer, 'ParticleSpawnScript', spawn)

    age = 'Particles.NormalizedAge'
    # Full opacity at the birth, so that the blood shows on the frame of the contact.
    late = roar._smooth(v['Hold'], 1.0, age)
    update = [('Particles.Color', roar.COLOR, 'float4(1.0, 1.0, 1.0, %.3f * (1.0 - %s))' % (v['Opacity'], late)),
              ('Particles.DynamicMaterialParameter', roar.VECTOR4, 'float4(%.3f * %s, 0, 0, 0)' % (v['Erode'], late)),
              ('Particles.SpriteSize', roar.VECTOR2, 'Particles.SpriteSize * (1.0 + (%.3f - 1.0) * Engine.DeltaTime / max(Particles.Lifetime, 0.01) * 2.0 * (1.0 - %s))' % (v['Grow'], age))]
    if film:
        update.append(('Particles.SubImageIndex', roar.FLOAT, '%s * %d.0' % (age, cells - 1)))
    await s.write(layer, 'ParticleUpdateScript', update)

    material = FOLDER + '/M_Blood_' + (v['Sheet'] or 'Drop')
    across_cells = float(SHEETS[v['Sheet']][2]) if v['Sheet'] else 1.0
    look = {None: 'Unaligned', 'Velocity': 'VelocityAligned', 'Foot': 'CustomAlignment'}[v['Align']]
    # The spray grows out of the lower end of its cell.
    await s.render(layer, {'Material': {'refPath': '%s.%s' % (material, material.split('/')[-1])}, 'SubImageSize': {'x': across_cells, 'y': across_cells}, 'bSubImageBlend': film,
                           'SortMode': 'ViewDistance', 'Alignment': look, 'FacingMode': 'FaceCamera', 'PivotInUVSpace': {'x': 0.5, 'y': 0.93 if v['Align'] == 'Foot' else 0.5}},
                   ('ColorBinding', 'SubImageIndexBinding', 'SpriteSizeBinding', 'DynamicMaterialBinding'))


async def system(call_tool):
    s = roar._System(call_tool, 'NS_Blood_Stream', FOLDER)
    await s.reset({'Seed': 0.37, 'Scale': 1.0})
    for layer, values in LAYERS.items():
        await _layer(s, layer, values)
    return await s.finish(20.0, 0.2)


def materials():
    return [sheet_material(sheet) for sheet in SHEETS] + [drop_material()]


async def build(call_tool):
    return {'materials': materials(), 'NS_Blood_Stream': await system(call_tool)}
