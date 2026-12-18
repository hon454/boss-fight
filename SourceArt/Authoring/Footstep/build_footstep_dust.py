# Builds the footstep dust copies in Content/_BossFight/Shared from the Niagara examples. Content/Fab stays untouched.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/Footstep/build_footstep_dust.py', encoding='utf-8').read())
#   result = await build_footstep_dust(call_tool)
# NDC_Footstep (copy of NDC_Footsteps, Gameplay Burst) spawns NS_Footstep_Dust (copy of NS_NDC_Footsteps) once per 2500 cm grid
# cell. UBFGameplayCueNotify_Footstep writes one channel entry per particle, so the counts in DA_Player_Footstep decide how many
# particles a step makes. The sample's channel fields carry these values:
#   Position     the trace hit. Particles start there; the sample's per-foot position offsets are turned off.
#   SurfaceType  particle kind. 0 is a dust sprite (Smoke), 1 is a debris mesh (Debris). Smoke entries of kind 1 get zero
#                lifetime and size, and Debris spawns only for kind 1.
#   Distance     size scale. Scales the dust sprite size and the debris mesh scale.
#   Facing       x is the speed scale. Scales the dust and debris launch speed.
#   Color        dust and debris color.
#   Normal, Velocity and FootstepType keep their sample use (launch direction, drag with the character, nothing).
# Base values: dust from NS_NDC_Footsteps Smoke, debris from the NS_Footstep_Gravel Rocks defaults (speed 50-150, mesh scale
# 0.05-0.25), which the table scales per cell.
import json

import unreal

FAB_CHANNEL = '/Game/Fab/NiagaraExamples/FX_NDC/NDC_Footsteps'
FAB_SYSTEM = '/Game/Fab/NiagaraExamples/FX_NDC/NS_NDC_Footsteps'
CHANNEL = '/Game/_BossFight/Shared/NDC_Footstep'
SYSTEM = '/Game/_BossFight/Shared/NS_Footstep_Dust'

DUST_LIFETIME = 0.6
DUST_SIZE = 100.0
DUST_SPEED = (20.0, 30.0)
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


def _float_array(values):
    return _value(DATA_INTERFACE, {'propertyValues': json.dumps({'FloatData': values, 'GpuSyncMode': 'SyncCpuToGpu', 'MaxElements': 0})})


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
        (_input('Smoke', 'ParticleSpawnScript', 'InitializeParticle', ['Lifetime', 'A', 'Float Selection Array']), _float_array([DUST_LIFETIME, 0.0])),
        (_input('Smoke', 'ParticleSpawnScript', 'InitializeParticle', ['Uniform Sprite Size', 'A', 'Float Selection Array']), _float_array([DUST_SIZE, 0.0])),
        (_input('Smoke', 'ParticleSpawnScript', 'InitializeParticle', ['Color']), _linked('Particles.ReadFromNDC.Color', COLOR)),
        (_input('Smoke', 'ParticleSpawnScript', 'AddVelocity', ['Velocity Speed Scale', 'Minimum']), _hlsl(_speed(DUST_SPEED[0]))),
        (_input('Smoke', 'ParticleSpawnScript', 'AddVelocity', ['Velocity Speed Scale', 'Maximum']), _hlsl(_speed(DUST_SPEED[1]))),
        (_input('Smoke', 'ParticleUpdateScript', 'ScaleSpriteSize', ['Uniform Curve Scale']), _linked('Particles.Distance', FLOAT)),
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

    unreal.EditorAssetLibrary.save_asset(SYSTEM, False)
    unreal.EditorAssetLibrary.save_asset(CHANNEL, False)
    return result
