# Builds NS_Dragon_Fireball, the burning ball of RearingFireballs (user, 2026-12-17: "make it a ball"). The Fab assets have no
# fireball system; the breath flame NS_DragonFlame_Fire01 pointed back along the flight read as a jet from the mouth.
# Run in the editor through the MCP's execute_python, which provides call_tool:
#     exec(open(<this file>).read()); await build(call_tool)
# The system is rebuilt from the engine's emitter templates every run, so this file is its source of truth.
#
# Core: one sprite in local space that rides the flight anchor of GC_Dragon_Fireball. MI_FireBall_8x8 (NiagaraExamples, an 8x8
# looping fireball flipbook that no other effect uses) at 30 frames a second. The ball fills about 0.55 of a cell, so a sprite
# of CORE_SIZE reads as a ball of CORE_SIZE * 0.55 across.
# Trail: the same flipbook in world space, spawned along the flight and fading out, so the ball leaves a short burning wake
# behind it instead of a jet ahead of it.
# Light: an orange point light on the core.

import json

SYSTEM_DIR = '/Game/_BossFight/Dragon/FX'
SYSTEM_NAME = 'NS_Dragon_Fireball'
SYSTEM = {'refPath': '%s/%s.%s' % (SYSTEM_DIR, SYSTEM_NAME, SYSTEM_NAME)}
MATERIAL = '/Game/Fab/NiagaraExamples/Materials/MI_FireBall_8x8.MI_FireBall_8x8'
SINGLE = '/Niagara/DefaultAssets/Templates/Emitters/SingleLoopingParticle.SingleLoopingParticle'
FOUNTAIN = '/Niagara/DefaultAssets/Templates/Emitters/Fountain.Fountain'
TEMPLATE_SYSTEM = '/Niagara/DefaultAssets/DefaultSystem.DefaultSystem'
SUBUV = '/Niagara/Modules/Update/SubUV/V2/SubUVAnimation.SubUVAnimation'
DYNAMIC = '/Niagara/Modules/Update/Material/DynamicMaterialParameters.DynamicMaterialParameters'
T = 'NiagaraToolsets.NiagaraToolset_System.'

# The hit sphere has radius 100 (build_dragon_patterns_phase1.FIRE_RADIUS). A 380 cm sprite draws a ball about 210 cm across.
CORE_SIZE = 380.0
FRAME_RATE = 30.0
TRAIL_RATE = 60.0
TRAIL_LIFETIME = (0.15, 0.3)
TRAIL_SIZE = (120.0, 200.0)
# The light renderer reads the particle's colour (white, unset) plus ColorAdd, and Particles.LightRadius (unset: 100 cm) times
# RadiusScale.
# M_SmokeAndFire_Sprites (MI_FireBall_8x8's parent) lights the flipbook's emission channel by blackbody temperature from the
# particle's dynamic parameter 0: (Emissive Gain, Temperature Scale, Temperature Exponent, Opacity Exponent). Left at the
# material's default (1, 0, 1, 1) the ball has no heat and renders as white smoke.
CORE_HEAT = (4.0, 1.4, 1.0, 1.6)
TRAIL_HEAT = (3.0, 1.1, 1.0, 2.0)
LIGHT_RADIUS = 900.0
LIGHT_COLOR_ADD = {'x': 7.0, 'y': 2.5, 'z': 0.2}


def _plain(o):
    return json.loads(json.dumps(o, default=lambda x: dict(x)))


