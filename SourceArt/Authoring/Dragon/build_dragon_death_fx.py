# Builds the dust that the dying dragon presses out from under itself as it falls (Q-183): the system FX/NS_Dragon_DeathFallDust in
# Content/_BossFight/Dragon. The cue GC_Dragon_DeathFall holds it with the sound of the fall, so the two cannot drift apart
# (build_dragon_sounds.py: fall_cue() and fall(), which this script runs).
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); await g['build'](call_tool)
# A rerun fills the same assets again. The materials are the dive slam's dust, which goes thin in
# front of the camera (build_dragon_dive_fx.py: run that script first).
import importlib
import sys

import unreal

HERE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon'
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import build_dragon_dive_fx as dive
import build_dragon_sounds as sounds

importlib.reload(dive)
importlib.reload(sounds)
patterns, roar = dive.patterns, dive.roar
_random = dive._random

SYSTEM = sounds.FALL_DUST.split('/')[-1]

# --- Where and when the body lands, in seconds of AM_Dragon_Death. The line of each place runs between two bones of the pose at the moment At. Before and
# After lengthen it past them, in cm. HalfWidth is how far the body reaches to each side of the line. The left forepaw stands on the floor all the time.
# The sound of the neck and the head is loudest at 5.93 s, and the dust keeps within 0.05 s of it (Q-183). The neck is lowest at 5.88 s.
PLACES = {
    'Paw': {'At': 5.58, 'From': 'Hand_r', 'To': 'Middle_01_r', 'Before': 0.0, 'After': 40.0, 'HalfWidth': 90.0},
    'Chest': {'At': 5.73, 'From': 'Belly_l', 'To': 'UpperChest_r', 'Before': 60.0, 'After': 80.0, 'HalfWidth': 210.0},
    'Neck': {'At': 5.90, 'From': 'Neck_01', 'To': 'Neck_03', 'Before': 0.0, 'After': 40.0, 'HalfWidth': 110.0},
    'Head': {'At': 5.90, 'From': 'Neck_03', 'To': 'Nose_r', 'Before': 0.0, 'After': 40.0, 'HalfWidth': 110.0},
}

# --- The look. Puff stands low over the floor and Streak lies flat on it: the two are the blow, thick for a moment. Haze is the dust that they leave behind: it
# comes on as they go, spreads on at Drift cm/s and sinks at Sink cm/s. It stands as high as the lower part of the body and lies wider than the blow, because
# the victory banner covers the floor in front of the body from 6.5 s on. The last of it is gone by about 10 s.
# A particle starts under the edge of the body and is pushed Push cm out from it. Drag sets how soon it is there: 90 % of the way in 2.3 / Drag seconds.
# Grow sets how much wider and higher it gets: at the end of its life it is about e^(Grow - 1) times as wide and as high, so 1 keeps its size. A longer Life
# needs more of it to look the same at the start.
# Show is the part of its life at which it is fully there, the part at which it starts to fade, and the power of the fade: over 1 it goes fast at first and
# then slowly, so the layers run into each other without a break.
# Share is the part of Count, Push and Size that a place gets.
# The user chose it on 2027-01-01. The blow is between the first draft, a thin skirt, and the second, a thick bank pressed far out to the sides: 70 % of the
# way to the second. What stays was then made longer and thicker, because the dust of both drafts was gone too soon for so large a body, and
# at last a little shorter again.
LAYERS = {
    'Puff': {'Count': 150, 'Push': 585.0, 'Drag': 6.0, 'Lift': 50.0, 'Size': 145.0, 'Grow': (2.1, 1.75), 'Life': 1.35, 'Show': (0.024, 0.12, 2.0), 'Opacity': 0.38, 'Drift': 60.0, 'Sink': 10.0},
    'Streak': {'Count': 145, 'Push': 720.0, 'Drag': 6.25, 'Lift': 0.0, 'Size': 220.0, 'Grow': (2.17, 2.17), 'Life': 1.5, 'Show': (0.024, 0.12, 2.0), 'Opacity': 0.3, 'Drift': 60.0, 'Sink': 0.0},
    'Haze': {'Count': 200, 'Push': 1500.0, 'Drag': 3.0, 'Lift': 100.0, 'Size': 210.0, 'Grow': (2.4, 1.7), 'Life': 3.4, 'Show': (0.25, 0.3, 1.5), 'Opacity': 0.1, 'Drift': 70.0, 'Sink': 15.0},
}
SHARE = {'Paw': (0.3, 0.45, 0.7), 'Chest': (1.0, 1.0, 1.0), 'Neck': (0.6, 0.7, 0.8), 'Head': (0.6, 0.7, 0.8)}
# Multiplies the color of the dust's texture, which glows too pale on the dark floor of the arena. Each particle is up to BRIGHTER lighter or darker.
TINT, BRIGHTER = (0.55, 0.49, 0.41), 0.2
# The dust also drifts on along the line at its ends, so that they are round. 1 is as far as to the side.
FLARE = 0.9


