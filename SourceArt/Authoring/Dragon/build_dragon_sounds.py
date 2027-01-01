# Builds the sounds of the dragon's steps and attacks (Q-091) and its voice with its roars (Q-094 and Q-097, at the end of the file):
# - Content/_BossFight/Dragon/Audio: the waves of SOURCE, the MetaSounds that play them, their attenuation and concurrency.
# - Dragon/Cues: the cues of a forepaw's swipe, a swing of the tail and a bite, and their notifies on the montages. The notifies have a track of
#   their own, so build_dragon_patterns.py, which clears the track Cue, leaves them alone.
# - The cues that show the steps, the fire and the landings play sounds too. The scripts of those cues put the sounds in with the effects:
#   build_dragon_ground_fx.py, build_dragon_patterns.py, build_dragon_landing_fx.py and build_dragon_dive_fx.py. build() runs their cue parts.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); await g['build'](call_tool)
# After a clip changes, run g['swings'](), g['mouths'](), g['bodies'](), g['wings']() and g['fall'](): they measure the clips again. g['check'](), g['check_voices']() and
# g['check_bodies']() and g['check_wings']() only compare the montages with the clips. await g['voice'](call_tool) builds the voice alone, and with names only those voices
# and the montages that hold them. await g['tail'](call_tool) builds the sounds of the double tail swipe alone. await g['body'](call_tool) builds the sounds of the jump and of the rearing alone, and
# await g['awakening'](call_tool) those of the awakening: its steps and its rearing. await g['rest'](call_tool) builds the sounds of Q-181 alone: the
# wings, a fireball in flight, the end of a breath and the fall of the dying dragon.
import asyncio
import importlib
import math
import sys

import unreal

HERE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring'
for folder in (HERE, HERE + '/Dragon', HERE + '/HitSounds'):
    if folder not in sys.path:
        sys.path.insert(0, folder)
import build_dragon_dive_fx as dive
import build_dragon_ground_fx as ground
import build_dragon_wind as wind
import build_hit_sounds as hits
import shared_sources

for module in (shared_sources, dive, wind, ground, hits):
    importlib.reload(module)
landing, patterns, sfx = ground.landing, ground.patterns, hits.sfx
EAL, LIB, D = unreal.EditorAssetLibrary, unreal.AnimationLibrary, patterns.D

AUDIO = D + '/Audio'
# Under the generated sources (shared_sources.py), as VOICE_SOURCE is.
SOURCE = 'DragonSounds/'
BUILDER = 'BF_DragonSound'

# --- The sounds: name -> waves, gain, pitch in half tones, how far each play may stray from it, attenuation. The gains are the only thing to turn
# for loudness (GAIN_DB turns all of them). The heavy step is the light one, lower and louder.
GAIN_DB = 0.0
STEPS = ['SW_Dragon_Footstep_%02d' % i for i in range(1, 6)]
CLAWS = ['SW_Dragon_ClawSwing_%02d' % i for i in range(1, 5)]
SOUNDS = {
    'Footstep/MS_Dragon_FootstepLight': {'waves': STEPS, 'gain': 0.19, 'pitch': 0.0, 'stray': 0.3, 'far': False},
    'Footstep/MS_Dragon_FootstepHeavy': {'waves': STEPS, 'gain': 0.30, 'pitch': -2.0, 'stray': 0.3, 'far': False},
    # The intro films the awakening from 25 m. There a step is as loud as the growls of the waking dragon (loudest 0.4 s, K-weighted) and 10 dB
    # below its roar (Q-106). It is 'far', so it is not louder for a player who stands closer when no intro comes before the fight.
    'Footstep/MS_Dragon_FootstepAwaken': {'waves': STEPS, 'gain': 0.95, 'pitch': 0.0, 'stray': 0.3, 'far': True},
    'Swing/MS_Dragon_ClawSwing': {'waves': CLAWS, 'gain': 0.46, 'pitch': 0.0, 'stray': 0.3, 'far': True},
    # The first and the second swing of the double tail swipe (Q-157, make_tail_swipes.py beside the waves). The second one drags over the floor.
    # The gains are the levels at which the user chose them.
    'Swing/MS_Dragon_TailSwing': {'waves': ['SW_Dragon_TailSwipe'], 'gain': 0.422, 'pitch': 0.0, 'stray': 0.3, 'far': True},
    'Swing/MS_Dragon_TailSweep': {'waves': ['SW_Dragon_TailSweep'], 'gain': 0.752, 'pitch': 0.0, 'stray': 0.3, 'far': True},
    'Swing/MS_Dragon_Bite': {'waves': ['SW_Dragon_Bite'], 'gain': 0.62, 'pitch': 0.0, 'stray': 0.7, 'far': True},
    'Fire/MS_Dragon_Breath': {'waves': ['SW_Dragon_Breath'], 'gain': 0.85, 'pitch': 0.0, 'stray': 0.3, 'far': False, 'loop': (66240, 119040)},
    'Fire/MS_Dragon_FireballLaunch': {'waves': ['SW_Dragon_FireballLaunch'], 'gain': 0.40, 'pitch': 0.0, 'stray': 0.7, 'far': True},
    'Fire/MS_Dragon_FireballExplosion': {'waves': ['SW_Dragon_FireballExplosion'], 'gain': 0.60, 'pitch': 0.0, 'stray': 0.7, 'far': True},
    # Q-181. The gains are the levels at which the user chose the sounds, with OUTPUT_DB taken off. The flight is as loud as its gain just before the
    # ball explodes at the player; FLIGHT_DISTANCE makes it softer before. The end of a breath fades over the distance as the breath does.
    'Fire/MS_Dragon_FireballFlight': {'waves': ['SW_Dragon_FireballFlight'], 'gain': 3.2, 'pitch': 0.0, 'stray': 0.3, 'attenuation': 'ATT_Dragon_FireballFlight', 'loop': (1, 41907)},
    'Fire/MS_Dragon_BreathEnd': {'waves': ['SW_Dragon_BreathEnd'], 'gain': 2.1, 'pitch': 0.0, 'stray': 0.3, 'far': False},
    'Slam/MS_Dragon_DiveSlam': {'waves': ['SW_Dragon_DiveSlam'], 'gain': 1.15, 'pitch': 0.0, 'stray': 0.5, 'far': True},
    'Body/MS_Dragon_TakeOff': {'waves': ['SW_Dragon_TakeOff'], 'gain': 1.41, 'pitch': 0.0, 'stray': 0.3, 'far': True},
    'Body/MS_Dragon_RearUp': {'waves': ['SW_Dragon_RearUp'], 'gain': 0.69, 'pitch': 0.0, 'stray': 0.3, 'far': True},
    'Body/MS_Dragon_WingBeat': {'waves': ['SW_Dragon_WingBeat'], 'gain': 1.8, 'pitch': 0.0, 'stray': 0.3, 'far': True},
    # The same wave, 7 dB softer and lower.
    'Body/MS_Dragon_WingOpen': {'waves': ['SW_Dragon_WingBeat'], 'gain': 0.8, 'pitch': -1.5, 'stray': 0.3, 'far': True},
    'Body/MS_Dragon_DeathFall': {'waves': ['SW_Dragon_DeathFall'], 'gain': 2.8, 'pitch': 0.0, 'stray': 0.0, 'far': True},
    'Body/MS_Dragon_AwakenRearUp': {'waves': ['SW_Dragon_RearUp'], 'gain': 0.69, 'pitch': 0.0, 'stray': 0.3, 'far': True},
}
# (full volume up to here, then fading over this distance), cm from the camera. At 30 m a step and the breath are 5 dB down and still heard. What
# is 'far' carries as far as the claw slam does (ATT_Dragon_ClawSlam): it warns from far away, or it rides a limb whose way to the camera
# changes by metres during the swing.
BODY_DISTANCE = (1200.0, 4000.0)
# A fireball in flight: full volume up to here, then this many dB softer over this distance, evenly (NaturalSound). FLIGHT_DISTANCE is explained at
# _flight_attenuation().
FLIGHT_DISTANCE = (450.0, 1800.0, -10.0)
# A walk or a turn sets paws down 0.1 to 0.3 s apart, and a step rings for 0.8 s. A fifth step ends the oldest one, which is only its tail by then.
MAX_STEPS, STEAL_SECONDS = 4, 0.08