async def _set(call_tool, emitter, script, module, name, value):
    ref = {'system': SYSTEM, 'emitterName': emitter, 'scriptName': script, 'moduleName': module, 'inputNameStack': [name]}
    schema = _plain(await call_tool(T + 'GetStackInputSchema', stackInputRef=ref))
    kind = schema['type']['classStructOrEnum']['refPath']
    if schema.get('enumEntries'):
        entry = [e for e in schema['enumEntries'] if e['displayName'] == value]
        if not entry:
            raise ValueError('%s.%s has no option %s' % (module, name, value))
        data = {'struct': {'refPath': '/Script/NiagaraEditor.NiagaraExt_StackInputData_Enum'},
                'value': {'enum': {'refPath': kind}, 'enumName': entry[0]['name']}}
    elif kind.endswith('NiagaraBool'):
        data = {'struct': {'refPath': kind}, 'value': {'value': -1 if value else 0}}
    elif kind.endswith('NiagaraFloat') or kind.endswith('NiagaraInt32'):
        data = {'struct': {'refPath': kind}, 'value': {'value': value}}
    else:
        data = {'struct': {'refPath': kind}, 'value': value}
    await call_tool(T + 'SetStackInputData', stackInputRef=ref, inputData=data)


async def _renderer(call_tool, emitter, index, values):
    await call_tool(T + 'SetRendererData', rendererRef={'system': SYSTEM, 'emitterName': emitter, 'rendererIndex': index},
                    rendererData={'propertyValues': json.dumps(values)})


async def _emitter_names(call_tool):
    return [e['emitterName'] for e in _plain(await call_tool(T + 'GetSystemSummary', system=SYSTEM))['emitters']]


async def _subuv(call_tool, emitter):
    await call_tool(T + 'AddModule', moduleLocationRef={'system': SYSTEM, 'emitterName': emitter, 'scriptName': 'ParticleUpdateScript'},
                    moduleAsset={'refPath': SUBUV})
    await _set(call_tool, emitter, 'ParticleUpdateScript', 'SubUVAnimation', 'SubUV Animation Mode', 'Infinite Loop')
    await _set(call_tool, emitter, 'ParticleUpdateScript', 'SubUVAnimation', 'Define SubUV Setup Manually', 'Manual')
    await _set(call_tool, emitter, 'ParticleUpdateScript', 'SubUVAnimation', 'Manual SubImage Size', {'x': 8.0, 'y': 8.0})
    await _set(call_tool, emitter, 'ParticleUpdateScript', 'SubUVAnimation', 'Playback Mode', 'Frames Per Second')
    await _set(call_tool, emitter, 'ParticleUpdateScript', 'SubUVAnimation', 'Frames Per Second', FRAME_RATE)
    await _set(call_tool, emitter, 'ParticleUpdateScript', 'SubUVAnimation', 'Random Start Frame', True)


async def _heat(call_tool, emitter, values):
    await call_tool(T + 'AddModule', moduleLocationRef={'system': SYSTEM, 'emitterName': emitter, 'scriptName': 'ParticleUpdateScript'},
                    moduleAsset={'refPath': DYNAMIC})
    await _set(call_tool, emitter, 'ParticleUpdateScript', 'DynamicMaterialParameters', 'Write Parameter Index 0', 'Float')
    for index, value in enumerate(values):
        await _set(call_tool, emitter, 'ParticleUpdateScript', 'DynamicMaterialParameters', 'Module.Index0Float%dWrite' % index, True)
        await _set(call_tool, emitter, 'ParticleUpdateScript', 'DynamicMaterialParameters', 'Index 0 Param %d' % (index + 1), value)


