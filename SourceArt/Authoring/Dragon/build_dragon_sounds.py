# Builds the sounds of the dragon's steps and attacks (spec Q-091):
# - Content/_BossFight/Dragon/Audio: the waves of SourceArt/Generated/DragonSounds, the MetaSounds that play them, their attenuation and concurrency.
# - Dragon/Cues: the cues of a forepaw's swipe, a swing of the tail and a bite, and their notifies on the montages. The notifies have a track of
#   their own, so build_dragon_patterns_phase1.py, which clears the track Cue, leaves them alone.
# - The cues that show the steps, the fire and the landings play sounds too. The scripts of those cues put the sounds in with the effects:
#   build_dragon_ground_fx.py, build_dragon_patterns_phase1.py, build_dragon_landing_fx.py and build_dragon_dive_fx.py. build() runs their cue parts.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); await g['build'](call_tool)
# After a clip changes, run g['swings'](): it measures the clips again. g['check']() only compares the montages with the clips.
import importlib
import sys

import unreal

HERE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring'
for folder in (HERE + '/Dragon', HERE + '/HitSounds'):
    if folder not in sys.path:
        sys.path.insert(0, folder)
import build_dragon_dive_fx as dive
import build_dragon_ground_fx as ground
import build_hit_sounds as hits

for module in (dive, ground, hits):
    importlib.reload(module)
landing, patterns, sfx = ground.landing, ground.patterns, hits.sfx
EAL, LIB, D = unreal.EditorAssetLibrary, unreal.AnimationLibrary, patterns.D

AUDIO = D + '/Audio'
SOURCE = 'SourceArt/Generated/DragonSounds/'
BUILDER = 'BF_DragonSound'

# --- The sounds: name -> waves, gain, pitch in half tones, how far each play may stray from it, attenuation. The gains are the only thing to turn
# for loudness (GAIN_DB turns all of them). The heavy step is the light one, lower and louder.
GAIN_DB = 0.0
STEPS = ['SW_Dragon_Footstep_%02d' % i for i in range(1, 6)]
CLAWS = ['SW_Dragon_ClawSwing_%02d' % i for i in range(1, 5)]
SOUNDS = {
    'Footstep/MS_Dragon_FootstepLight': {'waves': STEPS, 'gain': 0.19, 'pitch': 0.0, 'stray': 0.3, 'far': False},
    'Footstep/MS_Dragon_FootstepHeavy': {'waves': STEPS, 'gain': 0.30, 'pitch': -2.0, 'stray': 0.3, 'far': False},
    'Swing/MS_Dragon_ClawSwing': {'waves': CLAWS, 'gain': 0.46, 'pitch': 0.0, 'stray': 0.3, 'far': True},
    # Its loudest moment comes a second after its start, so a larger change of pitch would move it off the tail.
    'Swing/MS_Dragon_TailSwing': {'waves': ['SW_Dragon_TailSwing'], 'gain': 0.62, 'pitch': 0.0, 'stray': 0.3, 'far': True},
    'Swing/MS_Dragon_Bite': {'waves': ['SW_Dragon_Bite'], 'gain': 0.62, 'pitch': 0.0, 'stray': 0.7, 'far': True},
    'Fire/MS_Dragon_Breath': {'waves': ['SW_Dragon_Breath'], 'gain': 0.85, 'pitch': 0.0, 'stray': 0.3, 'far': False, 'loop': (66240, 119040)},
    'Fire/MS_Dragon_FireballLaunch': {'waves': ['SW_Dragon_FireballLaunch'], 'gain': 0.40, 'pitch': 0.0, 'stray': 0.7, 'far': True},
    'Fire/MS_Dragon_FireballExplosion': {'waves': ['SW_Dragon_FireballExplosion'], 'gain': 0.60, 'pitch': 0.0, 'stray': 0.7, 'far': True},
    'Slam/MS_Dragon_DiveSlam': {'waves': ['SW_Dragon_DiveSlam'], 'gain': 1.15, 'pitch': 0.0, 'stray': 0.5, 'far': True},
}
# (full volume up to here, then fading over this distance), cm from the camera. At 30 m a step and the breath are 5 dB down and still heard. What
# is 'far' carries as far as the claw slam does (ATT_Dragon_ClawSlam): it warns from far away, or it rides a limb whose way to the camera
# changes by metres during the swing.
BODY_DISTANCE = (1200.0, 4000.0)
# A walk or a turn sets paws down 0.1 to 0.3 s apart, and a step rings for 0.8 s. A fifth step ends the oldest one, which is only its tail by then.
MAX_STEPS, STEAL_SECONDS = 4, 0.08

