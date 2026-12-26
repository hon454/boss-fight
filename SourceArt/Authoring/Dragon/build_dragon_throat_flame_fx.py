# Builds the dragon's flames that start deep in the throat, from copies of NS_DragonFlame_Fire01 (Fab):
#   NS_Dragon_SweepFlame, FlameSweep (spec Q-037). The user drew it on 2026-12-23: bright fire from deep in the throat, narrow there,
#     widening to 14 degrees in side view.
#   NS_Dragon_LineFlame, LineBreath (spec Q-051). Outside the mouth it is as wide as the Fab flame it replaces.
#   NS_Dragon_BackJumpFlame, BackJumpBreath (spec Q-040). One of the seven lines of its fan. It arrives with the hit spheres.
#   NS_Dragon_RushFlame, RushCombo (spec Q-042). A puff that starts the attack and hits nobody. It stops close in front of the mouth.
# Run in the editor through the MCP's execute_python, which provides call_tool:
#     exec(open(<this file>).read()); await build(call_tool, 'NS_Dragon_LineFlame')
# A copy is made once, because its GameplayCue points at it. Every run writes all the values below again.
#
# The Fab flame cannot start in a mouth. Three things in it hide or bend its first metres. Each was put back alone and filmed (2026-12-23):
#   - The GPU particles die where the camera cannot see them. The cheek hides them at birth, and only scraps of the flame are left.
#   - From 0.025 s on the particles collide, the sprites with the dragon's bodies and the GPU ones with the scene depth. Smoke and fire
#     stick to the cheek and the neck.
#   - Its opacity rises from 0 at birth to 1 at a third of its life, which is over 15 m from the mouth. The start is pale.
#
# Ground_Burn, the soot the fire leaves where it hits, is the emitter that dropped black scraps after a breath (spec Q-079; turned off alone,
# the scraps were gone). It drew masked sprites up to 37 cm above the floor or on a body and let them sink for two seconds. Here it draws
# decals where the fire hit a level floor, and nothing where it hit a body.

import asyncio
import json

SYSTEM_DIR = '/Game/_BossFight/Dragon/FX'
SOURCE = '/Game/Fab/DragonAndFlameFX/FX/DragonFlame/NS_DragonFlame_Fire01'
T = 'NiagaraToolsets.NiagaraToolset_System.'

FLAMES = ('Main_Flame', 'Main_Flame_Volume')
# Module names differ between the emitters.
COLLISION = {'Main_Flame': 'Collision001', 'Main_Flame_Volume': 'Collision001', 'Smoke': 'Collision001', 'Heat_Haze': 'Collision', 'Ember': 'Collision'}
GPU = ('Main_Flame_Volume', 'Smoke', 'Heat_Haze', 'Ember')