# --- The cues of this script: tag, sound, the bone whose speed counts and that the sound rides, and how long the notify lasts. The sound of the
# tail rides its root: the rest sweeps from side to side past the camera, and the panning would weigh more than the swing itself. The loudest moment of a sound (LEAD, printed by
# make_waves.py) falls on the fastest moment of the swing, on the jaws shutting, or on the paws leaving the floor. The sound ends with the notify, so an attack that is cut
# short takes its sound away. FADE is the time it takes for that.
FADE = 0.12
CUES = {
    'ClawSwingLeft': {'tag': 'GameplayCue.Dragon.Swing.ForeLeft', 'sound': 'Swing/MS_Dragon_ClawSwing', 'bone': 'MetaCarpals_l', 'lead': 0.285, 'seconds': 0.68},
    'ClawSwingRight': {'tag': 'GameplayCue.Dragon.Swing.ForeRight', 'sound': 'Swing/MS_Dragon_ClawSwing', 'bone': 'MetaCarpals_r', 'lead': 0.285, 'seconds': 0.68},
    # The leads of the tail are the places in the waves that the user chose in the video, not their loudest moments: the wind of the second swing
    # is loudest 0.15 s before the tail is fastest, as it passes a player behind the dragon.
    'TailSwing': {'tag': 'GameplayCue.Dragon.Swing.Tail', 'sound': 'Swing/MS_Dragon_TailSwing', 'bone': 'Tail_07', 'rides': 'Tail_02', 'lead': 0.488, 'seconds': 0.95},
    'TailSweep': {'tag': 'GameplayCue.Dragon.Swing.TailSweep', 'sound': 'Swing/MS_Dragon_TailSweep', 'bone': 'Tail_07', 'rides': 'Tail_02', 'lead': 0.611, 'seconds': 1.95},
    'Bite': {'tag': 'GameplayCue.Dragon.Bite', 'sound': 'Swing/MS_Dragon_Bite', 'bone': 'Head', 'lead': 0.17, 'seconds': 0.85},
    'TakeOff': {'tag': 'GameplayCue.Dragon.TakeOff', 'sound': 'Body/MS_Dragon_TakeOff', 'bone': 'Pelvis', 'lead': 0.403, 'seconds': 2.55},
    'RearUp': {'tag': 'GameplayCue.Dragon.RearUp', 'sound': 'Body/MS_Dragon_RearUp', 'bone': 'Spine_03', 'lead': 0.419, 'seconds': 2.05},
    # Shorter than its wave, which has all but died away by then. As the intro ends, it takes the awakening back to 7.0 s (resume_awaken_at_seconds
    # less black_seconds of build_dragon_intro.py). A notify that reached past that place would push the dragon off the floor a second time.
    'AwakenRearUp': {'tag': 'GameplayCue.Dragon.AwakenRearUp', 'sound': 'Body/MS_Dragon_AwakenRearUp', 'bone': 'Spine_03', 'lead': 0.419, 'seconds': 1.35},
}
TRACK = 'Swing'
# The sound of every hit window of an attack that swings or bites, in the order of time. The slams, the landings and the fire have cues of their own.
LEFT, RIGHT, TAIL, SWEEP, BITE = 'ClawSwingLeft', 'ClawSwingRight', 'TailSwing', 'TailSweep', 'Bite'
SWINGS = {
    'AM_Dragon_RightClawSwipe': [RIGHT], 'AM_Dragon_LeftClawSwipe': [LEFT], 'AM_Dragon_TurnRightClawSwipe': [RIGHT], 'AM_Dragon_TurnLeftClawSwipe': [LEFT],
    'AM_Dragon_RightClawAndBiteCombo': [RIGHT, BITE], 'AM_Dragon_RushCombo': [RIGHT, LEFT, RIGHT], 'AM_Dragon_TailSwipeDouble': [TAIL, SWEEP],
}
# The fastest moment is looked for this long around the window.
AROUND = 0.15
# The time between two notifies of the same cue. The engine leaves out a cue that is still on, so the first one ends this much before the second one
# starts. The gap is a margin: with both in one frame (20 fps, 2026-12-26) the engine still ended the first one before it started the second.
APART = 0.1
SAMPLE = 1.0 / 60.0


# --- Assets.
def _db(gain):
    return gain * 10 ** (GAIN_DB / 20.0)


def _concurrency():
    path = AUDIO + '/Footstep/SCON_Dragon_Footstep'
    asset = EAL.load_asset(path) if EAL.does_asset_exist(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        'SCON_Dragon_Footstep', AUDIO + '/Footstep', unreal.SoundConcurrency, unreal.SoundConcurrencyFactory())
    settings = asset.get_editor_property('concurrency')
    settings.set_editor_property('max_count', MAX_STEPS)
    settings.set_editor_property('resolution_rule', unreal.MaxConcurrentResolutionRule.STOP_OLDEST)
    settings.set_editor_property('voice_steal_release_time', STEAL_SECONDS)
    asset.set_editor_property('concurrency', settings)
    sfx._save(asset)
    return asset


def _release(paths):
    """A cue that holds a MetaSound keeps its name in use, and the new one could not be made. The cue parts of the scripts fill the cues again."""
    for path in paths:
        if not EAL.does_asset_exist(path):
            continue
        blueprint = EAL.load_asset(path)
        cue = unreal.get_default_object(blueprint.generated_class())
        if isinstance(cue, unreal.GameplayCueNotify_Burst):
            cue.set_editor_property('burst_effects', unreal.GameplayCueNotify_BurstEffects())
        else:
            cue.set_editor_property('application_effects', unreal.GameplayCueNotify_BurstEffects())
            cue.set_editor_property('looping_effects', unreal.GameplayCueNotify_LoopingEffects())
            cue.set_editor_property('removal_effects', unreal.GameplayCueNotify_BurstEffects())
        unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)