# --- The cues of this script: tag, sound, the bone whose speed counts and that the sound rides, and how long the notify lasts. The sound of the
# tail rides its root: the rest sweeps from side to side past the camera, and the panning would weigh more than the swing itself. The loudest moment of a sound (LEAD, printed by
# make_waves.py) falls on the fastest moment of the swing, or on the jaws shutting. The sound ends with the notify, so an attack that is cut
# short takes its sound away. FADE is the time it takes for that.
FADE = 0.12
CUES = {
    'ClawSwingLeft': {'tag': 'GameplayCue.Dragon.Swing.ForeLeft', 'sound': 'Swing/MS_Dragon_ClawSwing', 'bone': 'MetaCarpals_l', 'lead': 0.285, 'seconds': 0.68},
    'ClawSwingRight': {'tag': 'GameplayCue.Dragon.Swing.ForeRight', 'sound': 'Swing/MS_Dragon_ClawSwing', 'bone': 'MetaCarpals_r', 'lead': 0.285, 'seconds': 0.68},
    'TailSwing': {'tag': 'GameplayCue.Dragon.Swing.Tail', 'sound': 'Swing/MS_Dragon_TailSwing', 'bone': 'Tail_07', 'rides': 'Tail_02', 'lead': 1.005, 'seconds': 1.2},
    'Bite': {'tag': 'GameplayCue.Dragon.Bite', 'sound': 'Swing/MS_Dragon_Bite', 'bone': 'Head', 'lead': 0.17, 'seconds': 0.85},
}
TRACK = 'Swing'
# The sound of every hit window of an attack that swings or bites, in the order of time. The slams, the landings and the fire have cues of their own.
LEFT, RIGHT, TAIL, BITE = 'ClawSwingLeft', 'ClawSwingRight', 'TailSwing', 'Bite'
SWINGS = {
    'AM_Dragon_RightClawSwipe': [RIGHT], 'AM_Dragon_LeftClawSwipe': [LEFT], 'AM_Dragon_TurnRightClawSwipe': [RIGHT], 'AM_Dragon_TurnLeftClawSwipe': [LEFT],
    'AM_Dragon_RightClawAndBiteCombo': [RIGHT, BITE], 'AM_Dragon_RushCombo': [RIGHT, LEFT, RIGHT], 'AM_Dragon_TailSwipeDouble': [TAIL, TAIL],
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


def _release():
    """A cue that holds a MetaSound keeps its name in use, and the new one could not be made. The cue parts of the scripts fill the cues again."""
    names = ['%s/GC_Dragon_%s' % (patterns.CUES, name) for name in ('Breath', 'FlameSweep', 'BackJumpBreath', 'RushCombo', 'FireballLaunch', 'FireballExplosion', 'DiveSlam', *CUES)]
    for path in names + [ground.FOLDER + '/GC_Dragon_Footfall' + strength for strength in ground.TAGS]:
        if not EAL.does_asset_exist(path):
            continue
        blueprint = EAL.load_asset(path)
        cue = unreal.get_default_object(blueprint.generated_class())
        if isinstance(cue, unreal.GameplayCueNotify_Burst):
            cue.set_editor_property('burst_effects', unreal.GameplayCueNotify_BurstEffects())
        else:
            cue.set_editor_property('application_effects', unreal.GameplayCueNotify_BurstEffects())
            cue.set_editor_property('looping_effects', unreal.GameplayCueNotify_LoopingEffects())
        unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)


async def _metasound(call_tool, path, spec):
    folder, name = (AUDIO + '/' + path).rsplit('/', 1)
    if EAL.does_asset_exist(folder + '/' + name):
        if not EAL.delete_asset(folder + '/' + name):
            raise RuntimeError('could not delete ' + path)
        unreal.SystemLibrary.collect_garbage()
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


async def assets(call_tool):
    """The waves and the MetaSounds. Afterwards the cues have to be filled again."""
    body, far = hits._attenuation('ATT_Dragon_Body', AUDIO, BODY_DISTANCE), EAL.load_asset(hits.SLAM + '/ATT_Dragon_ClawSlam')
    concurrency = _concurrency()
    _release()
    waves = {(path.rsplit('/', 1)[0], wave): spec['gain'] for path, spec in SOUNDS.items() for wave in spec['waves']}
    for (folder, wave) in waves:
        # The MetaSound carries the volume: a wave player ignores that of the wave.
        await sfx._import_wave(call_tool, {'folder': AUDIO + '/' + folder, 'name': wave, 'source': SOURCE + wave + '.wav', 'volume': 1.0, 'loading': hits.LOADING})
    for path, spec in SOUNDS.items():
        sound = await _metasound(call_tool, path, spec)
        sound.set_editor_property('attenuation_settings', far if spec['far'] else body)
        if path.startswith('Footstep/'):
            sound.set_editor_property('concurrency_set', [concurrency])
        sfx._save(sound)
    return len(waves)