# Seconds. Particles leave at 37 to 60 m/s, so the slowest is then about 3.7 m from the throat, and 2.7 m for BackJumpBreath. The teeth are
# 2 m from it.
COLLISION_START = 0.1
# The flame's lights take the particles' colour and opacity and cast no shadow. At full strength the opaque start paints the outside of
# the head red through the skin.
LIGHT_SCALE = 0.015
# Keys are (share of the particle's life, value). A particle travels about 60 m in one life.
FLAME_ALPHA = [(0.0, 1.0), (0.344, 1.0), (1.0, 0.0)]
# Per flame: the cone the particles leave in, degrees, and the size of the fire sprites. The Fab flame has 15 and (0, 0.2), (0.6, 1).
# flight replaces the Fab flame's speeds (2500 to 4000) and drags, 1/s (0.2 to 1), and multiplies its lifetimes. The effect flies at the
# speed times its Velocity parameter, 1.5, in cm/s.
# The mouth of BackJumpBreath rises while it breathes. Fire under way keeps the direction it left in, so it hangs below the mouth's axis, and
# more so the slower it is. The spheres fly at 25 m/s. Fast fire with a high drag hangs less near the mouth and still reaches the ground 14 to
# 23 m away with the spheres. The wide range of speeds fills the outer side of the bend. With faster fire than this the hit comes more than
# 0.1 s after the fire (measured in PIE, 2026-12-24).
SHAPES = {
    'NS_Dragon_SweepFlame': {'cone': 15.0, 'size': [(0.0, 0.12), (0.05, 0.22), (0.28, 0.75), (0.6, 1.2)]},
    'NS_Dragon_LineFlame': {'cone': 12.0, 'size': [(0.0, 0.12), (0.05, 0.2), (0.6, 1.0)]},
    'NS_Dragon_BackJumpFlame': {'cone': 12.0, 'size': [(0.0, 0.12), (0.05, 0.2), (0.6, 1.0)],
                                'flight': {'speed': (1800.0, 3600.0), 'drag': (0.5, 1.4), 'life': 1.55},
                                # The seven lines hit the floor together in front of the mouth, and their marks piled up into a black patch. The
                                # flames are still small there and touch the floor from under 20 cm (see SOOT_EVENTS). Those leave no mark.
                                'soot': '(Particles.UniqueID & 3) == 0 && length(Particles.SpriteFacing) > 1.2'},
    'NS_Dragon_RushFlame': {'cone': 14.0, 'size': [(0.0, 0.12), (0.2, 0.3), (0.6, 0.7)],
                            'flight': {'speed': (900.0, 1700.0), 'drag': (3.5, 5.5), 'life': 1.0}},
}
# The smoke and the haze show only outside the mouth.
SMOKE_ALPHA = [(0.0, 0.0), (0.08, 0.0), (0.3, 1.0), (1.0, 0.0)]
HAZE_SIZE = [(0.0, 0.0), (0.05, 0.0), (0.8, 1.0)]
# SOOT is the emitter. SOOT_COLOR keys are (share of the mark's life, value). A mark fades out over most of its life.
SOOT = 'Ground_Burn'
SOOT_MATERIAL = '/Game/_BossFight/Dragon/Materials/M_Dragon_FlameSoot'
SOOT_MASK = '/Game/Fab/NiagaraExamples/Textures/Decals/ExplosionDecalMasks'
SOOT_COLOR = {'RedCurve': [(0.0, 0.03), (1.0, 0.03)], 'GreenCurve': [(0.0, 0.026), (1.0, 0.026)], 'BlueCurve': [(0.0, 0.023), (1.0, 0.023)],
              'AlphaCurve': [(0.0, 0.0), (0.05, 0.85), (0.35, 0.75), (1.0, 0.0)]}
# The collision event writes the normal of what the fire hit into SpriteFacing (see SOOT_EVENTS). Every second hit leaves a mark
# (SOOT_SHARE, or 'soot' of the shape): more of them cost GPU time and only pile up. The decal box is thin, 8 cm up and down,
# because it colours every surface inside it, feet too.
SOOT_SHARE = '(Particles.UniqueID & 1) == 0'
SOOT_SIZE = ('normalize(Particles.SpriteFacing).z > 0.9 && %s ? '
             'float3(16, Particles.Initial.SpriteSize.x, Particles.Initial.SpriteSize.x) : float3(0, 0, 0)')
# (emitter, module, input, HLSL). The collision event sends the middle of the flame sprite, which floats up to 40 cm above the floor. The
# soot needs the point the flame touched. Ground_fire, Ground_Ember and Ground_Haze are born where Ground_Burn is, and from the floor they
# would come out flat, so the soot hands them the old height again. That height travels in the length of the normal: 1 + metres.
# In the Fab flame Ground_Burn sinks under GravityForce, 20 cm/s2.
# The Collision module traces twice a frame and hands over the point of the second trace, even when only the first one hit. It then puts the
# plane 1e16 cm below, and the point comes out about 1e23 cm away. From there the soot sends NaN to Ground_fire, which traces with it: an
# ensure, and a stall of 8 s the first time (spec Q-096). About a fifth of the hits are like that. They send no event.
SOOT_EVENTS = (
    ('Main_Flame', 'GenerateCollisionEvent', 'Event Generation Enabled', 'Transient.CollisionDistanceToCollision < 1e15'),
    ('Main_Flame', 'GenerateCollisionEvent', 'Vector to Send as Vector 1 (Position)', 'Transient.CollisionWorldPosition'),
    ('Main_Flame', 'GenerateCollisionEvent', 'Vector to Send as Vector 3 (Collision Normal)',
     'Transient.CollisionNormal * (1 + 0.01 * max(dot(Particles.Position - Transient.CollisionWorldPosition, Transient.CollisionNormal), 0))'),
    (SOOT, 'GenerateLocationEvent', 'Vector to Send as Vector 1 (Position)',
     'Particles.Position + normalize(Particles.SpriteFacing) * max(100 * (length(Particles.SpriteFacing) - 1) - 10 * Particles.Age * Particles.Age, 0)'),
)


