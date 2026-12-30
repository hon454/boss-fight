# Builds the footstep dust copies in Content/_BossFight/Shared/Footstep from the Niagara examples. Content/_ThirdParty stays untouched.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/Footstep/build_footstep_dust.py', encoding='utf-8').read())
#   result = await build_footstep_dust(call_tool)
# NDC_Footstep (copy of NDC_Footsteps, Gameplay Burst) spawns NS_Footstep_Dust (copy of NS_NDC_Footsteps) once per 2500 cm grid
# cell. UBFGameplayCueNotify_Footstep writes one channel entry per particle, so the counts in DA_Player_Footstep decide how many
# particles a step makes. The sample's channel fields carry these values:
#   Position     the trace hit. Particles start there; the sample's per-foot position offsets are turned off.
#   SurfaceType  particle kind. 0 is a dust sprite (Smoke), 1 is a debris mesh (Debris). Smoke entries of kind 1 get zero
#                lifetime, and Debris spawns only for kind 1.
#   Distance     size scale. Scales the dust sprite size and opacity and the debris mesh scale.
#   Facing       x is the speed scale. Scales how far the dust spreads and the debris launch speed.
#   Color        dust and debris color. The dust multiplies the sandy sprite by twice this color.
#   Normal, Velocity and FootstepType keep their sample use in Debris. The dust does not read them.
# The dust has the material and the motion of the dust under the dragon's paws (build_dragon_ground_fx.py), in the size of a boot: a step
# throws puffs away from the foot, which glide to their place and stay low. The sample's own motion, color and size modules are turned off.
# Base values of the debris are the NS_Footstep_Gravel Rocks defaults (speed 50-150, mesh scale 0.05-0.25), which the table scales per cell.
# A rerun removes the modules that an earlier run added and adds them again.
import importlib
import json
import sys

import unreal

HERE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon'
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import build_dragon_roar_fx as roar

importlib.reload(roar)

FAB_CHANNEL = '/Game/_ThirdParty/NiagaraExamples/FX_NDC/NDC_Footsteps'
FAB_SYSTEM = '/Game/_ThirdParty/NiagaraExamples/FX_NDC/NS_NDC_Footsteps'
CHANNEL = '/Game/_BossFight/Shared/Footstep/NDC_Footstep'
SYSTEM = '/Game/_BossFight/Shared/Footstep/NS_Footstep_Dust'

# --- Dust at scale 1. A puff starts at StartFraction of its way from the foot and glides to its place, which lies between RimFrom and 1 of
# Spread. It is half as high as wide, and Size is its height. Lowest is the part of Size, Spread and Opacity that is left at scale 0.
# The longest life is 1.3 times Life. Opacity is a factor on the alpha of the color.
DUST = {'Size': 28.0, 'Spread': 48.0, 'Opacity': 1.3, 'Lowest': 0.7, 'RimFrom': 0.15, 'StartFraction': 0.45, 'Drag': 6.0, 'Lift': 22.0, 'Height': 5.0,
        'Grow': 1.5, 'Life': 0.7}
DUST_MATERIAL = 'M_Dragon_RoarDust'
DUST_MODULES_OFF = {'ParticleSpawnScript': ('AddVelocity', 'AddVelocity001'),
                    'ParticleUpdateScript': ('GravityForce', 'SubUVAnimation', 'ScaleColor', 'ScaleSpriteSize', 'CameraOffset')}
DEBRIS_SPEED = (50.0, 150.0)
DEBRIS_MESH_SCALE = (0.05, 0.25)

FLOAT = '/Script/Niagara.NiagaraFloat'
INT = '/Script/Niagara.NiagaraInt32'
BOOL = '/Script/Niagara.NiagaraBool'
COLOR = '/Script/CoreUObject.LinearColor'
DATA_INTERFACE = '/Script/NiagaraEditor.NiagaraExt_StackInputData_DataInterface'
LINKED = '/Script/NiagaraEditor.NiagaraExt_StackInputData_Linked'
HLSL = '/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression'


def _system_ref():
    return {'refPath': '%s.%s' % (SYSTEM, SYSTEM.rsplit('/', 1)[1])}


def _input(emitter, script, module, names):
    ref = {'system': _system_ref(), 'scriptName': script, 'moduleName': module, 'inputNameStack': names}
    if emitter:
        ref['emitterName'] = emitter
    return ref


def _value(struct, value):
    return {'struct': {'refPath': struct}, 'value': value}


def _linked(name, struct):
    return _value(LINKED, {'linkedVariable': {'name': name, 'type': {'classStructOrEnum': {'refPath': struct}, 'bIsStatic': False}}})


def _hlsl(expression):
    return _value(HLSL, {'hlslExpression': expression})


def _speed(base):
    return '%s * Particles.ReadFromNDC.Facing.x' % repr(float(base))


