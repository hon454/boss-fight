# Builds the burning ball of RearingFireballs and the burst of fire at the mouth as it leaves (spec Q-079). The ball must read as fire in
# flight: yellow, orange and red layers, white nowhere but the middle, flames and sparks flowing back, no smoke. The user chose the ball
# made of the breath's own fire on 2026-12-25, then 1.5 times its first size and the burst that opens all round the mouth.
# Run in the editor with Tools\Editor.ps1 python, which provides call_tool:
#     exec(open(<this file>).read()); await build(call_tool)
#   FX/NS_Dragon_Fireball          the system GC_Dragon_Fireball points at.
#   FX/NS_Dragon_FireballLaunch    the system GC_Dragon_FireballLaunch points at.
# The systems are rebuilt from the engine's emitter templates every run, so this file is their source of truth.
# The flight anchor of GC_Dragon_Fireball turns with the flight, so -X of the system points back along the flight. The burst's +X is the way
# the ball left.
#
# The arena is bright. Fire that only adds light turns white on it, so every flame here also covers what is behind it, and blue stays
# near zero.

import asyncio
import json

FX = '/Game/_BossFight/Dragon/FX'
SCALE = 1.5
BREATH_FIRE = '/Game/_ThirdParty/DragonAndFlameFX/Materials/MI_Instance/MI_Fire_01'
SPARK = '/Niagara/DefaultAssets/DefaultSpriteMaterial'
TEMPLATES = '/Niagara/DefaultAssets/Templates/Emitters/'
MODULES = '/Niagara/Modules/'
T = 'NiagaraToolsets.NiagaraToolset_System.'
FLOAT, VECTOR2, VECTOR3 = '/Script/Niagara.NiagaraFloat', '/Script/CoreUObject.Vector2f', '/Script/CoreUObject.Vector3f'
COLOR = '/Script/CoreUObject.LinearColor'
EMITTER, SPAWN, UPDATE = 'EmitterUpdateScript', 'ParticleSpawnScript', 'ParticleUpdateScript'

# The hit sphere has radius 100 (build_dragon_patterns_phase1.FIRE_RADIUS). The ball is about 200 cm across and its loose flames reach 260 cm.
# The user chose a fire that is larger than the hit (2026-12-25).
# The light renderer reads the particle's color plus ColorAdd, and Particles.LightRadius (unset: LIGHT_RADIUS cm) times RadiusScale.
LIGHT = {'RadiusScale': 9.0, 'ColorAdd': {'x': 7.0, 'y': 2.5, 'z': 0.2}}
LIGHT_RADIUS = 100.0
# Seconds in which the middle of the ball and its light go out once the ball bursts or reaches the end of its range. An execution state of 0
# is Active. ColorAdd does not fade with the particle, so the light goes out by its radius.
GLOW_OUT = 0.06
# What is left of the ball past the end of its range. UBFBossProjectileComponent takes User.FlightFade from 0 to 1 while the ball flies on.
# The flames keep coming meanwhile: without new ones the wake, which stays in the air, looks like a fire that stopped (spec Q-143).
# Squared, because many flames lie on each other: with a plain share the ball stays dense and then goes out at once.
LEFT = 'pow(1 - User.FlightFade, 2)'


def _plain(o):
    return json.loads(json.dumps(o, default=lambda x: dict(x)))


def _path(path):
    return {'refPath': '%s.%s' % (path, path.split('/')[-1])}


def _hlsl(expression):
    return {'struct': {'refPath': '/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression'}, 'value': {'hlslExpression': expression}}


