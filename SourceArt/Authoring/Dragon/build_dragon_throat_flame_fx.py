# Builds the dragon's flames that start deep in the throat, from copies of NS_DragonFlame_Fire01 (Fab):
#   NS_Dragon_SweepFlame, FlameSweep (spec Q-037). The user drew it on 2026-12-23: bright fire from deep in the throat, narrow there,
#     widening to 14 degrees in side view.
#   NS_Dragon_LineFlame, LineBreath (spec Q-051). Outside the mouth it is as wide as the Fab flame it replaces.
# Run in the editor through the MCP's execute_python, which provides call_tool:
#     exec(open(<this file>).read()); await build(call_tool, 'NS_Dragon_LineFlame')
# A copy is made once, because its GameplayCue points at it. Every run writes all the values below again.
#
# The Fab flame cannot start in a mouth. Three things in it hide or bend its first metres. Each was put back alone and filmed (2026-12-23):
#   - The GPU particles die where the camera cannot see them. The cheek hides them at birth, and only scraps of the flame are left.
#   - From 0.025 s on the particles collide, the sprites with the dragon's bodies and the GPU ones with the scene depth. Smoke and fire
#     stick to the cheek and the neck.
#   - Its opacity rises from 0 at birth to 1 at a third of its life, which is over 15 m from the mouth. The start is pale.

import asyncio
import json

SYSTEM_DIR = '/Game/_BossFight/Dragon/FX'
SOURCE = '/Game/Fab/DragonAndFlameFX/FX/DragonFlame/NS_DragonFlame_Fire01'
T = 'NiagaraToolsets.NiagaraToolset_System.'

FLAMES = ('Main_Flame', 'Main_Flame_Volume')
# Module names differ between the emitters.
COLLISION = {'Main_Flame': 'Collision001', 'Main_Flame_Volume': 'Collision001', 'Smoke': 'Collision001', 'Heat_Haze': 'Collision', 'Ember': 'Collision'}
GPU = ('Main_Flame_Volume', 'Smoke', 'Heat_Haze', 'Ember')

# Seconds. Particles leave at 37 to 60 m/s, so the slowest is then about 3.7 m from the throat. The teeth are 2 m from it.
COLLISION_START = 0.1
# The flame's lights take the particles' colour and opacity and cast no shadow. At full strength the opaque start paints the outside of
# the head red through the skin.
LIGHT_SCALE = 0.015
# Keys are (share of the particle's life, value). A particle travels about 60 m in one life.
FLAME_ALPHA = [(0.0, 1.0), (0.344, 1.0), (1.0, 0.0)]
# Per flame: the cone the particles leave in, degrees, and the size of the fire sprites. The Fab flame has 15 and (0, 0.2), (0.6, 1).
SHAPES = {
    'NS_Dragon_SweepFlame': {'cone': 15.0, 'size': [(0.0, 0.12), (0.05, 0.22), (0.28, 0.75), (0.6, 1.2)]},
    'NS_Dragon_LineFlame': {'cone': 12.0, 'size': [(0.0, 0.12), (0.05, 0.2), (0.6, 1.0)]},
}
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


def _system(name):
    return {'refPath': '%s/%s.%s' % (SYSTEM_DIR, name, name)}


def _ref(name, emitter, script, module, *inputs):
    return {'system': _system(name), 'emitterName': emitter, 'scriptName': script, 'moduleName': module, 'inputNameStack': list(inputs)}


async def _compiled(call_tool, name):
    for _ in range(120):
        state = _plain(await call_tool(T + 'GetSystemCompileState', system=_system(name)))
        if not state['bIsCompiling'] and not state['bIsStale']:
            break
        await asyncio.sleep(0.5)
    errors = [e['message'] for s in state['scripts'] for e in s['compileEvents'] if e['severity'] == 'Error']
    if errors or state['bIsCompiling'] or state['bIsStale']:
        raise RuntimeError('%s does not compile: %s' % (name, errors[:3]))


async def _set(call_tool, ref, data):
    await call_tool(T + 'SetStackInputData', stackInputRef=ref, inputData=data)
    # An edit during a compile can be left out of the system.
    await _compiled(call_tool, ref['system']['refPath'].split('.')[-1])


async def _curve(call_tool, ref, name, points):
    """Replaces one curve of a curve input and keeps its other curves."""
    data = _plain(await call_tool(T + 'GetStackInputData', stackInputRef=ref))
    values = json.loads(data['value']['propertyValues'])
    values[name]['keys'] = _keys(points)
    data['value']['propertyValues'] = json.dumps(values)
    await _set(call_tool, ref, data)


async def build(call_tool, name):
    path = SYSTEM_DIR + '/' + name
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.duplicate_asset(SOURCE, path)
    shape = SHAPES[name]
    cone = _number('NiagaraFloat', shape['cone'])
    update, spawn = 'ParticleUpdateScript', 'ParticleSpawnScript'
    for emitter, module in COLLISION.items():
        await _set(call_tool, _ref(name, emitter, update, module, 'Collision Enabled', 'A'), _number('NiagaraFloat', COLLISION_START))
        if emitter in GPU:
            await _set(call_tool, _ref(name, emitter, update, module, 'Kill Occluded Particles'), _number('NiagaraBool', 0))
    await call_tool(T + 'SetRendererData', rendererRef={'system': _system(name), 'emitterName': 'Main_Flame', 'rendererIndex': 1},
                    rendererData={'propertyValues': json.dumps({'DiffuseScale': LIGHT_SCALE, 'SpecularScale': LIGHT_SCALE})})
    for emitter in FLAMES:
        await _set(call_tool, _ref(name, emitter, spawn, 'AddVelocity', 'Cone Angle'), cone)
        await _curve(call_tool, _ref(name, emitter, update, 'Color', 'Color', 'ColorCurve'), 'AlphaCurve', FLAME_ALPHA)
        await _curve(call_tool, _ref(name, emitter, update, 'ScaleSpriteSize001', 'Uniform Curve Sprite Scale'), 'Curve', shape['size'])
    await _set(call_tool, _ref(name, 'Smoke', spawn, 'AddVelocity', 'Cone Angle'), cone)
    await _set(call_tool, _ref(name, 'Heat_Haze', spawn, 'AddVelocity', 'Cone Angle'), cone)
    await _curve(call_tool, _ref(name, 'Smoke', update, 'Color', 'Color', 'ColorCurve'), 'AlphaCurve', SMOKE_ALPHA)
    await _curve(call_tool, _ref(name, 'Heat_Haze', update, 'ScaleSpriteSize', 'Uniform Curve Sprite Scale'), 'Curve', HAZE_SIZE)
    await _compiled(call_tool, name)
    unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
    return path