def _size(base):
    return '%s * Particles.ReadFromNDC.Distance' % repr(float(base))


def _edits():
    read = {'Channel': {'refPath': '%s.%s' % (CHANNEL, CHANNEL.rsplit('/', 1)[1])}, 'AccessContext': {'accessContext': {}},
            'bAutoLinkToSpawningNDC': True, 'bReadCurrentFrame': False, 'bUpdateSourceDataEveryTick': True,
            'bOverrideSpawnGroupToDataChannelIndex': False, 'bOnlySpawnOnceOnSubticks': True}
    return [
        (_input(None, 'SystemUpdateScript', 'SetVariables_ABF93BFB42F53036DED05294DAE8158B', ['System.NDCRead']),
         _value(DATA_INTERFACE, {'propertyValues': json.dumps(read)})),
        (_input('Smoke', 'EmitterUpdateScript', 'SpawnDirect', ['Min Spawn Count']), _value(INT, {'value': 1})),
        (_input('Smoke', 'EmitterUpdateScript', 'SpawnDirect', ['Max Spawn Count']), _value(INT, {'value': 1})),
        (_input('Smoke', 'ParticleSpawnScript', 'InitializeParticle', ['UsePositionOffset']), _value(BOOL, {'value': 0})),
        (_input('Smoke', 'ParticleUpdateScript', 'Drag', ['Drag']), _value(FLOAT, {'value': DUST['Drag']})),
        (_input('Debris', 'EmitterUpdateScript', 'SpawnConditional', ['Min Spawn Count']), _value(INT, {'value': 1})),
        (_input('Debris', 'EmitterUpdateScript', 'SpawnConditional', ['Max Spawn Count']), _value(INT, {'value': 1})),
        (_input('Debris', 'ParticleSpawnScript', 'InitializeParticle', ['UsePositionOffset']), _value(BOOL, {'value': 0})),
        (_input('Debris', 'ParticleSpawnScript', 'InitializeParticle', ['Color']), _linked('Particles.ReadFromNDC.Color', COLOR)),
        (_input('Debris', 'ParticleSpawnScript', 'InitializeParticle', ['Mesh Uniform Scale Min']), _hlsl(_size(DEBRIS_MESH_SCALE[0]))),
        (_input('Debris', 'ParticleSpawnScript', 'InitializeParticle', ['Mesh Uniform Scale Max']), _hlsl(_size(DEBRIS_MESH_SCALE[1]))),
        (_input('Debris', 'ParticleSpawnScript', 'AddVelocity', ['Velocity Speed', 'Minimum']), _hlsl(_speed(DEBRIS_SPEED[0]))),
        (_input('Debris', 'ParticleSpawnScript', 'AddVelocity', ['Velocity Speed', 'Maximum']), _hlsl(_speed(DEBRIS_SPEED[1]))),
    ]


def _copy(source, target):
    assets = unreal.EditorAssetLibrary
    if not assets.does_asset_exist(target) and not assets.duplicate_asset(source, target):
        raise RuntimeError('could not copy %s to %s' % (source, target))
    return unreal.load_asset(target)


async def _module_names(call_tool, system, script):
    topology = await call_tool(roar.T + 'GetScriptStackTopology', scriptRef={'system': {'refPath': '%s.%s' % (system, system.rsplit('/', 1)[1])},
                                                                             'emitterName': 'Smoke', 'scriptName': script})
    return [module['moduleName'] for module in topology['modules']]