def _flight_attenuation():
    """The camera is about 4.5 m from a ball that explodes at the player and, 18 m before, as the ball leaves the mouth, 22.5 m. Over that way the sound
    grows by 10 dB, as the user heard it. A linear fade would hold it back at the end, so the fade is even in dB and goes on past that distance."""
    near, distance, db = FLIGHT_DISTANCE
    asset = hits._attenuation('ATT_Dragon_FireballFlight', AUDIO, (near, distance))
    settings = asset.get_editor_property('attenuation')
    settings.set_editor_property('distance_algorithm', unreal.AttenuationDistanceModel.NATURAL_SOUND)
    settings.set_editor_property('falloff_mode', unreal.NaturalSoundFalloffMode.CONTINUES)
    settings.set_editor_property('d_b_attenuation_at_max', db)
    asset.set_editor_property('attenuation', settings)
    sfx._save(asset)
    return asset


async def _metasound(call_tool, path, spec):
    folder, name = (AUDIO + '/' + path).rsplit('/', 1)
    if EAL.does_asset_exist(folder + '/' + name):
        # delete_asset() loads what is not in memory. In the frame of the load the engine takes the asset for one in use: it leaves the file and still
        # returns True. So load it here and wait.
        EAL.load_asset(folder + '/' + name)
        await asyncio.sleep(0.5)
        deleted = EAL.delete_asset(folder + '/' + name)
        unreal.SystemLibrary.collect_garbage()
        if not deleted or EAL.does_asset_exist(folder + '/' + name):
            raise RuntimeError('could not delete ' + path)
    call = lambda tool, **kwargs: call_tool(sfx.TOOLS + tool, builderName=BUILDER, **kwargs)
    loop = spec.get('loop')
    await call('CreateSourceBuilder', outputFormat='Mono', bIsOneShot=not loop)
    sfx._check(await call('AddGraphInputs', inputs=[{'name': 'Waves', 'dataType': 'WaveAsset:Array'}]), 'AddGraphInputs')
    # One wave needs no choice, and Random Get cannot keep from repeating it: it takes the first one with the shared state off.
    added = sfx._check(await call('AddNodes', nodes=[{'className': class_name} for class_name in (
        sfx.RANDOM_GET, {'namespace': 'UE', 'name': 'RandomFloat', 'variant': ''}, {'namespace': 'UE', 'name': 'Wave Player', 'variant': 'Mono'},
        {'namespace': 'AudioMixer', 'name': 'Audio Mixer (Mono, 2)', 'variant': ''})]), 'AddNodes')
    wave, pitch, player, mixer = [node['ref'] for node in added['nodes']]
    sfx._check(await call('Connect', connections=[
        {'fromNode': sfx.ON_PLAY, 'toNode': pitch, 'toPin': 'Next'},
        {'fromNode': pitch, 'fromPin': 'On Next', 'toNode': wave, 'toPin': 'Next'},
        {'fromNode': pitch, 'fromPin': 'Value', 'toNode': player, 'toPin': 'Pitch Shift'},
        {'fromNode': 'Waves', 'toNode': wave, 'toPin': 'In Array'},
        {'fromNode': wave, 'fromPin': 'On Next', 'toNode': player, 'toPin': 'Play'},
        {'fromNode': wave, 'fromPin': 'Value', 'toNode': player, 'toPin': 'Wave Asset'},
        {'fromNode': player, 'fromPin': 'Out Mono', 'toNode': mixer, 'toPin': 'In 0'},
        {'fromNode': mixer, 'fromPin': 'Out', 'toNode': sfx.AUDIO_OUT % 'Mono' + ':0'},
    ] + ([] if loop else [{'fromNode': player, 'fromPin': 'On Finished', 'toNode': sfx.ON_FINISHED}])), 'Connect')
    waves = ['%s/%s.%s' % (folder, w, w) for w in spec['waves']]
    defaults = [{'node': '', 'pin': 'Waves', 'value': '[%s]' % ', '.join('"%s"' % w for w in waves)},
                {'node': wave, 'pin': 'Enable Shared State', 'value': 'true' if len(waves) > 1 else 'false'},
                {'node': wave, 'pin': 'No Repeats', 'value': str(spec.get('no_repeats', 1))},
                {'node': pitch, 'pin': 'Min', 'value': str(spec['pitch'] - spec['stray'])}, {'node': pitch, 'pin': 'Max', 'value': str(spec['pitch'] + spec['stray'])},
                {'node': mixer, 'pin': 'Gain 0', 'value': str(_db(spec['gain']))}]
    if loop:
        # One sample early, as in Music/build_music.py: the wave player stops one sample before the end of the file.
        rate = 48000.0
        defaults += [{'node': player, 'pin': 'Loop', 'value': 'true'}, {'node': player, 'pin': 'Loop Start', 'value': str((loop[0] - 0.5) / rate)},
                     {'node': player, 'pin': 'Loop Duration', 'value': str((loop[1] - loop[0] + 0.5) / rate)}]
    sfx._check(await call('SetDefaults', defaults=defaults), 'SetDefaults')
    await call('LayoutGraph')
    built = await call('BuildToAsset', assetName=name, packagePath=folder, author='BossFight')
    sound = EAL.load_asset(folder + '/' + name)
    if not sound:
        raise RuntimeError('MetaSound not built: %s' % built)
    return sound


def _sound_sources(sounds=SOUNDS):
    return [SOURCE + wave + '.wav' for spec in sounds.values() for wave in spec['waves']]


async def assets(call_tool, sounds=SOUNDS):
    """The waves and the MetaSounds. Afterwards the cues that play them have to be filled again."""
    shared_sources.generated(_sound_sources(sounds))
    body, far = hits._attenuation('ATT_Dragon_Body', AUDIO, BODY_DISTANCE), EAL.load_asset(hits.SLAM + '/ATT_Dragon_ClawSlam')
    concurrency, own = _concurrency(), {'ATT_Dragon_FireballFlight': _flight_attenuation()}
    if sounds is SOUNDS:
        _release(['%s/GC_Dragon_%s' % (patterns.CUES, name) for name in ('Breath', 'FlameSweep', 'BackJumpBreath', 'RushCombo', 'Fireball', 'FireballLaunch', 'FireballExplosion', 'DiveSlam', FALL_CUE, *WING_CUES, *CUES)]
                 + [ground.cue_path(strength) for strength in ground.TAGS])
    waves = {(path.rsplit('/', 1)[0], wave): spec['gain'] for path, spec in sounds.items() for wave in spec['waves']}
    for (folder, wave) in waves:
        # The MetaSound carries the volume: a wave player ignores that of the wave.
        await sfx._import_wave(call_tool, {'folder': AUDIO + '/' + folder, 'name': wave, 'source': SOURCE + wave + '.wav', 'volume': 1.0, 'loading': hits.LOADING})
    for path, spec in sounds.items():
        await _placed_sound(call_tool, path, spec, own[spec['attenuation']] if 'attenuation' in spec else far if spec['far'] else body, concurrency)
    return len(waves)


