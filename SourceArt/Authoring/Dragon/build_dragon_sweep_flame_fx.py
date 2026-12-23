# Builds NS_Dragon_SweepFlame, the flame of FlameSweep (spec Q-037), from a copy of the breath's NS_DragonFlame_Fire01 (Fab).
# The user drew it on 2026-12-23: bright fire from deep in the throat, narrow there, widening to 14 degrees in side view.
# Run in the editor through the MCP's execute_python, which provides call_tool:
#     exec(open(<this file>).read()); await build(call_tool)
# The copy is made once, because GC_Dragon_FlameSweep points at it. Every run writes all the values below again.
#
# The Fab flame cannot start in a mouth. Three things in it hide or bend its first metres. Each was put back alone and filmed (2026-12-23):
#   - The GPU particles die where the camera cannot see them. The cheek hides them at birth, and only scraps of the flame are left.
#   - From 0.025 s on the particles collide, the sprites with the dragon's bodies and the GPU ones with the scene depth. Smoke and fire
#     stick to the cheek and the neck.
#   - Its opacity rises from 0 at birth to 1 at a third of its life, which is over 15 m from the mouth. The start is pale.

import asyncio
import json

SYSTEM_DIR = '/Game/_BossFight/Dragon/FX'
SYSTEM_NAME = 'NS_Dragon_SweepFlame'
SYSTEM = {'refPath': '%s/%s.%s' % (SYSTEM_DIR, SYSTEM_NAME, SYSTEM_NAME)}
SOURCE = '/Game/Fab/DragonAndFlameFX/FX/DragonFlame/NS_DragonFlame_Fire01'
T = 'NiagaraToolsets.NiagaraToolset_System.'

FLAMES = ('Main_Flame', 'Main_Flame_Volume')
# Module names differ between the emitters.
COLLISION = {'Main_Flame': 'Collision001', 'Main_Flame_Volume': 'Collision001', 'Smoke': 'Collision001', 'Heat_Haze': 'Collision', 'Ember': 'Collision'}
GPU = ('Main_Flame_Volume', 'Smoke', 'Heat_Haze', 'Ember')

# Seconds. Particles leave at 37 to 60 m/s, so the slowest is then about 3.7 m from the throat. The teeth are 2 m from it.
COLLISION_START = 0.1
CONE_ANGLE = 15.0
# The flame's lights take the particles' colour and opacity and cast no shadow. At full strength the opaque start paints the outside of
# the head red through the skin.
LIGHT_SCALE = 0.015
# Keys are (share of the particle's life, value). A particle travels about 60 m in one life.
FLAME_ALPHA = [(0.0, 1.0), (0.344, 1.0), (1.0, 0.0)]
FLAME_SIZE = [(0.0, 0.12), (0.05, 0.22), (0.28, 0.75), (0.6, 1.2)]
# The smoke and the haze show only outside the mouth.
SMOKE_ALPHA = [(0.0, 0.0), (0.08, 0.0), (0.3, 1.0), (1.0, 0.0)]
HAZE_SIZE = [(0.0, 0.0), (0.05, 0.0), (0.8, 1.0)]


def _plain(o):
    return json.loads(json.dumps(o, default=lambda x: dict(x)))


def _keys(points):
    return [{'interpMode': 'RCIM_Linear', 'tangentMode': 'RCTM_Auto', 'tangentWeightMode': 'RCTWM_WeightedNone', 'time': t, 'value': v,
             'arriveTangent': 0, 'arriveTangentWeight': 0, 'leaveTangent': 0, 'leaveTangentWeight': 0} for t, v in points]


def _number(kind, value):
    return {'struct': {'refPath': '/Script/Niagara.' + kind}, 'value': {'value': value}}


def _ref(emitter, script, module, *inputs):
    return {'system': SYSTEM, 'emitterName': emitter, 'scriptName': script, 'moduleName': module, 'inputNameStack': list(inputs)}


async def _compiled(call_tool):
    for _ in range(120):
        state = _plain(await call_tool(T + 'GetSystemCompileState', system=SYSTEM))
        if not state['bIsCompiling'] and not state['bIsStale']:
            break
        await asyncio.sleep(0.5)
    errors = [e['message'] for s in state['scripts'] for e in s['compileEvents'] if e['severity'] == 'Error']
    if errors or state['bIsCompiling'] or state['bIsStale']:
        raise RuntimeError('%s does not compile: %s' % (SYSTEM_NAME, errors[:3]))


async def _set(call_tool, ref, data):
    await call_tool(T + 'SetStackInputData', stackInputRef=ref, inputData=data)
    # An edit during a compile can be left out of the system.
    await _compiled(call_tool)


async def _curve(call_tool, ref, name, points):
    """Replaces one curve of a curve input and keeps its other curves."""
    data = _plain(await call_tool(T + 'GetStackInputData', stackInputRef=ref))
    values = json.loads(data['value']['propertyValues'])
    values[name]['keys'] = _keys(points)
    data['value']['propertyValues'] = json.dumps(values)
    await _set(call_tool, ref, data)


async def build(call_tool):
    path = SYSTEM_DIR + '/' + SYSTEM_NAME
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.duplicate_asset(SOURCE, path)
    update, spawn = 'ParticleUpdateScript', 'ParticleSpawnScript'
    for emitter, module in COLLISION.items():
        await _set(call_tool, _ref(emitter, update, module, 'Collision Enabled', 'A'), _number('NiagaraFloat', COLLISION_START))
        if emitter in GPU:
            await _set(call_tool, _ref(emitter, update, module, 'Kill Occluded Particles'), _number('NiagaraBool', 0))
    await call_tool(T + 'SetRendererData', rendererRef={'system': SYSTEM, 'emitterName': 'Main_Flame', 'rendererIndex': 1},
                    rendererData={'propertyValues': json.dumps({'DiffuseScale': LIGHT_SCALE, 'SpecularScale': LIGHT_SCALE})})
    for emitter in FLAMES:
        await _set(call_tool, _ref(emitter, spawn, 'AddVelocity', 'Cone Angle'), _number('NiagaraFloat', CONE_ANGLE))
        await _curve(call_tool, _ref(emitter, update, 'Color', 'Color', 'ColorCurve'), 'AlphaCurve', FLAME_ALPHA)
        await _curve(call_tool, _ref(emitter, update, 'ScaleSpriteSize001', 'Uniform Curve Sprite Scale'), 'Curve', FLAME_SIZE)
    await _set(call_tool, _ref('Smoke', spawn, 'AddVelocity', 'Cone Angle'), _number('NiagaraFloat', CONE_ANGLE))
    await _set(call_tool, _ref('Heat_Haze', spawn, 'AddVelocity', 'Cone Angle'), _number('NiagaraFloat', CONE_ANGLE))
    await _curve(call_tool, _ref('Smoke', update, 'Color', 'Color', 'ColorCurve'), 'AlphaCurve', SMOKE_ALPHA)
    await _curve(call_tool, _ref('Heat_Haze', update, 'ScaleSpriteSize', 'Uniform Curve Sprite Scale'), 'Curve', HAZE_SIZE)
    await _compiled(call_tool)
    unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
    return path
