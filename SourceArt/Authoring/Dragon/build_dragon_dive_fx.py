# Builds the dust and the camera shake of DiveSlam's impact (Q-043) in Content/_BossFight/Dragon: the system FX/NS_Dragon_DiveSlamDust,
# the shake Cues/CS_Dragon_DiveSlam and the cue Cues/GC_Dragon_DiveSlam. build_dragon_patterns.py puts the cue on the montage from the
# impact until the slide ends.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); await g['build'](call_tool)
# The cue also plays the sound of the impact (build_dragon_sounds.py) and throws the stone debris of build_dragon_debris_fx.py with the sound of
# build_dragon_debris_sounds.py: run those scripts first.
# A rerun fills the same assets again. The ring of the impact is the landing's (build_dragon_landing_fx.py). The materials are copies of the
# roar's dust that go thin in front of the camera (Q-135): FX/M_Dragon_DiveSlamDust and FX/M_Dragon_DiveSlamDustStreak.
import importlib
import sys

import unreal

HERE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon'
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import build_dragon_intro as intro
import build_dragon_landing_fx as landing

importlib.reload(landing)
importlib.reload(intro)
patterns, roar = landing.patterns, landing.roar

SYSTEM, SHAKE, CUE = 'NS_Dragon_DiveSlamDust', 'CS_Dragon_DiveSlam', 'GC_Dragon_DiveSlam'
DUST = roar.FX + '/M_Dragon_DiveSlamDust'
# A player who stands still is hit from 8.5 m on the dragon's left to 6.75 m on its right of the line of the dive, measured in PIE every
# 25 cm (2026-12-24): the pose is not the same on both sides. The dust of the slide covers the same ground.
HIT_LEFT, HIT_RIGHT = 850.0, 675.0

# --- Values. Rim and Streak burst once around the root and fill the ground that the shockwave hits (DIVE_WAVE_RADIUS). Slide leaves dust on the
# ground that the body crosses, for as long as the cue is on: between two distances ahead of the root, over the body's width.
LAYERS = {
    'Rim': {'Count': 420, 'RimFrom': 0.8, 'StartFraction': 0.75, 'Inset': 60.0, 'Drag': 20.0, 'Lift': 260.0, 'Size': 260.0, 'Grow': 1.25, 'Life': 1.4, 'Opacity': 0.8},
    'Streak': {'Count': 320, 'RimFrom': 0.6, 'StartFraction': 0.6, 'Inset': 90.0, 'Drag': 20.0, 'Lift': 0.0, 'Size': 240.0, 'Grow': 1.25, 'Life': 1.1, 'Opacity': 0.6},
}
SLIDE = {'HalfWidth': (HIT_LEFT + HIT_RIGHT) / 2.0, 'Side': (HIT_LEFT - HIT_RIGHT) / 2.0, 'Rate': 600.0, 'From': 100.0, 'To': 900.0, 'StartFraction': 0.75, 'Inset': 120.0, 'Drag': 6.0, 'Lift': 160.0, 'Size': 170.0, 'Grow': 1.5, 'Life': 1.0, 'Opacity': 0.5}
# The debris leaves the floor around the chest and the forepaws, which strike this far ahead of the root.
DEBRIS, DEBRIS_AHEAD = roar.FX + '/Debris/NS_Dragon_DebrisLarge', 850.0
# The player's camera stands inside the ring. Dust closer to it than From cm is gone, and dust more than From + Length away is whole.
CAMERA_FADE = {'CameraFadeFrom': 300.0, 'CameraFadeLength': 700.0}
# The dive's shake is stronger than the intro roar's for a player next to the impact and fades out with the distance to the dragon's root.
SHAKE_VALUES = {'duration': 0.9, 'blend_in_time': 0.02, 'blend_out_time': 0.8, 'pitch': (1.6, 11.0), 'yaw': (0.8, 9.0), 'roll': (0.7, 7.0), 'z': (18.0, 12.0)}
SHAKE_RADII = (2000.0, 6000.0)


def _random(index):
    # Niagara's frac keeps the sign on the CPU, so roar._random also gives numbers below 0.
    return 'abs(%s)' % roar._random(index)