async def _placed_sound(call_tool, path, spec, attenuation, concurrency):
    sound = await _metasound(call_tool, path, spec)
    sound.set_editor_property('attenuation_settings', attenuation)
    if path.startswith('Footstep/'):
        sound.set_editor_property('concurrency_set', [concurrency])
    sfx._save(sound)


# --- The cues.
def _sound_cue(name, tag, sound, bone, parent=unreal.BFGameplayCueNotify_Looping, setup=None):
    def fill(cue):
        effects = unreal.GameplayCueNotify_LoopingEffects()
        effects.import_text('(LoopingSounds=(%s))' % patterns.sound(sound, bone, FADE))
        cue.set_editor_property('looping_effects', effects)
        if setup:
            setup(cue)
    patterns.cue_notify('GC_Dragon_' + name, parent, tag, fill)


def cues():
    for name, spec in CUES.items():
        _sound_cue(name, spec['tag'], spec['sound'], spec.get('rides', spec['bone']))
    for strength in ground.TAGS:
        ground.cue(strength)
    for name in ('Breath', 'FlameSweep', 'BackJumpBreath', 'RushCombo'):
        patterns.flame_cue(name)
    patterns.cues()
    wing_cues()
    fall_cue()
    landing.cue()
    dive.cue()
    # cue_notify() does not save.
    for name in (*CUES, 'Breath', 'FlameSweep', 'BackJumpBreath', 'RushCombo', 'Fireball', 'FireballLaunch', 'FireballExplosion'):
        sfx._save(EAL.load_asset('%s/GC_Dragon_%s' % (patterns.CUES, name)))


# --- The places in the montages, measured on the clips.
def _segments(montage):
    """[(clip, montage time of its start, start and end in the clip, rate)]"""
    return [[segment.get_editor_property(name) for name in ('anim_reference', 'start_pos', 'anim_start_time', 'anim_end_time', 'anim_play_rate')]
            for segment in montage.get_editor_property('slot_anim_tracks')[0].get_editor_property('anim_track').get_editor_property('anim_segments')]


def _track(montage, start, end, bones):
    """[(time, {bone: transform})] of the montage between two times, in the space of the mesh with the root motion."""
    ext, options, world = unreal.AnimPoseExtensions, unreal.AnimPoseEvaluationOptions(), unreal.AnimPoseSpaces.WORLD
    segments = _segments(montage)
    out = []
    for index in range(int(round((end - start) / SAMPLE)) + 1):
        time = start + index * SAMPLE
        clip, at, begin, _, rate = [segment for segment in segments if segment[1] <= time + 1e-4][-1]
        pose = ext.get_anim_pose_at_time(clip, min(begin + (time - at) * rate, clip.get_play_length()), options)
        out.append((time, {bone: ext.get_bone_pose(pose, bone, world) for bone in bones}))
    return out


def moment(montage, name, window):
    """When the swing is fastest, or when the jaws shut."""
    start, end = max(0.0, window[0] - AROUND), min(montage.get_play_length(), window[1] + AROUND)
    bone = CUES[name]['bone']
    if name == BITE:
        jaw = patterns.FIRE_MOUTH['lower_jaw_bone']
        turns = [(time, pose[bone].rotation.inversed().multiply(pose[jaw].rotation)) for time, pose in _track(montage, start, end, (bone, jaw))]
        # The moment after which the jaw closes no further. Its angle to the pose at the end of the search is open before and near 0 after.
        opened = [(time, turn.angular_distance(turns[-1][1])) for time, turn in turns]
        widest = max(range(len(opened)), key=lambda i: opened[i][1])
        return next(time for time, angle in opened[widest:] if angle < 0.1 * opened[widest][1])
    track = _track(montage, start, end, (bone,))
    speeds = [((now[1][bone].translation - then[1][bone].translation).length() / SAMPLE, (now[0] + then[0]) / 2.0) for then, now in zip(track, track[1:])]
    return max(speeds)[1]


def _windows(name):
    """The montage and its hit windows, which are as many as the swings."""
    montage = EAL.load_asset('%s/Montages/%s' % (D, name))
    windows = sorted((LIB.get_anim_notify_event_trigger_time(event), LIB.get_anim_notify_event_trigger_time(event) + LIB.get_anim_notify_event_duration(event))
                     for event in LIB.get_animation_notify_events(montage) if isinstance(event.get_editor_property('notify_state_class'), unreal.BFAnimNotifyState_HitWindow))
    if len(windows) != len(SWINGS[name]):
        raise RuntimeError('%s has %d hit windows' % (name, len(windows)))
    return montage, windows


def plan(name):
    """[(start, end, tag)] of the notifies of one montage."""
    montage, windows = _windows(name)
    out = []
    for kind, window in zip(SWINGS[name], windows):
        start = moment(montage, kind, window) - CUES[kind]['lead']
        if start < 0.0:
            raise RuntimeError('%s: the sound of %s would start %.2f s before the montage' % (name, kind, -start))
        end = min(start + CUES[kind]['seconds'], montage.get_play_length())
        for index, (earlier, earlier_end, tag) in enumerate(out):
            if tag == CUES[kind]['tag']:
                out[index] = (earlier, min(earlier_end, start - APART), tag)
        out.append((start, end, CUES[kind]['tag']))
    return out


def _held(name, tags):
    out = []
    for event in LIB.get_animation_notify_events(EAL.load_asset('%s/Montages/%s' % (D, name))):
        state = event.get_editor_property('notify_state_class')
        tag = str(state.get_editor_property('cue_tag').get_editor_property('tag_name')) if isinstance(state, unreal.BFAnimNotifyState_GameplayCue) else None
        if tag in tags:
            start = LIB.get_anim_notify_event_trigger_time(event)
            out.append((start, start + LIB.get_anim_notify_event_duration(event), tag))
    return sorted(out)


def _check_track(names, planned, tags):
    out = {}
    for name in names:
        held, wanted = _held(name, tags), planned(name)
        if len(held) != len(wanted) or any(abs(a[0] - b[0]) > 0.002 or abs(a[1] - b[1]) > 0.002 or a[2] != b[2] for a, b in zip(held, wanted)):
            raise RuntimeError('%s holds %s, its clips have %s' % (name, held, wanted))
        out[name] = [(round(start, 3), round(end, 3), tag.split('Dragon.')[-1]) for start, end, tag in held]
    return out


def _fill_track(track, names, planned):
    for name in names:
        montage, wanted = EAL.load_asset('%s/Montages/%s' % (D, name)), planned(name)
        patterns.reset_track(montage, track)
        for start, end, tag in wanted:
            state = LIB.add_animation_notify_state_event(montage, track, start, end - start, unreal.BFAnimNotifyState_GameplayCue)
            state.set_editor_property('cue_tag', patterns.tag_of(tag))
        EAL.save_asset('%s/Montages/%s' % (D, name), only_if_is_dirty=False)