async def build(call_tool):
    import unreal
    # An existing system keeps its asset (GC_Dragon_Fireball points at it) and loses its emitters.
    if not unreal.EditorAssetLibrary.does_asset_exist(SYSTEM_DIR + '/' + SYSTEM_NAME):
        await call_tool(T + 'CreateNiagaraSystem', assetName=SYSTEM_NAME, assetPath=SYSTEM_DIR, templateSystem={'refPath': TEMPLATE_SYSTEM})
    for name in await _emitter_names(call_tool):
        await call_tool(T + 'RemoveEmitter', emitterRef={'system': SYSTEM, 'emitterName': name})

    sprite = {'Material': {'refPath': MATERIAL}, 'SubImageSize': {'x': 8, 'y': 8}, 'bSubImageBlend': False, 'bCastShadows': False}

    # Core: the template spawns one particle per loop that lives one loop. Infinite loops keep a ball alive for the whole flight.
    await call_tool(T + 'AddEmitter', system=SYSTEM, templateEmitter={'refPath': SINGLE}, emitterName='Core')
    await _set(call_tool, 'Core', 'EmitterUpdateScript', 'EmitterState', 'Life Cycle Mode', 'Self')
    await _set(call_tool, 'Core', 'EmitterUpdateScript', 'EmitterState', 'Loop Behavior', 'Infinite')
    await _set(call_tool, 'Core', 'ParticleSpawnScript', 'InitializeParticle', 'Uniform Sprite Size', CORE_SIZE)
    await _set(call_tool, 'Core', 'ParticleSpawnScript', 'InitializeParticle', 'Sprite Rotation Mode', 'Random')
    await _subuv(call_tool, 'Core')
    await _heat(call_tool, 'Core', CORE_HEAT)
    await call_tool(T + 'SetEmitterData', emitterRef={'system': SYSTEM, 'emitterName': 'Core'}, emitterData={'propertyValues': json.dumps({'bLocalSpace': True})})
    await _renderer(call_tool, 'Core', 0, sprite)
    light = _plain(await call_tool(T + 'AddRenderer', newRendererLocation={'system': SYSTEM, 'emitterName': 'Core'},
                                   rendererClass={'refPath': '/Script/Niagara.NiagaraLightRendererProperties'}))
    light_index = light.get('returnValue', light)['rendererIndex']
    await _renderer(call_tool, 'Core', light_index, {'RadiusScale': LIGHT_RADIUS / 100.0, 'ColorAdd': LIGHT_COLOR_ADD})

    # Trail: the fountain without its upward burst and gravity; particles stay where they were born and fade.
    await call_tool(T + 'AddEmitter', system=SYSTEM, templateEmitter={'refPath': FOUNTAIN}, emitterName='Trail')
    for module in ('AddVelocity', 'GravityForce'):
        await call_tool(T + 'SetModuleEnabled', moduleRef={'system': SYSTEM, 'emitterName': 'Trail',
                                                            'scriptName': 'ParticleSpawnScript' if module == 'AddVelocity' else 'ParticleUpdateScript',
                                                            'moduleName': module}, bEnabled=False)
    await _set(call_tool, 'Trail', 'EmitterUpdateScript', 'SpawnRate', 'SpawnRate', TRAIL_RATE)
    await _set(call_tool, 'Trail', 'ParticleSpawnScript', 'InitializeParticle', 'Lifetime Min', TRAIL_LIFETIME[0])
    await _set(call_tool, 'Trail', 'ParticleSpawnScript', 'InitializeParticle', 'Lifetime Max', TRAIL_LIFETIME[1])
    await _set(call_tool, 'Trail', 'ParticleSpawnScript', 'InitializeParticle', 'Uniform Sprite Size Min', TRAIL_SIZE[0])
    await _set(call_tool, 'Trail', 'ParticleSpawnScript', 'InitializeParticle', 'Uniform Sprite Size Max', TRAIL_SIZE[1])
    await _set(call_tool, 'Trail', 'ParticleSpawnScript', 'ShapeLocation', 'Sphere Radius', 40.0)
    await _subuv(call_tool, 'Trail')
    await _heat(call_tool, 'Trail', TRAIL_HEAT)
    await _renderer(call_tool, 'Trail', 0, sprite)

    unreal.EditorAssetLibrary.save_asset(SYSTEM_DIR + '/' + SYSTEM_NAME, only_if_is_dirty=False)
    state = _plain(await call_tool(T + 'GetSystemCompileState', system=SYSTEM))
    issues = _plain(await call_tool(T + 'GetStackIssues', system=SYSTEM))
    return {'system': SYSTEM['refPath'], 'emitters': await _emitter_names(call_tool), 'compile': state, 'issues': issues}