async def _slide(s):
    def user(name):
        return 'User.Slide' + name

    # Root has no turn from the actor's mesh: +Y is forward, X is to the side.
    ahead, side = 'Engine.Owner.SystemYAxis', 'Engine.Owner.SystemXAxis'
    across = '(%s * ((2.0 * %s - 1.0) * (%s - %s)))' % (side, _random(1), user('HalfWidth'), user('Inset'))
    # Root's X axis is the dragon's left.
    place = '%s * %s + %s * lerp(%s, %s, %s) + %s * %s + float3(0, 0, %s * 40.0)' % (side, user('Side'), ahead, user('From'), user('To'), _random(2), across, user('StartFraction'), _random(3))
    width = '%s * (0.7 + 0.6 * %s)' % (user('Size'), _random(8))
    await s.add('Slide', 'Minimal')
    await s.add_module('Slide', 'EmitterUpdateScript', '/Niagara/Modules/Emitter/SpawnRate')
    await s.add_module('Slide', 'ParticleUpdateScript', '/Niagara/Modules/Update/Forces/Drag')
    await s.add_module('Slide', 'ParticleUpdateScript', '/Niagara/Modules/Solvers/SolveForcesAndVelocity')
    await s.set('Slide', 'EmitterUpdateScript', 'SpawnRate', {'SpawnRate': roar._hlsl(user('Rate'))})
    # The cue's end stops the emitter; the time here only keeps it on for longer than the slide.
    await s.set('Slide', 'EmitterUpdateScript', 'EmitterState', {'Life Cycle Mode': roar.SELF, 'Loop Behavior': roar.ONCE, 'Loop Duration': roar._number(3.0)})
    await s.set('Slide', 'ParticleUpdateScript', 'Drag', {'Drag': roar._hlsl(user('Drag'))})
    await s.set('Slide', 'ParticleSpawnScript', 'InitializeParticle', {'UsePositionOffset': roar._number(1, '/Script/Niagara.NiagaraBool'), 'Position Offset': roar._hlsl(place)})
    await s.write('Slide', 'ParticleSpawnScript', [
        ('Particles.Velocity', roar.VECTOR3, '%s * ((1.0 - %s) * %s) + float3(0, 0, %s * (0.3 + %s))' % (across, user('StartFraction'), user('Drag'), user('Lift'), _random(5))),
        ('Particles.Lifetime', roar.FLOAT, '%s * (0.7 + 0.6 * %s)' % (user('Life'), _random(6))),
        ('Particles.Color', roar.COLOR, 'float4(1.0, 1.0, 1.0, 0.0)'), ('Particles.SubImageIndex', roar.FLOAT, '0.0'),
        ('Particles.SpriteSize', roar.VECTOR2, 'float2(2.0 * %s, %s)' % (width, width)), ('Particles.SpriteRotation', roar.FLOAT, '(%s - 0.5) * 20.0' % _random(7))])
    age = 'Particles.NormalizedAge'
    grow = '(1.0 + (%s - 1.0) * Engine.DeltaTime / max(Particles.Lifetime, 0.01))' % user('Grow')
    fade = '%s * %s * (1.0 - %s)' % (user('Opacity'), roar._smooth(0.0, 0.08, age), roar._smooth(0.4, 1.0, age))
    await s.write('Slide', 'ParticleUpdateScript', [('Particles.Color', roar.COLOR, 'float4(1.0, 1.0, 1.0, %s)' % fade), ('Particles.SubImageIndex', roar.FLOAT, age + ' * 63.0'),
                                                    ('Particles.SpriteSize', roar.VECTOR2, 'Particles.SpriteSize * ' + grow)])
    await s.render('Slide', {'Material': {'refPath': '%s.%s' % (DUST, DUST.split('/')[-1])}, 'SubImageSize': {'x': 8.0, 'y': 8.0}, 'bSubImageBlend': True,
                             'SortMode': 'ViewDistance', 'Alignment': 'Unaligned', 'FacingMode': 'FaceCamera', 'PivotInUVSpace': {'x': 0.5, 'y': 0.92}},
                   ('ColorBinding', 'SubImageIndexBinding', 'SpriteSizeBinding', 'VelocityBinding'))


def dust_materials():
    return [roar._dust_material(DUST.split('/')[-1] + end, 'T_Dragon_RoarDust' + end, {**values, **CAMERA_FADE}, roar.FX).get_name()
            for end, values in (('', roar.DUST_MATERIAL), ('Streak', roar.STREAK_MATERIAL))]


async def dust_system(call_tool):
    s = roar._System(call_tool, SYSTEM)
    user = {'Ahead': 0.0, 'HalfLength': 0.0, 'Radius': patterns.DIVE_WAVE_RADIUS + landing.PLAYER_RADIUS}
    for layer, values in LAYERS.items():
        user.update({layer + key: value for key, value in values.items() if key != 'Count'})
    user.update({'Slide' + key: value for key, value in SLIDE.items()})
    await s.reset(user)
    for layer, values in LAYERS.items():
        await landing._layer(s, layer, values, dust=DUST)
    await _slide(s)
    return await s.finish(user['Radius'])


def cue():
    # Attached to Root, so that the dust follows the slide. Rim and Streak burst where Root was at the impact.
    def fill(notify):
        # The debris is one of the looping effects because only those get numbers from the cue. It lives on after the cue.
        patterns.looping(notify, ','.join(patterns.particle(path, 'Root', True) for path in (roar.FX + '/' + SYSTEM, DEBRIS)), {'Ahead0': DEBRIS_AHEAD, 'Ahead1': DEBRIS_AHEAD}, rotation=unreal.Rotator(0, 0, 0))
        notify.set_editor_property('start_ahead_parameter', 'Ahead')
        impact = unreal.GameplayCueNotify_BurstEffects()
        # The sound of the stones stays where the dragon struck, as they do.
        impact.import_text('(BurstSounds=(%s,%s),BurstCameraShake=(CameraShake="%s.%s_C",ShakeScale=1.0,bPlayInWorld=True,WorldInnerRadius=%f,WorldOuterRadius=%f,WorldFalloffExponent=1.0))' % (
            patterns.sound('Slam/MS_Dragon_DiveSlam', 'Root'), patterns.sound('Debris/MS_Dragon_DebrisDive'), patterns.CUES + '/' + SHAKE, SHAKE, *SHAKE_RADII))
        notify.set_editor_property('application_effects', impact)

    blueprint = patterns.cue_notify(CUE, unreal.BFGameplayCueNotify_Looping, patterns.DIVE_CUE, fill)
    return unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)


async def build(call_tool):
    return {'materials': dust_materials(), 'dust': await dust_system(call_tool), 'shake': intro.build_shake(patterns.CUES, SHAKE, SHAKE_VALUES), 'cue': cue()}