class System:
    """Rebuilds one Niagara system. An existing asset is kept, because the cues point at them, and loses its emitters."""

    def __init__(self, call_tool, folder, name):
        self.call, self.folder, self.name, self.path = call_tool, folder, name, '%s/%s' % (folder, name)
        self.ref = _path(self.path)
        self.expressions = {}

    async def start(self):
        if not unreal.EditorAssetLibrary.does_asset_exist(self.path):
            await self.call(T + 'CreateNiagaraSystem', assetName=self.name, assetPath=self.folder,
                            templateSystem={'refPath': '/Niagara/DefaultAssets/DefaultSystem.DefaultSystem'})
        for e in _plain(await self.call(T + 'GetSystemSummary', system=self.ref))['emitters']:
            await self.call(T + 'RemoveEmitter', emitterRef={'system': self.ref, 'emitterName': e['emitterName']})

    def _emitter(self, emitter):
        return {'system': self.ref, 'emitterName': emitter}

    async def set(self, emitter, script, module, values):
        """values: {input: number, bool, option name, struct dict or _hlsl(...)}"""
        for name, value in values.items():
            ref = dict(self._emitter(emitter), scriptName=script, moduleName=module, inputNameStack=[name])
            if isinstance(value, dict) and 'struct' in value:
                data = value
            else:
                schema = _plain(await self.call(T + 'GetStackInputSchema', stackInputRef=ref))
                kind = {'refPath': schema['type']['classStructOrEnum']['refPath']}
                if schema.get('enumEntries'):
                    entry = [e['name'] for e in schema['enumEntries'] if e['displayName'] == value]
                    if not entry:
                        raise ValueError('%s.%s has no option %s' % (module, name, value))
                    data = {'struct': {'refPath': '/Script/NiagaraEditor.NiagaraExt_StackInputData_Enum'}, 'value': {'enum': kind, 'enumName': entry[0]}}
                elif kind['refPath'].endswith('NiagaraBool'):
                    data = {'struct': kind, 'value': {'value': -1 if value else 0}}
                else:
                    data = {'struct': kind, 'value': value if isinstance(value, dict) else {'value': value}}
            await self.call(T + 'SetStackInputData', stackInputRef=ref, inputData=data)
            if data['struct']['refPath'].endswith('_HlslExpression'):
                self.expressions[emitter, script, module] = dict(self._emitter(emitter), scriptName=script, moduleName=module)

    async def add(self, emitter, template, local=False, disable=()):
        await self.call(T + 'AddEmitter', system=self.ref, templateEmitter=_path(TEMPLATES + template), emitterName=emitter)
        await self.set(emitter, EMITTER, 'EmitterState', {'Life Cycle Mode': 'Self', 'Loop Behavior': 'Infinite'})
        await self.call(T + 'SetEmitterData', emitterRef=self._emitter(emitter), emitterData={'propertyValues': json.dumps({'bLocalSpace': local})})
        for script, module in disable:
            await self.call(T + 'SetModuleEnabled', moduleRef=dict(self._emitter(emitter), scriptName=script, moduleName=module), bEnabled=False)

    async def module(self, emitter, script, module, values):
        await self.call(T + 'AddModule', moduleLocationRef=dict(self._emitter(emitter), scriptName=script), moduleAsset=_path(MODULES + module))
        await self.set(emitter, script, module.split('/')[-1], values)

    async def dynamic(self, emitter, values, script=UPDATE):
        """The material's dynamic parameter 0."""
        inputs = {'Write Parameter Index 0': 'Float'}
        for i, value in enumerate(values):
            inputs['Module.Index0Float%dWrite' % i] = True
            inputs['Index 0 Param %d' % (i + 1)] = value
        await self.module(emitter, script, 'Update/Material/DynamicMaterialParameters', inputs)

    async def grow(self, emitter, expression):
        """Multiplies the size a sprite was born with. expression: HLSL of a float2."""
        await self.module(emitter, UPDATE, 'Update/Size/ScaleSpriteSize', {'Scale Sprite Size Mode': 'Non-Uniform', 'Scale Factor': _hlsl(expression)})

    async def write(self, emitter, script, values):
        """Sets particle attributes. values: {attribute: (type, HLSL expression or data)}"""
        zero = {FLOAT: {'value': 0}, VECTOR2: {'x': 0, 'y': 0}, VECTOR3: {'x': 0, 'y': 0, 'z': 0}, COLOR: {'r': 1, 'g': 1, 'b': 1, 'a': 1}}
        location = dict(self._emitter(emitter), scriptName=script)
        await self.call(T + 'AddSetParametersModule', moduleLocationRef=location, parameters=[
            {'variable': {'name': 'Particles.' + n, 'type': {'classStructOrEnum': {'refPath': kind}, 'bIsStatic': False}},
             'defaultValue': {'struct': {'refPath': kind}, 'value': zero[kind]}} for n, (kind, _) in values.items()])
        module = _plain(await self.call(T + 'GetScriptStackInputValues', scriptRef=location))[-1]['moduleName']
        await self.set(emitter, script, module, {'Particles.' + n: _hlsl(e) if isinstance(e, str) else e for n, (_, e) in values.items()})

    async def renderer(self, emitter, values, index=0):
        await self.call(T + 'SetRendererData', rendererRef=dict(self._emitter(emitter), rendererIndex=index), rendererData={'propertyValues': json.dumps(values)})

    async def add_renderer(self, emitter, kind, *steps):
        """steps: properties, written in turn. Some can be set only after the one that enables them."""
        r = _plain(await self.call(T + 'AddRenderer', newRendererLocation=self._emitter(emitter), rendererClass={'refPath': '/Script/Niagara.Niagara%sRendererProperties' % kind}))
        for values in steps:
            await self.renderer(emitter, values, r.get('returnValue', r)['rendererIndex'])

    async def _compiled(self):
        await asyncio.sleep(0.7)  # the compile of the last edit starts a few ticks later
        for _ in range(240):
            state = _plain(await self.call(T + 'GetSystemCompileState', system=self.ref))
            if not state['bIsCompiling'] and not state['bIsStale']:
                break
            await asyncio.sleep(0.5)
        errors = [e['message'] for s in state['scripts'] for e in s['compileEvents'] if e['severity'] == 'Error']
        if errors or state['bIsCompiling'] or state['bIsStale']:
            raise RuntimeError('%s does not compile: %s' % (self.name, errors[:3]))

    async def fade(self):
        await self.call(T + 'AddUserVariables', system=self.ref, variablesToAdd=[
            {'name': 'User.FlightFade', 'type': {'classStructOrEnum': {'refPath': FLOAT}}, 'defaultValue': {'struct': {'refPath': FLOAT}, 'value': {'value': 0.0}}}])

    async def finish(self):
        # Writing an HLSL expression does not make its script compile again, and the compile state does not show it: the sparks came out
        # white. Turning the module off and on does.
        await self._compiled()
        for ref in self.expressions.values():
            for on in (False, True):
                await self.call(T + 'SetModuleEnabled', moduleRef=ref, bEnabled=on)
                await self._compiled()
        issues = _plain(await self.call(T + 'GetStackIssues', system=self.ref))
        unreal.EditorAssetLibrary.save_asset(self.path, only_if_is_dirty=False)
        return self.path, issues['numErrors'], issues['numWarnings']