def _plain(o):
    return json.loads(json.dumps(o, default=lambda x: dict(x)))


def _keys(points):
    return [{'interpMode': 'RCIM_Linear', 'tangentMode': 'RCTM_Auto', 'tangentWeightMode': 'RCTWM_WeightedNone', 'time': t, 'value': v,
             'arriveTangent': 0, 'arriveTangentWeight': 0, 'leaveTangent': 0, 'leaveTangentWeight': 0} for t, v in points]


def _number(kind, value):
    return {'struct': {'refPath': '/Script/Niagara.' + kind}, 'value': {'value': value}}


def _system(name):
    path = SOURCE if name == SOURCE else '%s/%s' % (SYSTEM_DIR, name)
    return {'refPath': '%s.%s' % (path, path.split('/')[-1])}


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


async def _scale(call_tool, name, emitter, script, module, stack, factor):
    """Writes the Fab flame's number times factor."""
    data = _plain(await call_tool(T + 'GetStackInputData', stackInputRef=_ref(SOURCE, emitter, script, module, *stack)))
    data['value']['value'] *= factor
    await _set(call_tool, _ref(name, emitter, script, module, *stack), data)


async def _flight(call_tool, name, flight):
    spawn, update = 'ParticleSpawnScript', 'ParticleUpdateScript'
    for emitter in COLLISION:
        for i, end in enumerate(('Minimum', 'Maximum')):
            await _set(call_tool, _ref(name, emitter, spawn, 'AddVelocity', 'Velocity Speed', end, 'A'), _number('NiagaraFloat', flight['speed'][i]))
            await _set(call_tool, _ref(name, emitter, update, 'Drag', 'Drag', end), _number('NiagaraFloat', flight['drag'][i]))
        for end in ('Lifetime Min', 'Lifetime Max'):
            await _scale(call_tool, name, emitter, spawn, 'InitializeParticle', (end, 'A'), flight['life'])


async def _enable(call_tool, name, emitter, script, module, on):
    await call_tool(T + 'SetModuleEnabled', moduleRef={'system': _system(name), 'emitterName': emitter, 'scriptName': script, 'moduleName': module}, bEnabled=on)
    await asyncio.sleep(0.7)  # the compile starts a few ticks later
    await _compiled(call_tool, name)


def _soot_material():
    """The decal renderer hands the particle's colour and alpha over as DecalColor. The decals in NiagaraExamples do not read it:
    they stay black at full strength and vanish in one frame. The mask is the first of the texture's 2x2 marks."""
    mel = unreal.MaterialEditingLibrary
    folder, name = SOOT_MATERIAL.rsplit('/', 1)
    material = unreal.load_asset(SOOT_MATERIAL) if unreal.EditorAssetLibrary.does_asset_exist(SOOT_MATERIAL) else \
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(material)
    material.set_editor_property('material_domain', unreal.MaterialDomain.MD_DEFERRED_DECAL)
    material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)

    def node(cls, x, y, **values):
        made = mel.create_material_expression(material, cls, x, y)
        for key, value in values.items():
            made.set_editor_property(key, value)
        return made
    color = node(unreal.MaterialExpressionDecalColor, -600, 0)
    uv = node(unreal.MaterialExpressionTextureCoordinate, -900, 250, u_tiling=0.5, v_tiling=0.5)
    mask = node(unreal.MaterialExpressionTextureSample, -600, 250, texture=unreal.load_asset(SOOT_MASK),
                sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    opacity = node(unreal.MaterialExpressionMultiply, -250, 200)
    rough = node(unreal.MaterialExpressionConstant, -250, 400, r=0.95)
    links = [mel.connect_material_expressions(uv, '', mask, 'UVs'), mel.connect_material_expressions(mask, 'R', opacity, 'A'),
             mel.connect_material_expressions(color, 'A', opacity, 'B'),
             mel.connect_material_property(color, 'RGB', unreal.MaterialProperty.MP_BASE_COLOR),
             mel.connect_material_property(opacity, '', unreal.MaterialProperty.MP_OPACITY),
             mel.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)]
    if not all(links):
        raise RuntimeError('%s: a pin does not connect %s' % (name, links))
    mel.recompile_material(material)
    unreal.EditorAssetLibrary.save_loaded_asset(material)