def places():
    """{place: (seconds after the cue, middle, direction, half length)}, flat on the floor from where the cue happens: x ahead of the dragon, y to its right."""
    poses, options, world = unreal.AnimPoseExtensions, unreal.AnimPoseEvaluationOptions(), unreal.AnimPoseSpaces.WORLD
    montage = unreal.load_asset(patterns.D + '/Montages/AM_Dragon_Death')
    segment, = montage.get_editor_property('slot_anim_tracks')[0].get_editor_property('anim_track').get_editor_property('anim_segments')
    if segment.get_editor_property('anim_play_rate') != 1.0 or segment.get_editor_property('anim_start_time') != 0.0:
        raise RuntimeError('the seconds of AM_Dragon_Death are not those of its clip')

    def spot(bone, seconds):
        pose = poses.get_anim_pose_at_time(segment.get_editor_property('anim_reference'), seconds, options)
        # The mesh faces its +Y, and its +X is the dragon's left.
        at = poses.get_bone_pose(pose, bone, world).translation
        return unreal.Vector(at.y, -at.x, 0.0)

    start, found = spot(sounds.FALL_BONE, sounds.FALL_START), {}
    for name, place in PLACES.items():
        a, b = (spot(place[end], place['At']) - start for end in ('From', 'To'))
        along = (b - a).normal()
        a, b = a - along * place['Before'], b + along * place['After']
        found[name] = (place['At'] - sounds.FALL_START, (a + b) * 0.5, along, (b - a).length() / 2.0)
    return found