STILL = ((SPAWN, 'AddVelocity'), (UPDATE, 'GravityForce'))


async def _single(s, emitter, size):
    """One particle that rides the ball and is born again every loop."""
    await s.add(emitter, 'SingleLoopingParticle', local=True)
    await s.set(emitter, SPAWN, 'InitializeParticle', {'Uniform Sprite Size': size, 'Sprite Rotation Mode': 'Unset'})


async def _many(s, emitter, rate, life, size, radius, local=False, speed=None, cone=0.0, drag=0.0, axis=-1, once=None, velocity=None):
    """A stream of particles born in a sphere. speed: cm/s along axis X, which is -1 (back along the flight) or 1. velocity: HLSL of a
    float3 instead of speed. once: the stream lasts this many seconds and the system then ends; with 0, rate particles are born at once."""
    await s.add(emitter, 'Fountain', local=local, disable=STILL[1:] if speed else STILL)
    if once is not None:
        await s.set(emitter, EMITTER, 'EmitterState', {'Loop Behavior': 'Once', 'Loop Duration': max(once, 0.05)})
    if once == 0.0:
        await s.call(T + 'SetModuleEnabled', moduleRef=dict(s._emitter(emitter), scriptName=EMITTER, moduleName='SpawnRate'), bEnabled=False)
        await s.module(emitter, EMITTER, 'Emitter/SpawnBurst_Instantaneous', {'Spawn Count': rate})
    else:
        await s.set(emitter, EMITTER, 'SpawnRate', {'SpawnRate': rate})
    await s.set(emitter, SPAWN, 'InitializeParticle', {'Lifetime Min': life[0], 'Lifetime Max': life[1], 'Uniform Sprite Size Min': size[0],
                                                       'Uniform Sprite Size Max': size[1], 'Sprite Rotation Mode': 'Random'})
    await s.set(emitter, SPAWN, 'ShapeLocation', {'Sphere Radius': radius})
    if speed:
        await s.set(emitter, SPAWN, 'AddVelocity', {'Cone Axis': {'x': axis, 'y': 0, 'z': 0}, 'Cone Angle': cone,
                                                    'Velocity Speed': _hlsl('lerp(%.1f, %.1f, rand(1.0))' % speed)})
    if velocity:
        await s.write(emitter, SPAWN, {'Velocity': (VECTOR3, velocity)})
    await s.set(emitter, UPDATE, 'Drag', {'Drag': drag})