def check():
    """The swings that every montage holds. Raises when one does not match its clips."""
    return _check_track(SWINGS, plan, [spec['tag'] for spec in CUES.values()])


def swings():
    _fill_track(TRACK, SWINGS, plan)
    return check()


# --- The voice (Q-094 and Q-097). One voice sounds at a time: UBFBossVoiceComponent lets the stronger one stop the weaker one, by the 'kind'.
# 'level' is how loud the loudest 0.4 s is in the game, in dB for each channel, with the camera within the full
# volume of ATT_Dragon_ClawSlam. 'wave' is the same number of the wave and 'seconds' its length, both printed by make_waves.py. A voice with
# 'variants' has that many waves, numbered from 01, and does not play one again until 'no_repeats' others have played. VOICE_DB turns all voices.
# A voice with 'latest_start' stays silent when its montage enters it later than that. Breath and Fireball stay below or near the sound of their
# fire (Q-097).
VOICE_SOURCE = 'DragonVoice/'
VOICE_TAG = 'GameplayCue.Dragon.Voice.'
VOICE_DB = 0.0
# How much quieter a voice comes out of each of the two channels than its wave times its gain (recorded in the game, 2026-12-26).
OUTPUT_DB = -9.0
VOICES = {
    'Growl': {'kind': unreal.BFBossVoice.IDLE, 'level': -27.0, 'wave': -11.8, 'seconds': 3.10},
    'Exhale': {'kind': unreal.BFBossVoice.IDLE, 'level': -29.0, 'wave': -13.1, 'seconds': 2.93},
    'ThroatGrowl': {'kind': unreal.BFBossVoice.IDLE, 'level': -27.0, 'wave': -11.0, 'seconds': 2.27},
    'RollingGrowl': {'kind': unreal.BFBossVoice.IDLE, 'level': -27.0, 'wave': -13.4, 'seconds': 3.35},
    'ThroatRumble': {'kind': unreal.BFBossVoice.IDLE, 'level': -30.0, 'wave': -12.3, 'seconds': 3.80},
    'Sleep_Inhale': {'kind': unreal.BFBossVoice.IDLE, 'level': -37.7, 'wave': -10.9, 'seconds': 1.42, 'latest_start': 0.5},
    'Sleep_Exhale': {'kind': unreal.BFBossVoice.IDLE, 'level': -33.3, 'wave': -9.9, 'seconds': 2.18, 'latest_start': 1.0},
    'Brace': {'kind': unreal.BFBossVoice.WINDUP, 'level': -25.0, 'wave': -13.3, 'seconds': 3.10},
    'Windup': {'kind': unreal.BFBossVoice.WINDUP, 'level': -23.0, 'wave': -13.9, 'seconds': 1.12},
    'Strike': {'kind': unreal.BFBossVoice.STRIKE, 'level': -23.0, 'wave': -14.2, 'seconds': 0.86},
    'Rush': {'kind': unreal.BFBossVoice.SHOUT, 'level': -20.0, 'wave': -12.7, 'seconds': 1.92},
    'Dive': {'kind': unreal.BFBossVoice.SHOUT, 'level': -20.0, 'wave': -11.9, 'seconds': 2.23},
    'Death': {'kind': unreal.BFBossVoice.DEATH, 'level': -18.0, 'wave': -10.7, 'seconds': 4.35},
    'Roar_Battle': {'kind': unreal.BFBossVoice.ROAR, 'level': -17.0, 'wave': -12.4, 'seconds': 2.35},
    'Roar_Awaken': {'kind': unreal.BFBossVoice.ROAR, 'level': -17.0, 'wave': -12.4, 'seconds': 7.95},
    'Roar_Rearing': {'kind': unreal.BFBossVoice.ROAR, 'level': -19.0, 'wave': -12.5, 'seconds': 2.10},
    'Roar_AfterBreath': {'kind': unreal.BFBossVoice.ROAR, 'level': -19.0, 'wave': -11.6, 'seconds': 2.85},
    'Roar_BeforeSweep': {'kind': unreal.BFBossVoice.ROAR, 'level': -19.0, 'wave': -12.6, 'seconds': 1.32},
    'Breath': {'kind': unreal.BFBossVoice.SHOUT, 'level': -27.0, 'wave': -12.6, 'seconds': 2.18, 'variants': 2},
    'Fireball': {'kind': unreal.BFBossVoice.STRIKE, 'level': -25.0, 'wave': -14.1, 'seconds': 0.80, 'variants': 4, 'no_repeats': 2},
}
# The voices between attacks and how often each is chosen. UBFBossVoiceComponent turns them on.
IDLE = {'Growl': 1.0, 'Exhale': 1.0, 'ThroatGrowl': 1.0, 'RollingGrowl': 0.4, 'ThroatRumble': 0.2}
IDLE_GAP, IDLE_SETTLE = (4.0, 8.0), 0.4
VOICE_TRACK = 'Voice'
VOICE_STRAY = 0.3
# The pitch may make a sound this much longer than its wave.
VOICE_TAIL = 0.1
# A voice starts this long after the one before it was told to end, so that one has died away (FADE).
VOICE_APART = 0.13
# The first voice of a montage waits for the idle voice, which ends as the attack or the death starts.
VOICE_START = 0.15
# The attacks that hit with the body: they snarl as they start. The fire and the roar do not.
WINDUPS = [*SWINGS, 'AM_Dragon_LeftClawSlam', 'AM_Dragon_RightClawSlam', 'AM_Dragon_DiveSlam']
# The loudest moment of the bark falls on the fastest moment of the last swing. An attack that ends on a bite has none: the bite roars itself.
STRIKE_LEAD = 0.19
# Once the snarl has died away. The rush leaves the floor at 1.58 s and the shout is loudest 0.38 s in.
RUSH_SHOUT = 1.40
# After the start of the last clip of the DiveSlam, in which the dragon falls.
DIVE_SHOUT = 0.02
# The roars: montage -> (voice, a moment at which the jaws are wide open in the roar). The roar starts as the jaws begin to open before that
# moment and ends at the latest JAW_RING after they are shut (Q-097: within 0.3 s, with FADE). JAW_RINGS holds the exceptions.
# The jaws are open for only 0.55 s before the flame sweep, so that roar rings on until it has died away by itself (the user, 2026-12-26).
ROARS = {
    'AM_Dragon_Roar': ('Roar_Battle', 1.3), 'AM_Dragon_Equip': ('Roar_Awaken', 6.4), 'AM_Dragon_RearingFireballs': ('Roar_Rearing', 1.55),
    'AM_Dragon_LineBreath': ('Roar_AfterBreath', 7.9), 'AM_Dragon_FlameSweep': ('Roar_BeforeSweep', 0.92),
}
JAW_RING = 0.15
# The awakening's roar is longer than its jaws are open when no intro comes before the fight, so it ends as they snap shut.
JAW_RINGS = {'Roar_Awaken': -0.1, 'Roar_BeforeSweep': 0.8}
# The jaws are wide open above this share of the angle at that moment, and shut below this angle from the reference pose.
JAW_WIDE, JAW_SHUT = 0.8, 12.0
# The jaws are still wide open this long after a fireball has left them.
SHOT_WIDE = 0.03
# The attacks whose flame has a voice: it starts with the flame.
BREATHS = ['AM_Dragon_LineBreath', 'AM_Dragon_FlameSweep', 'AM_Dragon_BackJumpBreath']
# The voices that no other rule places: montage -> [(voice, second)]. In Stand the chest rises from 0.3 to 2.4 s and sinks from 2.9 to 4.5 s.
# The inhale is heard from 0.3 s and the exhale from 2.6 s, 0.3 s before the chest sinks. The exhale is over before the intro opens the
# eyes, which is sleep_left of build_dragon_intro.py before the end of the round (4.96 s). The take enters the exhale 0.40 s and one frame
# late, and its latest_start leaves that frame 0.6 s. The take of a dragon that was hit enters it 1.64 s late, where it stays silent. In Equip the mouth
# starts to open there. In LineBreath the growl fills the stance.
PLACED = {'AM_Dragon_Stand': [('Sleep_Inhale', 0.20), ('Sleep_Exhale', 2.52)], 'AM_Dragon_Equip': [('RollingGrowl', 2.33)], 'AM_Dragon_LineBreath': [('Brace', VOICE_START)]}


