# Builds the dust of the forepaws' landing after RearingFireballs (Q-034) in Content/_BossFight/Dragon: the system
# FX/NS_Dragon_LandingDust and the cue Cues/GC_Dragon_RearingFireballsLanding. The dust fills the ground that the landing hits, so its size comes
# from the LAND_WAVE_* values of build_dragon_patterns.py. That script puts the cue on the montage.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); await g['build'](call_tool)
# A rerun fills the same assets again. The materials and the Niagara helpers are those of the roar's dust (build_dragon_roar_fx.py).
# The cue also throws the stone debris of build_dragon_debris_fx.py with the sound of build_dragon_debris_sounds.py (run those scripts first), plays the
# sound of the claw slam (HitSounds/build_hit_sounds.py) and shakes the camera with the shake of build_dragon_impact_shake.py.
import importlib
import sys

import unreal

HERE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon'
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import build_dragon_patterns as patterns
import build_dragon_roar_fx as roar

importlib.reload(patterns)
importlib.reload(roar)

SYSTEM, CUE = 'NS_Dragon_LandingDust', 'GC_Dragon_RearingFireballsLanding'
# The player is hit when the edge of the body, not its middle, is in the shape. The test BossFight.Dragon.FireballLanding.DustFillsHitArea
# compares the system's values with the attack's shape.
PLAYER_RADIUS = 34.0

# --- Values. A particle starts at StartFraction of its way from the middle of the shape and glides to its place, which lies between
# RimFrom and 1 of the way to the edge. Drag sets how soon it is there: 90 % of the way in 2.3 / Drag seconds.
LAYERS = {
    'Rim': {'Count': 340, 'RimFrom': 0.93, 'StartFraction': 0.6, 'Inset': 30.0, 'Drag': 22.0, 'Lift': 90.0, 'Size': 130.0, 'Grow': 1.5, 'Life': 1.0, 'Opacity': 0.75},
    'Streak': {'Count': 280, 'RimFrom': 0.7, 'StartFraction': 0.4, 'Inset': 60.0, 'Drag': 20.0, 'Lift': 0.0, 'Size': 150.0, 'Grow': 1.6, 'Life': 0.9, 'Opacity': 0.6},
}
FLAT_LAYERS = ('Streak',)
# From the dragon's root, which is 5.6 m behind the middle of the landing (Q-054).
SHAKE_RADII = (1500.0, 3500.0)


async def _layer(s, layer, values, tint=(1.0, 1.0, 1.0), dust=roar.MATERIALS + '/M_Dragon_RoarDust'):
    # tint multiplies the color of the dust's texture. dust is the path of the puffs' material; that of a flat layer has the same path + 'Streak'.
    def user(name):
        return 'User.' + layer + name

    flat = layer in FLAT_LAYERS
    angle = '(%s * 6.2831853)' % roar._random(1)
    # Root has no turn from the actor's mesh: +Y is forward, X is to the side.
    ahead, side = 'Engine.Owner.SystemYAxis', 'Engine.Owner.SystemXAxis'
    out = '(%s * cos(%s) + %s * sin(%s))' % (side, angle, ahead, angle)
    # The way to the edge of a capsule seen from above: to a point of its middle line, then out by the radius.
    edge = '(%s * (User.HalfLength * clamp(3.0 * cos(%s), -1.0, 1.0)) + %s * (User.Radius - %s))' % (side, angle, out, user('Inset'))
    place = '(%s * sqrt(lerp(%s * %s, 1.0, %s)))' % (edge, user('RimFrom'), user('RimFrom'), roar._random(2))
    lift = '0.0' if flat else '%s * (0.3 + %s)' % (user('Lift'), roar._random(5))
    height = '3.0' if flat else roar._random(3) + ' * 30.0'
    width = '%s * (0.7 + 0.6 * %s)' % (user('Size'), roar._random(8))

    await s.add(layer, 'Minimal')
    await s.add_module(layer, 'EmitterUpdateScript', '/Niagara/Modules/Emitter/SpawnBurst_Instantaneous')
    await s.add_module(layer, 'ParticleUpdateScript', '/Niagara/Modules/Update/Forces/Drag')
    await s.add_module(layer, 'ParticleUpdateScript', '/Niagara/Modules/Solvers/SolveForcesAndVelocity')
    await s.set(layer, 'EmitterUpdateScript', 'SpawnBurst_Instantaneous', {'Spawn Count': roar._number(values['Count'], '/Script/Niagara.NiagaraInt32')})
    await s.set(layer, 'EmitterUpdateScript', 'EmitterState', {'Life Cycle Mode': roar.SELF, 'Loop Behavior': roar.ONCE, 'Loop Duration': roar._number(1.4 * values['Life'] + 0.2)})
    await s.set(layer, 'ParticleUpdateScript', 'Drag', {'Drag': roar._hlsl(user('Drag'))})
    await s.set(layer, 'ParticleSpawnScript', 'InitializeParticle', {
        'UsePositionOffset': roar._number(1, '/Script/Niagara.NiagaraBool'),
        'Position Offset': roar._hlsl('%s * User.Ahead + %s * %s + float3(0, 0, %s)' % (ahead, place, user('StartFraction'), height))})
    spawn = [('Particles.Velocity', roar.VECTOR3, '%s * ((1.0 - %s) * %s) + float3(0, 0, %s)' % (place, user('StartFraction'), user('Drag'), lift)),
             ('Particles.Lifetime', roar.FLOAT, '%s * (0.7 + 0.6 * %s)' % (user('Life'), roar._random(6))),
             ('Particles.Color', roar.COLOR, 'float4(%s, %s, %s, 0.0)' % tint), ('Particles.SubImageIndex', roar.FLOAT, '0.0')]
    if flat:
        spawn += [('Particles.SpriteSize', roar.VECTOR2, 'float2(%s, 2.0 * %s)' % (width, width)), ('Particles.SpriteAlignment', roar.VECTOR3, out),
                  ('Particles.SpriteFacing', roar.VECTOR3, 'float3(0.0, 0.0, 1.0)')]
    else:
        spawn += [('Particles.SpriteSize', roar.VECTOR2, 'float2(2.0 * %s, %s)' % (width, width)), ('Particles.SpriteRotation', roar.FLOAT, '(%s - 0.5) * 20.0' % roar._random(7))]
    await s.write(layer, 'ParticleSpawnScript', spawn)

    age = 'Particles.NormalizedAge'
    grow = '(1.0 + (%s - 1.0) * Engine.DeltaTime / max(Particles.Lifetime, 0.01))' % user('Grow')
    fade = '%s * %s * (1.0 - %s)' % (user('Opacity'), roar._smooth(0.0, 0.05, age), roar._smooth(0.4, 1.0, age))
    await s.write(layer, 'ParticleUpdateScript', [('Particles.Color', roar.COLOR, 'float4(%s, %s, %s, %s)' % (*tint, fade)), ('Particles.SubImageIndex', roar.FLOAT, age + ' * 63.0'),
                                                  ('Particles.SpriteSize', roar.VECTOR2, 'Particles.SpriteSize * ' + grow)])
    material = dust + ('Streak' if flat else '')
    look = {'Alignment': 'CustomAlignment', 'FacingMode': 'CustomFacingVector', 'PivotInUVSpace': {'x': 0.5, 'y': 0.5}} if flat else \
        {'Alignment': 'Unaligned', 'FacingMode': 'FaceCamera', 'PivotInUVSpace': {'x': 0.5, 'y': 0.92}}
    await s.render(layer, {'Material': {'refPath': '%s.%s' % (material, material.split('/')[-1])}, 'SubImageSize': {'x': 8.0, 'y': 8.0}, 'bSubImageBlend': True,
                           'SortMode': 'ViewDistance', **look}, ('ColorBinding', 'SubImageIndexBinding', 'SpriteSizeBinding', 'VelocityBinding'))