# --- The cues.
def cues():
    def fill(spec):
        def apply(cue):
            effects = unreal.GameplayCueNotify_LoopingEffects()
            effects.import_text('(LoopingSounds=(%s))' % patterns.sound(spec['sound'], spec.get('rides', spec['bone']), FADE))
            cue.set_editor_property('looping_effects', effects)
        return apply
    for name, spec in CUES.items():
        patterns.cue_notify('GC_Dragon_' + name, unreal.BFGameplayCueNotify_Looping, spec['tag'], fill(spec))
    for strength in ground.TAGS:
        ground.cue(strength)
    for name in ('Breath', 'FlameSweep', 'BackJumpBreath', 'RushCombo'):
        patterns.flame_cue(name)
    patterns.cues()
    landing.cue()
    dive.cue()
    # cue_notify() does not save.
    for name in (*CUES, 'Breath', 'FlameSweep', 'BackJumpBreath', 'RushCombo', 'FireballLaunch', 'FireballExplosion'):
        sfx._save(EAL.load_asset('%s/GC_Dragon_%s' % (patterns.CUES, name)))


# --- The places in the montages, measured on the clips.
def _track(montage, start, end, bones):
    """[(time, {bone: transform})] of the montage between two times, in the space of the mesh with the root motion."""
    ext, options, world = unreal.AnimPoseExtensions, unreal.AnimPoseEvaluationOptions(), unreal.AnimPoseSpaces.WORLD
    segments = [[segment.get_editor_property(name) for name in ('anim_reference', 'start_pos', 'anim_start_time', 'anim_end_time', 'anim_play_rate')]
                for segment in montage.get_editor_property('slot_anim_tracks')[0].get_editor_property('anim_track').get_editor_property('anim_segments')]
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


def plan(name):
    """[(start, end, tag)] of the notifies of one montage."""
    montage = EAL.load_asset('%s/Montages/%s' % (D, name))
    windows = sorted((LIB.get_anim_notify_event_trigger_time(event), LIB.get_anim_notify_event_trigger_time(event) + LIB.get_anim_notify_event_duration(event))
                     for event in LIB.get_animation_notify_events(montage) if isinstance(event.get_editor_property('notify_state_class'), unreal.BFAnimNotifyState_HitWindow))
    if len(windows) != len(SWINGS[name]):
        raise RuntimeError('%s has %d hit windows' % (name, len(windows)))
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


def _held(name):
    out, tags = [], [spec['tag'] for spec in CUES.values()]
    for event in LIB.get_animation_notify_events(EAL.load_asset('%s/Montages/%s' % (D, name))):
        state = event.get_editor_property('notify_state_class')
        tag = str(state.get_editor_property('cue_tag').get_editor_property('tag_name')) if isinstance(state, unreal.BFAnimNotifyState_GameplayCue) else None
        if tag in tags:
            start = LIB.get_anim_notify_event_trigger_time(event)
            out.append((start, start + LIB.get_anim_notify_event_duration(event), tag))
    return sorted(out)


def check():
    """The swings that every montage holds. Raises when one does not match its clips."""
    out = {}
    for name in SWINGS:
        held, wanted = _held(name), plan(name)
        if len(held) != len(wanted) or any(abs(a[0] - b[0]) > 0.002 or abs(a[1] - b[1]) > 0.002 or a[2] != b[2] for a, b in zip(held, wanted)):
            raise RuntimeError('%s holds %s, its clips have %s' % (name, held, wanted))
        out[name] = [(round(start, 3), round(end, 3), tag.split('Dragon.')[-1]) for start, end, tag in held]
    return out


def swings():
    for name in SWINGS:
        montage, wanted = EAL.load_asset('%s/Montages/%s' % (D, name)), plan(name)
        patterns.reset_track(montage, TRACK)
        for start, end, tag in wanted:
            state = LIB.add_animation_notify_state_event(montage, TRACK, start, end - start, unreal.BFAnimNotifyState_GameplayCue)
            state.set_editor_property('cue_tag', patterns.tag_of(tag))
        EAL.save_asset('%s/Montages/%s' % (D, name), only_if_is_dirty=False)
    return check()


async def build(call_tool):
    waves = await assets(call_tool)
    cues()
    return {'waves': waves, 'swings': swings()}