async def _sparks(s, rate, life, size, radius, speed, left='1', **stream):
    """Glowing bits that leave the fire and stay behind in the air, drifting and dying."""
    await _many(s, 'Sparks', rate, life, size, radius, speed=speed, drag=2.5, **stream)
    # The template's alpha curve times the initial color. Yellow at birth, red at death.
    await s.write('Sparks', UPDATE, {
        'Color': (COLOR, 'float4(lerp(float3(6, 1.5, 0.04), float3(2.5, 0.12, 0.0), Particles.NormalizedAge), saturate((1 - Particles.NormalizedAge) * 3) * %s)' % left)})
    await s.grow('Sparks', 'float2(1.0, 8.0) * (1 - 0.6 * Particles.NormalizedAge)')
    await s.renderer('Sparks', {'Material': _path(SPARK), 'Alignment': 'VelocityAligned', 'FacingMode': 'FaceCamera'})


async def _fire_sprites(s, emitter, alpha, heat, grow, order, wear=0.15):
    """The breath's fire on an emitter of _many. alpha, heat and grow are HLSL of the particle's AGE, 0 to 1. wear: how much of the flame's
    picture is left at the end of its life. The noise eats the rest away."""
    age = 'Particles.NormalizedAge'
    await s.module(emitter, UPDATE, 'Update/SubUV/V2/SubUVAnimation', {'SubUV Animation Mode': 'Random'})
    # The material's parameters: wear (1 whole, 0 gone), offset of its noise, softness.
    await s.dynamic(emitter, (_hlsl('lerp(0.95, %.2f, saturate((%s - 0.2) / 0.8))' % (wear, age)), _hlsl('Particles.MaterialRandom * 2 - 1'), _hlsl('lerp(1.0, 0.5, %s)' % age)))
    await s.write(emitter, UPDATE, {'Color': (COLOR, 'float4(%s, %s)' % (heat.replace('AGE', age), alpha.replace('AGE', age)))})
    await s.grow(emitter, '(%s) * float2(1, 1)' % grow.replace('AGE', age))
    await s.renderer(emitter, {'Material': _path(BREATH_FIRE), 'SubImageSize': {'x': 2, 'y': 2}, 'bCastShadows': False, 'SortOrderHint': order})


HEAT = 'lerp(float3(%s, 0.1, 0), float3(0.8, 0.01, 0), saturate(AGE * 1.6))'