async def _soot(call_tool, name):
    update, emitter = 'ParticleUpdateScript', {'system': _system(name), 'emitterName': SOOT}
    vector = {'refPath': '/Script/CoreUObject.Vector3f'}

    async def size_module():
        stack = _plain(await call_tool(T + 'GetScriptStackInputValues', scriptRef=dict(emitter, scriptName=update)))
        return next((m['moduleName'] for m in stack if any(i['name'] == 'Particles.DecalSize' for i in m['inputs'])), None)
    _soot_material()
    material = {'propertyValues': json.dumps({'Material': {'refPath': '%s.%s' % (SOOT_MATERIAL, SOOT_MATERIAL.rsplit('/', 1)[1])}})}
    if not await size_module():
        added = _plain(await call_tool(T + 'AddRenderer', newRendererLocation=emitter, rendererClass={'refPath': '/Script/Niagara.NiagaraDecalRendererProperties'}))
        await call_tool(T + 'SetRendererData', rendererRef=dict(emitter, rendererIndex=added.get('returnValue', added)['rendererIndex']), rendererData=material)
        await call_tool(T + 'RemoveRenderer', rendererRef=dict(emitter, rendererIndex=0))
        await call_tool(T + 'AddSetParametersModule', moduleLocationRef=dict(emitter, scriptName=update), parameters=[
            {'variable': {'name': 'Particles.DecalSize', 'type': {'classStructOrEnum': vector, 'bIsStatic': False}},
             'defaultValue': {'struct': vector, 'value': {'x': 0, 'y': 0, 'z': 0}}}])
    await call_tool(T + 'SetRendererData', rendererRef=dict(emitter, rendererIndex=0), rendererData=material)
    # ScaleColor would scale a colour that Color, later in the stack, writes over.
    for module in ('GravityForce', 'Collision', 'ScaleColor'):
        await _enable(call_tool, name, SOOT, update, module, False)
    for curve, keys in SOOT_COLOR.items():
        await _curve(call_tool, _ref(name, SOOT, update, 'Color', 'Color', 'ColorCurve'), curve, keys)
    module = await size_module()
    await _set(call_tool, _ref(name, SOOT, update, module, 'Particles.DecalSize'),
               {'struct': {'refPath': '/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression'}, 'value': {'hlslExpression': SOOT_SIZE % SHAPES[name].get('soot', SOOT_SHARE)}})
    for owner, event, value, expression in SOOT_EVENTS:
        await _set(call_tool, _ref(name, owner, update, event, value),
                   {'struct': {'refPath': '/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression'}, 'value': {'hlslExpression': expression}})
    # Writing an expression does not make its script compile again. Turning the module off and on does.
    for owner, changed in ((SOOT, module), ('Main_Flame', 'GenerateCollisionEvent'), (SOOT, 'GenerateLocationEvent')):
        for on in (False, True):
            await _enable(call_tool, name, owner, update, changed, on)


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
    if 'flight' in shape:
        await _flight(call_tool, name, shape['flight'])
    await _set(call_tool, _ref(name, 'Smoke', spawn, 'AddVelocity', 'Cone Angle'), cone)
    await _set(call_tool, _ref(name, 'Heat_Haze', spawn, 'AddVelocity', 'Cone Angle'), cone)
    await _curve(call_tool, _ref(name, 'Smoke', update, 'Color', 'Color', 'ColorCurve'), 'AlphaCurve', SMOKE_ALPHA)
    await _curve(call_tool, _ref(name, 'Heat_Haze', update, 'ScaleSpriteSize', 'Uniform Curve Sprite Scale'), 'Curve', HAZE_SIZE)
    await _soot(call_tool, name)
    await _compiled(call_tool, name)
    unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
    return path