async def _dust(call_tool):
    s = roar._System(call_tool, SYSTEM.rsplit('/', 1)[1], SYSTEM.rsplit('/', 1)[0])
    for script, off in DUST_MODULES_OFF.items():
        sample = await _module_names(call_tool, FAB_SYSTEM, script)
        await s.remove_modules('Smoke', script, [name for name in await _module_names(call_tool, SYSTEM, script) if name not in sample])
        for module in off:
            await call_tool(roar.T + 'SetModuleEnabled', moduleRef=s._module('Smoke', script, module), bEnabled=False)

    # The random numbers come from Particles.UniqueID, which only persistent IDs fill.
    await call_tool(roar.T + 'SetEmitterData', emitterRef={'system': s.ref, 'emitterName': 'Smoke'}, emitterData={'propertyValues': json.dumps({'bRequiresPersistentIDs': True})})

    def scaled(key, field):
        return '(%s * lerp(%s, 1.0, Particles.ReadFromNDC.%s))' % (DUST[key], DUST['Lowest'], field)

    drawn = {key: roar._random(index) for index, key in enumerate(('Direction', 'Distance', 'Height', 'Lift', 'Life', 'Size', 'Rotation'))}
    out = 'float3(cos(6.2832 * %s), sin(6.2832 * %s), 0.0)' % (drawn['Direction'], drawn['Direction'])
    way = '(%s * (%s * sqrt(lerp(%s, 1.0, %s))))' % (out, scaled('Spread', 'Facing.x'), DUST['RimFrom'] ** 2, drawn['Distance'])
    height = '(%s * (0.7 + 0.6 * %s))' % (scaled('Size', 'Distance'), drawn['Size'])
    await s.write('Smoke', 'ParticleSpawnScript', [
        ('Particles.Position', '/Script/Niagara.NiagaraPosition', 'Particles.ReadFromNDC.Position + %s * %s + float3(0.0, 0.0, %s * %s)' % (way, DUST['StartFraction'], DUST['Height'], drawn['Height'])),
        ('Particles.Velocity', roar.VECTOR3, '%s * %s + float3(0.0, 0.0, %s * (0.3 + %s))' % (way, (1.0 - DUST['StartFraction']) * DUST['Drag'], DUST['Lift'], drawn['Lift'])),
        ('Particles.Lifetime', roar.FLOAT, 'Particles.ReadFromNDC.SurfaceType == 0 ? %s * (0.7 + 0.6 * %s) : 0.0' % (DUST['Life'], drawn['Life'])),
        ('Particles.Color', roar.COLOR, 'float4(2.0 * Particles.ReadFromNDC.Color.rgb, 0.0)'),
        ('Particles.SpriteSize', roar.VECTOR2, 'float2(2.0 * %s, %s)' % (height, height)),
        ('Particles.SpriteRotation', roar.FLOAT, '(%s - 0.5) * 20.0' % drawn['Rotation']),
        ('Particles.UVScale', roar.VECTOR2, 'float2(1.0, 1.0)'),
        ('Particles.SubImageIndex', roar.FLOAT, '0.0')])

    age = 'Particles.NormalizedAge'
    fade = 'Particles.ReadFromNDC.Color.a * %s * %s * (1.0 - %s)' % (scaled('Opacity', 'Distance'), roar._smooth(0.0, 0.05, age), roar._smooth(0.4, 1.0, age))
    await s.write('Smoke', 'ParticleUpdateScript', [
        ('Particles.Color', roar.COLOR, 'float4(Particles.Color.rgb, %s)' % fade), ('Particles.SubImageIndex', roar.FLOAT, age + ' * 63.0'),
        ('Particles.SpriteSize', roar.VECTOR2, 'Particles.SpriteSize * (1.0 + %s * Engine.DeltaTime / max(Particles.Lifetime, 0.01))' % (DUST['Grow'] - 1.0))])
    await s.render('Smoke', {'Material': {'refPath': '%s/%s.%s' % (roar.MATERIALS, DUST_MATERIAL, DUST_MATERIAL)}, 'SubImageSize': {'x': 8.0, 'y': 8.0}, 'bSubImageBlend': True,
                             'SortMode': 'ViewDistance', 'Alignment': 'Unaligned', 'FacingMode': 'FaceCamera', 'PivotInUVSpace': {'x': 0.5, 'y': 0.92}, 'bCastShadows': False},
                   ('ColorBinding', 'SubImageIndexBinding', 'SpriteSizeBinding', 'VelocityBinding', 'SpriteRotationBinding', 'UVScaleBinding'))
    # Without an entry in the channel the system draws nothing, so its size is not checked here.
    await s.finish(0.0)


async def build_footstep_dust(call_tool):
    channel = _copy(FAB_CHANNEL, CHANNEL)
    _copy(FAB_SYSTEM, SYSTEM)
    tool = 'NiagaraToolsets.NiagaraToolset_System.'
    result = {'edits': []}
    data_channel = channel.get_editor_property('data_channel')
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': data_channel.get_path_name()},
                    values=json.dumps({'DefaultSystemToSpawn': _system_ref()['refPath']}))

    emitters = [str(handle.get_editor_property('name')) for handle in unreal.load_asset(SYSTEM).get_editor_property('emitter_handles')]
    if 'Decal' in emitters:
        await call_tool(tool + 'RemoveEmitter', emitterRef={'system': _system_ref(), 'emitterName': 'Decal'})
    result['emitters'] = [str(handle.get_editor_property('name')) for handle in unreal.load_asset(SYSTEM).get_editor_property('emitter_handles')]

    for ref, data in _edits():
        stored = await call_tool(tool + 'SetStackInputData', stackInputRef=ref, inputData=data)
        result['edits'].append({'input': '%s/%s/%s/%s' % (ref.get('emitterName', 'System'), ref['scriptName'], ref['moduleName'], '.'.join(ref['inputNameStack'])),
                                'stored': json.loads(stored) if isinstance(stored, str) else stored})

    await _dust(call_tool)
    unreal.EditorAssetLibrary.save_asset(SYSTEM, False)
    unreal.EditorAssetLibrary.save_asset(CHANNEL, False)
    return result