async def _ball(s):
    """The breath's fire balled up, with a wake of the same fire. SCALE scales the lengths. The wake is as long as the ball flies in a
    flame's life, so SCALE scales that too."""
    k = SCALE
    span = lambda *numbers: tuple(n * k for n in numbers)
    await s.fade()
    await _many(s, 'Tail', 110.0, span(0.18, 0.4), span(130.0, 210.0), 45.0 * k, speed=(-600.0, 200.0), cone=20.0, drag=1.0)
    await _fire_sprites(s, 'Tail', 'saturate(AGE * 12) * saturate((1 - AGE) * 2) * ' + LEFT, HEAT % 14, '1.1 - 0.5 * AGE', 0)
    await _many(s, 'Ball', 130.0, (0.16, 0.3), span(120.0, 170.0), 58.0 * k, local=True, speed=span(50.0, 250.0), cone=50.0, drag=1.0)
    await _fire_sprites(s, 'Ball', 'saturate(AGE * 8) * saturate((1 - AGE) * 3) * ' + LEFT, HEAT % 6, '0.7 + 0.5 * AGE', 2)
    # A hot middle behind the flames. It closes the holes between them. It comes up with them, or the ball starts as a bare disc.
    await _single(s, 'Glow', 110.0 * k)
    # Its particle lives for 1 s, so it outlasts the ball by up to that long. It fades from when the cue stops the system (spec Q-132).
    await s.write('Glow', SPAWN, {'Out': (FLOAT, '0.0')})
    await s.write('Glow', UPDATE, {'Out': (FLOAT, 'saturate(Particles.Out + (Engine.Owner.ExecutionState == 0 ? 0.0 : Engine.DeltaTime / %.3f))' % GLOW_OUT)})
    await s.write('Glow', UPDATE, {'Color': (COLOR, 'float4(1.8, 0.24, 0.006, 0.9) * saturate(Engine.System.Age * 10) * (1 - Particles.Out) * ' + LEFT),
                                   'LightRadius': (FLOAT, '%.1f * (1 - Particles.Out) * %s' % (LIGHT_RADIUS, LEFT))})
    await s.renderer('Glow', {'Material': _path(SPARK), 'SortOrderHint': 1})
    await s.add_renderer('Glow', 'Light', LIGHT)
    await _sparks(s, 150.0, span(0.25, 0.7), span(3.0, 7.0), 70.0 * k, (-1500.0, 300.0), left=LEFT, cone=35.0)


# A direction round the mouth, across the flight. Particles.MaterialRandom is not set yet when a particle gets its velocity.
AROUND = 'float3(lerp(0.0, 0.9, rand(1.0)), cos(Particles.UniqueID * 2.39996), sin(Particles.UniqueID * 2.39996))'


async def _launch(s):
    """Flames and sparks that burst out all round the mouth. The ball flies at the player and hides the mouth behind it, so the burst has to
    spread past the ball to be seen at all: a larger ball needs a larger and faster burst."""
    # Hot flames and a light fill the mouth at once and fade. Small flames keep licking out of it for 0.3 s.
    await _many(s, 'Flash', 7, (0.126, 0.18), (250.0, 360.0), 43.0, local=True, once=0.0)
    await _fire_sprites(s, 'Flash', 'saturate((1 - AGE) * 2)', HEAT % 24, '0.8 + 0.5 * AGE', 3)
    await s.add_renderer('Flash', 'Light', dict(LIGHT, bAlphaScalesBrightness=True))
    await _many(s, 'Linger', 75.0, (0.16, 0.32), (96.0, 168.0), 42.0, local=True, speed=(120.0, 540.0), cone=35.0, drag=2.0, axis=1, once=0.3)
    await _fire_sprites(s, 'Linger', 'saturate(AGE * 10) * saturate((1 - AGE) * 2)', HEAT % 8, '0.7 + 0.5 * AGE', 0)
    await _many(s, 'Bloom', 60, (0.25, 0.55), (156.0, 288.0), 48.0, local=True, once=0.0, drag=5.0,
                velocity='(%s) * lerp(600.0, 2880.0, rand(1.0))' % AROUND)
    await _fire_sprites(s, 'Bloom', 'saturate(AGE * 14) * saturate((1 - AGE) * 2)', HEAT % 12, '0.6 + 0.6 * AGE', 1)
    await _sparks(s, 90, (0.35, 0.9), (5.0, 11.0), 36.0, (720.0, 3360.0), cone=85.0, axis=1, once=0.0)


async def _make(call_tool, name, maker):
    s = System(call_tool, FX, name)
    await s.start()
    await maker(s)
    return await s.finish()


async def build(call_tool):
    return [await _make(call_tool, 'NS_Dragon_Fireball', _ball), await _make(call_tool, 'NS_Dragon_FireballLaunch', _launch)]