async def dust_system(call_tool):
    s = roar._System(call_tool, SYSTEM)
    user = {'Ahead': patterns.LAND_WAVE_AHEAD, 'HalfLength': patterns.LAND_WAVE_HALF_LENGTH, 'Radius': patterns.LAND_WAVE_RADIUS + PLAYER_RADIUS}
    for layer, values in LAYERS.items():
        user.update({layer + key: value for key, value in values.items() if key != 'Count'})
    await s.reset(user)
    for layer, values in LAYERS.items():
        await _layer(s, layer, values)
    return await s.finish(user['Radius'])


# The debris of a claw slam without its column of dust (user, 2026-12-30), smaller and shared by the two forepaws. Side and Ahead: where the claws stand from the root at the landing, in cm to the
# dragon's left and ahead of it (measured in AS_Dragon_RearingFireballs_End at 2.35 s, 40 cm in front of the MetaCarpals bones).
DEBRIS = roar.FX + '/Debris/NS_Dragon_DebrisMedium'
DEBRIS_VALUES = {'Size': 0.75, 'Side0': 515.0, 'Ahead0': 345.0, 'Side1': -400.0, 'Ahead1': 860.0, 'Dust': 0.0}


def cue():
    # Attached to Root, so that the dust turns with the dragon's facing.
    path = roar.CUES + '/' + CUE
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        blueprint = unreal.EditorAssetLibrary.load_asset(path)
    else:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', unreal.BFGameplayCueNotify_Looping)
        blueprint = roar.AT.create_asset(CUE, roar.CUES, unreal.Blueprint, factory)
    notify = unreal.get_default_object(blueprint.generated_class())
    notify.set_editor_property('gameplay_cue_tag', patterns.tag_of(patterns.LAND_WAVE_CUE))
    # The debris is one of the looping effects because only those get numbers from the cue. It lives on after the cue.
    patterns.looping(notify, ','.join(patterns.particle(path, 'Root', True) for path in (roar.FX + '/' + SYSTEM, DEBRIS)), DEBRIS_VALUES, rotation=unreal.Rotator(0, 0, 0))
    # The sound is the claw slam's, from the forepaw that comes down last. That of the stones stays where the dragon landed, as they do.
    landing = unreal.GameplayCueNotify_BurstEffects()
    landing.import_text('(BurstSounds=(%s,%s),%s)' % (patterns.sound('Slam/SW_Dragon_ClawSlam', 'MetaCarpals_r'), patterns.sound('Debris/MS_Dragon_DebrisLanding'), patterns.impact_shake(1.0, SHAKE_RADII)))
    notify.set_editor_property('application_effects', landing)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    return unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)


async def build(call_tool):
    return {'dust': await dust_system(call_tool), 'cue': cue()}