async def _layer(s, place, layer, values, spot, salt):
    emitter, flat = place + layer, layer == 'Streak'
    count, push, size = (values[key] * share for key, share in zip(('Count', 'Push', 'Size'), SHARE[place]))
    delay, middle, along, half = spot

    def random(index):
        # Without the salt all the emitters would draw the same numbers.
        return _random(index + 11 * salt)

    def world(x, y):
        return '(Engine.Owner.SystemXAxis * (%s) + Engine.Owner.SystemYAxis * (%s))' % (x, y)

    line = '(2.0 * %s - 1.0)' % random(1)
    side = '(%s < 0.5 ? -1.0 : 1.0)' % random(2)
    flare = '(%.2f * %s * %s * %s)' % (FLARE, line, line, line)
    out = world('%.4f * %s - %.4f * %s' % (along.x, flare, along.y, side), '%.4f * %s + %.4f * %s' % (along.y, flare, along.x, side))
    width = 'User.Size * %.1f * (0.7 + 0.6 * %s)' % (size, random(8))
    height = '3.0' if flat else random(3) + ' * 25.0'
    start = '%s + %s * %.1f + float3(0, 0, %s)' % (
        world('%.1f + %.4f * %.1f * %s' % (middle.x, along.x, half, line), '%.1f + %.4f * %.1f * %s' % (middle.y, along.y, half, line)), out, 0.7 * PLACES[place]['HalfWidth'], height)
    # Most of the blow stays near the body and some of it goes the whole way. The haze lies evenly, so that it reaches far and the body shows through it.
    far = random(4) if layer == 'Haze' else '%s * %s' % (random(4), random(5))
    reach = '(%.1f + %.1f * (0.25 + 0.75 * %s))' % (0.3 * PLACES[place]['HalfWidth'], push, far)

    await s.add(emitter, 'Minimal')
    await s.add_module(emitter, 'EmitterUpdateScript', '/Niagara/Modules/Emitter/SpawnBurst_Instantaneous')
    await s.add_module(emitter, 'ParticleUpdateScript', '/Niagara/Modules/Update/Forces/Drag')
    await s.add_module(emitter, 'ParticleUpdateScript', '/Niagara/Modules/Solvers/SolveForcesAndVelocity')
    await s.set(emitter, 'EmitterUpdateScript', 'SpawnBurst_Instantaneous', {'Spawn Count': roar._number(round(count), '/Script/Niagara.NiagaraInt32'), 'Spawn Time': roar._number(round(delay, 3))})
    await s.set(emitter, 'EmitterUpdateScript', 'EmitterState', {'Life Cycle Mode': roar.SELF, 'Loop Behavior': roar.ONCE, 'Loop Duration': roar._number(delay + 1.4 * values['Life'] + 0.2)})
    await s.set(emitter, 'ParticleUpdateScript', 'Drag', {'Drag': roar._number(values['Drag'])})
    await s.set(emitter, 'ParticleSpawnScript', 'InitializeParticle', {'UsePositionOffset': roar._number(1, '/Script/Niagara.NiagaraBool'), 'Position Offset': roar._hlsl(start)})
    spawn = [('Particles.Velocity', roar.VECTOR3, '%s * (%s * %.2f) + float3(0, 0, %.1f * (0.3 + %s))' % (out, reach, values['Drag'], values['Lift'] * values['Drag'] / 2.0, random(6))),
             ('Particles.Lifetime', roar.FLOAT, '%.3f * (0.7 + 0.6 * %s)' % (values['Life'], random(7))),
             ('Particles.Color', roar.COLOR, 'float4(1.0, 1.0, 1.0, 0.0)'), ('Particles.SubImageIndex', roar.FLOAT, '0.0')]
    if flat:
        spawn += [('Particles.SpriteSize', roar.VECTOR2, 'float2(%s, 2.0 * %s)' % (width, width)), ('Particles.SpriteAlignment', roar.VECTOR3, 'normalize(%s)' % out),
                  ('Particles.SpriteFacing', roar.VECTOR3, 'float3(0.0, 0.0, 1.0)')]
    else:
        spawn += [('Particles.SpriteSize', roar.VECTOR2, 'float2(2.0 * %s, %s)' % (width, width)), ('Particles.SpriteRotation', roar.FLOAT, '(%s - 0.5) * 20.0' % random(9))]
    await s.write(emitter, 'ParticleSpawnScript', spawn)

    shade = '(%.2f + %.2f * %s)' % (1.0 - BRIGHTER, 2.0 * BRIGHTER, random(10))
    color = ', '.join('%.3f * %s' % (part, shade) for part in TINT)
    age = 'Particles.NormalizedAge'
    fade = 'User.Opacity * %.2f * %s * pow(1.0 - saturate((%s - %.2f) / %.2f), %.1f)' % (values['Opacity'], roar._smooth(0.0, values['Show'][0], age), age, values['Show'][1], 1.0 - values['Show'][1], values['Show'][2])
    grow = '(float2(1.0, 1.0) + float2(%.2f, %.2f) * Engine.DeltaTime / max(Particles.Lifetime, 0.01))' % tuple(times - 1.0 for times in values['Grow'])
    # The drag ends in this speed instead of in a stop.
    drift = ('Particles.Velocity + (float3(Particles.Velocity.xy, 0.0) / max(length(Particles.Velocity.xy), 1.0) * %.1f - float3(0, 0, %.1f)) * %.2f * Engine.DeltaTime'
             % (values['Drift'], values['Sink'], values['Drag']))
    await s.write(emitter, 'ParticleUpdateScript', [('Particles.Velocity', roar.VECTOR3, drift), ('Particles.Color', roar.COLOR, 'float4(%s, %s)' % (color, fade)), ('Particles.SubImageIndex', roar.FLOAT, age + ' * 63.0'),
                                                    ('Particles.SpriteSize', roar.VECTOR2, 'Particles.SpriteSize * ' + grow)])
    material = dive.DUST + ('Streak' if flat else '')
    look = {'Alignment': 'CustomAlignment', 'FacingMode': 'CustomFacingVector', 'PivotInUVSpace': {'x': 0.5, 'y': 0.5}} if flat else \
        {'Alignment': 'Unaligned', 'FacingMode': 'FaceCamera', 'PivotInUVSpace': {'x': 0.5, 'y': 0.92}}
    await s.render(emitter, {'Material': {'refPath': '%s.%s' % (material, material.split('/')[-1])}, 'SubImageSize': {'x': 8.0, 'y': 8.0}, 'bSubImageBlend': True,
                             'SortMode': 'ViewDistance', **look}, ('ColorBinding', 'SubImageIndexBinding', 'SpriteSizeBinding', 'VelocityBinding'))


async def dust_system(call_tool):
    s = roar._System(call_tool, SYSTEM)
    await s.reset({'Size': 1.0, 'Opacity': 1.0})
    salt = 0
    for place, spot in places().items():
        for layer, values in LAYERS.items():
            await _layer(s, place, layer, values, spot, salt)
            salt += 1
    # From the belly to the snout.
    return await s.finish(600.0)


async def build(call_tool):
    dust = await dust_system(call_tool)
    sounds.fall_cue()
    return {'dust': dust, 'fall': sounds.fall(), 'places': {name: [round(v, 2) for v in (delay, middle.x, middle.y, along.x, along.y, half)] for name, (delay, middle, along, half) in places().items()}}