def _voice_sound(name):
    return 'Voice/MS_Dragon_Voice_' + name


def _voice_tag(name):
    return VOICE_TAG + ('Idle.' if name in IDLE else '') + name.replace('_', '.')


def _voice_waves(name):
    spec, wave = VOICES[name], 'SW_Dragon_Voice_' + name
    return ['%s_%02d' % (wave, index + 1) for index in range(spec['variants'])] if 'variants' in spec else [wave]


def _voice_sources(names=tuple(VOICES)):
    return [VOICE_SOURCE + wave + '.wav' for name in names for wave in _voice_waves(name)]


async def voice_assets(call_tool, names):
    shared_sources.generated(_voice_sources(names))
    far = EAL.load_asset(hits.SLAM + '/ATT_Dragon_ClawSlam')
    _release(['%s/GC_Dragon_Voice_%s' % (patterns.CUES, name) for name in names])
    for name in names:
        spec, waves = VOICES[name], _voice_waves(name)
        for wave in waves:
            await sfx._import_wave(call_tool, {'folder': AUDIO + '/Voice', 'name': wave, 'source': VOICE_SOURCE + wave + '.wav', 'volume': 1.0, 'loading': hits.LOADING})
        gain = 10 ** ((spec['level'] - spec['wave'] - OUTPUT_DB + VOICE_DB) / 20.0)
        sound = await _metasound(call_tool, _voice_sound(name), {'waves': waves, 'gain': gain, 'pitch': 0.0, 'stray': 0.0 if name == 'Death' else VOICE_STRAY,
                                                                'no_repeats': spec.get('no_repeats', 1)})
        sound.set_editor_property('attenuation_settings', far)
        sfx._save(sound)


def _voice_values(cue, spec):
    cue.set_editor_property('voice', spec['kind'])
    cue.set_editor_property('latest_start_seconds', spec.get('latest_start', 0.0))


def voice_data():
    voices = []
    for name, weight in IDLE.items():
        idle = unreal.BFBossIdleVoice()
        idle.import_text('(Cue=(TagName="%s"),Seconds=%f,Weight=%f)' % (_voice_tag(name), VOICES[name]['seconds'] + VOICE_TAIL, weight))
        voices.append(idle)
    settings = patterns.base.data_asset(unreal.BFBossVoiceSettings, D + '/Data', 'DA_Dragon_Voice')
    settings.set_editor_property('idle_voices', voices)
    gap = unreal.FloatInterval()
    gap.import_text('(Min=%f,Max=%f)' % IDLE_GAP)
    settings.set_editor_property('idle_gap_seconds', gap)
    settings.set_editor_property('settle_seconds', IDLE_SETTLE)
    sfx._save(settings)
    combat = EAL.load_asset(D + '/Data/DA_Dragon_Combat')
    combat.set_editor_property('voice', settings)
    sfx._save(combat)


def jaws(montage, wide):
    """(when the jaws begin to open, when they are shut again) around a moment at which they are wide open."""
    head, jaw = patterns.FIRE_MOUTH['upper_jaw_bone'], patterns.FIRE_MOUTH['lower_jaw_bone']
    ext, world = unreal.AnimPoseExtensions, unreal.AnimPoseSpaces.WORLD
    reference = ext.get_reference_pose(EAL.load_asset(patterns.SKELETON))
    shut = ext.get_bone_pose(reference, head, world).rotation.inversed().multiply(ext.get_bone_pose(reference, jaw, world).rotation)
    track = [(time, math.degrees(pose[head].rotation.inversed().multiply(pose[jaw].rotation).angular_distance(shut)))
             for time, pose in _track(montage, 0.0, montage.get_play_length() - SAMPLE, (head, jaw))]
    middle = min(range(len(track)), key=lambda i: abs(track[i][0] - wide))
    first = middle
    while track[first][1] > JAW_WIDE * track[middle][1]:
        first -= 1
    while first > 0 and track[first - 1][1] < track[first][1]:
        first -= 1
    last = next(time for time, angle in track[middle:] if angle < JAW_SHUT)
    return track[first][0], last


def _shots(montage):
    """When the fireballs leave the mouth."""
    return sorted(LIB.get_anim_notify_event_trigger_time(event) for event in LIB.get_animation_notify_events(montage)
                  if isinstance(event.get_editor_property('notify'), unreal.BFAnimNotify_BossProjectile))


def _flame(montage):
    """When the flame starts."""
    return min(LIB.get_anim_notify_event_trigger_time(event) for event in LIB.get_animation_notify_events(montage)
               if isinstance(event.get_editor_property('notify_state_class'), unreal.BFAnimNotifyState_BossProjectile))


def voice_plan(name):
    """[(start, end, tag)] of the voices of one montage."""
    montage = EAL.load_asset('%s/Montages/%s' % (D, name))
    # (start, the latest end, voice)
    length = montage.get_play_length()
    voices = []
    if name == 'AM_Dragon_Death':
        voices.append((VOICE_START, length, 'Death'))
    if name in WINDUPS:
        voices.append((VOICE_START, length, 'Windup'))
        if name == 'AM_Dragon_RushCombo':
            voices.append((RUSH_SHOUT, length, 'Rush'))
        if name == 'AM_Dragon_DiveSlam':
            voices.append((_segments(montage)[-1][1] + DIVE_SHOUT, length, 'Dive'))
        if name in SWINGS and SWINGS[name][-1] != BITE:
            voices.append((moment(montage, SWINGS[name][-1], _windows(name)[1][-1]) - STRIKE_LEAD, length, 'Strike'))
    voices += [(second, length, voice) for voice, second in PLACED.get(name, [])]
    if name in ROARS:
        voice, wide = ROARS[name]
        opened, shut = jaws(montage, wide)
        voices.append((opened, shut + JAW_RINGS.get(voice, JAW_RING), voice))
    if name in BREATHS:
        voices.append((_flame(montage), length, 'Breath'))
    # The jaws of a shot begin to open before the ball leaves them.
    if name == 'AM_Dragon_RearingFireballs':
        voices += [(jaws(montage, shot + SHOT_WIDE)[0], length, 'Fireball') for shot in _shots(montage)]
    voices.sort()
    nexts = [start - VOICE_APART for start, _, _ in voices[1:]] + [length]
    return [(start, min(start + VOICES[kind]['seconds'] + VOICE_TAIL, end, following), _voice_tag(kind)) for (start, end, kind), following in zip(voices, nexts)]


SPEAKING = list(dict.fromkeys([*WINDUPS, 'AM_Dragon_Death', *PLACED, *ROARS, *BREATHS]))


def check_voices():
    return _check_track(SPEAKING, voice_plan, [_voice_tag(name) for name in VOICES])


def mouths(names=SPEAKING):
    _fill_track(VOICE_TRACK, names, voice_plan)
    return check_voices()


async def voice(call_tool, names=tuple(VOICES)):
    await voice_assets(call_tool, names)
    for name in names:
        _sound_cue('Voice_' + name, _voice_tag(name), _voice_sound(name), 'Head', unreal.BFGameplayCueNotify_BossVoice,
                   lambda cue, spec=VOICES[name]: _voice_values(cue, spec))
        sfx._save(EAL.load_asset('%s/GC_Dragon_Voice_%s' % (patterns.CUES, name)))
    voice_data()
    tags = {_voice_tag(name) for name in names}
    return mouths([montage for montage in SPEAKING if tags & {tag for _, _, tag in voice_plan(montage)}])


# --- The body's own movements (Q-097): the jump off the floor, for which the hind paws push together, and the forepaws that leave the floor
# as the dragon rears up. Montage -> (cue of CUES, the paws, which of the times that a paw leaves the floor).
BODY_TRACK = 'Body'
BODIES = {'AM_Dragon_BackJumpBreath': ('TakeOff', 'Hind', 0), 'AM_Dragon_DiveSlam': ('TakeOff', 'Hind', 0), 'AM_Dragon_RearingFireballs': ('RearUp', 'Fore', 0),
          'AM_Dragon_Equip': ('AwakenRearUp', 'Fore', -1)}


def body_plan(name):
    """[(start, end, tag)] of the body's sound of one montage: its loudest moment falls on the first of the two paws that leaves the floor."""
    kind, paws, which = BODIES[name]
    found = ground.contacts(EAL.load_asset('%s/Montages/%s' % (D, name)))
    start = min(found[paws + side, 'off'][which] for side in ('Left', 'Right')) - CUES[kind]['lead']
    return [(start, start + CUES[kind]['seconds'], CUES[kind]['tag'])]


def check_bodies():
    return _check_track(BODIES, body_plan, [CUES[kind]['tag'] for kind, _, _ in BODIES.values()])


def bodies(names=BODIES):
    _fill_track(BODY_TRACK, names, body_plan)
    return check_bodies()


async def body(call_tool):
    """The body's sounds alone: the waves, the MetaSounds, the cues and their places."""
    names = dict.fromkeys(kind for kind, _, _ in BODIES.values())
    sounds = {CUES[name]['sound']: SOUNDS[CUES[name]['sound']] for name in names}
    shared_sources.generated(_sound_sources(sounds))
    _release(['%s/GC_Dragon_%s' % (patterns.CUES, name) for name in names])
    await assets(call_tool, sounds)
    for name in names:
        _sound_cue(name, CUES[name]['tag'], CUES[name]['sound'], CUES[name]['bone'])
        sfx._save(EAL.load_asset('%s/GC_Dragon_%s' % (patterns.CUES, name)))
    return bodies()


# --- The wings (Q-181). A beat sounds where build_dragon_wind.py finds it: both tips fall fastest against the body.
# A beat is executed once and is not held on by a notify state. Half of the dives leave the section Loop out, and the second beat in the air crosses from
# Start into the next section just as it is loudest: a state would end there, and the one of the same beat in End would start the sound late.
# lead: the loudest moment of the sound. The sounds ride the chest, which lies between the wings.
WING_CUES = {
    'WingBeat': {'tag': 'GameplayCue.Dragon.Wing.Beat', 'sound': 'Body/MS_Dragon_WingBeat', 'lead': 0.424},
    'WingOpen': {'tag': 'GameplayCue.Dragon.Wing.Open', 'sound': 'Body/MS_Dragon_WingOpen', 'lead': 0.462},
}
WING_BONE, WING_TRACK = 'Spine_03', 'Wing'
# In the other montages the wings are silent: the sound of the jump holds the one beat of the back jump, and the awakening stays as it was.
WINGS = ('AM_Dragon_RearingFireballs', 'AM_Dragon_DiveSlam')
# The wings open as the dragon rears up, too slowly for beats(). This is when they are fastest (read from a video of the game, 2026-12-30).
WINGS_OPEN = {'AM_Dragon_RearingFireballs': 1.60}


def _wing_beats(name, montage):
    """Before the fireballs the beat that throws each of them. In the dive every beat in the air but the first, which the sound of the jump holds. The
    wings also fold fast as the dragon lands and gets up, which is no beat."""
    beats = wind.beats(montage)
    if name == 'AM_Dragon_DiveSlam':
        impact = wind._cue(montage, patterns.DIVE_CUE)
        return [time for time in beats if time < impact][1:]
    return [max(time for time in beats if time < shot) for shot in _shots(montage)]


def wing_plan(name):
    """[(start, tag)] of the wings of one montage: the loudest moment of each sound falls on the fastest moment of its beat."""
    moments = [('WingBeat', time) for time in _wing_beats(name, EAL.load_asset('%s/Montages/%s' % (D, name)))]
    if name in WINGS_OPEN:
        moments.append(('WingOpen', WINGS_OPEN[name]))
    return sorted((time - WING_CUES[kind]['lead'], WING_CUES[kind]['tag']) for kind, time in moments)


def wings():
    for name in WINGS:
        montage, wanted = EAL.load_asset('%s/Montages/%s' % (D, name)), wing_plan(name)
        patterns.reset_track(montage, WING_TRACK)
        for start, tag in wanted:
            notify = LIB.add_animation_notify_event(montage, WING_TRACK, start, unreal.BFAnimNotify_GameplayCue)
            notify.set_editor_property('cue_tag', patterns.tag_of(tag))
        EAL.save_asset('%s/Montages/%s' % (D, name), only_if_is_dirty=False)
    return check_wings()


def check_wings():
    """The sounds of the wings that the montages hold. Raises when one does not match its clips."""
    tags, out = [spec['tag'] for spec in WING_CUES.values()], {}
    for name in WINGS:
        held = []
        for event in LIB.get_animation_notify_events(EAL.load_asset('%s/Montages/%s' % (D, name))):
            notify = event.get_editor_property('notify')
            tag = str(notify.get_editor_property('cue_tag').get_editor_property('tag_name')) if isinstance(notify, unreal.BFAnimNotify_GameplayCue) else None
            if tag in tags:
                held.append((LIB.get_anim_notify_event_trigger_time(event), tag))
        wanted = wing_plan(name)
        if len(held) != len(wanted) or any(abs(a[0] - b[0]) > 0.002 or a[1] != b[1] for a, b in zip(sorted(held), wanted)):
            raise RuntimeError('%s holds %s, its clips have %s' % (name, held, wanted))
        out[name] = [(round(start, 3), tag.split('Dragon.')[-1]) for start, tag in sorted(held)]
    return out


def _once_cue(name, tag, sound, particles=''):
    """A cue that is executed once: its sound rings out."""
    def fill(cue):
        effects = unreal.GameplayCueNotify_BurstEffects()
        effects.import_text('(BurstParticles=(%s),BurstSounds=(%s))' % (particles, sound))
        cue.set_editor_property('burst_effects', effects)
    patterns.cue_notify('GC_Dragon_' + name, unreal.GameplayCueNotify_Burst, tag, fill)
    sfx._save(EAL.load_asset('%s/GC_Dragon_%s' % (patterns.CUES, name)))


def wing_cues():
    for name, spec in WING_CUES.items():
        _once_cue(name, spec['tag'], patterns.sound(spec['sound'], WING_BONE))


# --- The fall of the dying dragon (Q-181). The cue is executed once and is not held on by a notify state: that would end with the montage at 7.08 s and cut
# the sound, which rings for 5 s. The sound starts at FALL_START. The body hits 0.37 s into it, as the chest lands (5.73 s), and the neck
# and the head 0.2 s later. The dust is that of build_dragon_death_fx.py: run that script first. It counts from FALL_START and turns with the dragon.
FALL_CUE, FALL_TAG, FALL_TRACK, FALL_START = 'DeathFall', 'GameplayCue.Dragon.DeathFall', 'Fall', 5.36
FALL_BONE, FALL_DUST = 'Spine_03', D + '/FX/NS_Dragon_DeathFallDust'


def fall_cue():
    # Attached, so that a restart finds the dust on the dragon and clears it (ABFBossCharacter::ResetForRetry).
    _once_cue(FALL_CUE, FALL_TAG, patterns.sound('Body/MS_Dragon_DeathFall'), patterns.particle(FALL_DUST, 'Root', True, 'KeepWorld'))


def fall():
    montage = EAL.load_asset(D + '/Montages/AM_Dragon_Death')
    patterns.reset_track(montage, FALL_TRACK)
    notify = LIB.add_animation_notify_event(montage, FALL_TRACK, FALL_START, unreal.BFAnimNotify_GameplayCue)
    notify.set_editor_property('cue_tag', patterns.tag_of(FALL_TAG))
    notify.set_editor_property('floor_bone', FALL_BONE)
    notify.set_editor_property('turn_with_owner', True)
    EAL.save_asset(D + '/Montages/AM_Dragon_Death', only_if_is_dirty=False)
    return FALL_START


async def rest(call_tool):
    """The sounds of Q-181 alone: the waves, the MetaSounds, the cues and their places."""
    # patterns.cues() fills the last two again as well.
    fires = ('Breath', 'FlameSweep', 'BackJumpBreath', 'RushCombo', 'Fireball', 'FireballLaunch', 'FireballExplosion')
    sounds = {path: SOUNDS[path] for path in (*(spec['sound'] for spec in WING_CUES.values()), 'Fire/MS_Dragon_FireballFlight', 'Fire/MS_Dragon_BreathEnd', 'Body/MS_Dragon_DeathFall')}
    shared_sources.generated(_sound_sources(sounds))
    _release(['%s/GC_Dragon_%s' % (patterns.CUES, name) for name in (*WING_CUES, *fires, FALL_CUE)])
    await assets(call_tool, sounds)
    for name in fires[:4]:
        patterns.flame_cue(name)
    patterns.cues()
    wing_cues()
    fall_cue()
    for name in fires:
        sfx._save(EAL.load_asset('%s/GC_Dragon_%s' % (patterns.CUES, name)))
    return {'wings': wings(), 'fall': fall()}


async def tail(call_tool):
    """The sounds of the double tail swipe alone: the waves, the MetaSounds, the cues and their places."""
    names = (TAIL, SWEEP)
    sounds = {CUES[name]['sound']: SOUNDS[CUES[name]['sound']] for name in names}
    shared_sources.generated(_sound_sources(sounds))
    _release(['%s/GC_Dragon_%s' % (patterns.CUES, name) for name in names])
    await assets(call_tool, sounds)
    for name in names:
        _sound_cue(name, CUES[name]['tag'], CUES[name]['sound'], CUES[name]['rides'])
        sfx._save(EAL.load_asset('%s/GC_Dragon_%s' % (patterns.CUES, name)))
    _fill_track(TRACK, [name for name, kinds in SWINGS.items() if TAIL in kinds], plan)
    return check()


async def awakening(call_tool):
    """The sounds of the awakening's steps and of its rearing: the MetaSounds, from waves that are there, the cues and their places."""
    steps, rearing = 'Footstep/MS_Dragon_FootstepAwaken', CUES['AwakenRearUp']
    _release([ground.cue_path('Awaken'), patterns.CUES + '/GC_Dragon_AwakenRearUp'])
    body, far = EAL.load_asset(AUDIO + '/ATT_Dragon_Body'), EAL.load_asset(hits.SLAM + '/ATT_Dragon_ClawSlam')
    concurrency = EAL.load_asset(AUDIO + '/Footstep/SCON_Dragon_Footstep')
    for path in (steps, rearing['sound']):
        await _placed_sound(call_tool, path, SOUNDS[path], far if SOUNDS[path]['far'] else body, concurrency)
    ground.cue('Awaken')
    _sound_cue('AwakenRearUp', rearing['tag'], rearing['sound'], rearing['bone'])
    sfx._save(EAL.load_asset(patterns.CUES + '/GC_Dragon_AwakenRearUp'))
    return {'steps': ground.steps(['Montages/AM_Dragon_Equip']), 'bodies': bodies(['AM_Dragon_Equip'])}


async def build(call_tool):
    shared_sources.generated(_sound_sources() + _voice_sources())
    waves = await assets(call_tool)
    cues()
    return {'waves': waves, 'swings': swings(), 'voices': await voice(call_tool), 'bodies': bodies(), 'wings': wings(), 'fall': fall()}
