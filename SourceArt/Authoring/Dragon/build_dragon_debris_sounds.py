# Builds the sound of the stone debris of the dragon's impacts (Q-158) in Content/_BossFight/Dragon/Audio/Debris: the waves, a MetaSound for each
# impact and its concurrency.
# The cues that throw the debris play it on top of the sound of their impact. They are in build_dragon_slam_fx.py, build_dragon_dive_fx.py,
# build_dragon_landing_fx.py, build_dragon_ground_fx.py and build_dragon_patterns.py. build() runs their cue parts.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   g = {}; exec(open(PATH, encoding='utf-8').read(), g); await g['build'](call_tool)
# Run it again when a speed, an angle or a size of build_dragon_debris_fx.py changes: the delays come from them.
import importlib
import math
import random
import sys

import unreal

HERE = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon'
if HERE not in sys.path:
    sys.path.insert(0, HERE)
import build_dragon_debris_fx as debris
import build_dragon_slam_fx as slam
import build_dragon_sounds as sounds

for module in (sounds, slam, debris):
    importlib.reload(module)
EAL, sfx, hits, patterns = unreal.EditorAssetLibrary, sounds.sfx, sounds.hits, sounds.patterns

FOLDER = sounds.AUDIO + '/Debris'
# Under the generated sources (shared_sources.py).
SOURCE = 'DragonDebrisSounds/'
BUILDER = 'BF_DragonDebrisSound'

# --- The waves of each group that the user chose. The missing numbers are takes that were left out.
WAVES = {'Step': (1, 3, 4, 5, 7), 'Slam': (1, 3, 4, 6, 8), 'BlastCrack': (1, 2, 5), 'BlastFall': (1, 2, 3, 4, 7), 'Dive': (1, 2, 3, 4, 6)}
# The sounds: name -> waves, gain, the debris that falls and its size, None for a sound at the impact itself, concurrency. Turn only the gains for loudness.
# One with 'like' instead of waves is a preset of that MetaSound. Then both choose with the same node, which does not repeat its last waves, so the two
# strikes of a slam and the landing never sound alike in a row. (ESharedStateBehaviorType::SameData would do this without presets, but in 5.9 all waves have
# the same hash, so every array of five waves would share one state, that of the steps too.)
# SW_Dragon_ClawSlam is a stereo wave, which comes out of each channel 3 dB below its volume, and a mono MetaSound comes out 9 dB below its gain
# (recordings of 2026-12-25 and 2026-12-27). So the stone on the claw slam has twice the gain that its share of the impact says.
SOUNDS = {
    'MS_Dragon_DebrisStep': {'waves': 'Step', 'gain': 0.19, 'falls': ('Step', 1.0), 'limit': 'Step'},
    'MS_Dragon_DebrisSlam': {'waves': 'Slam', 'gain': 0.92, 'falls': ('Medium', 1.0), 'limit': 'Impact'},
    'MS_Dragon_DebrisSlamPress': {'like': 'MS_Dragon_DebrisSlam', 'gain': 0.32, 'falls': ('Small', 1.0), 'limit': 'Impact'},
    'MS_Dragon_DebrisLanding': {'like': 'MS_Dragon_DebrisSlam', 'gain': 0.92, 'falls': ('Medium', sounds.landing.DEBRIS_VALUES['Size']), 'limit': 'Impact'},
    'MS_Dragon_DebrisBlastCrack': {'waves': 'BlastCrack', 'gain': 0.64, 'falls': None, 'limit': 'Impact'},
    'MS_Dragon_DebrisBlastFall': {'waves': 'BlastFall', 'gain': 0.51, 'falls': ('Blast', 1.0), 'limit': 'Impact'},
    'MS_Dragon_DebrisDive': {'waves': 'Dive', 'gain': 0.94, 'falls': ('Large', 1.0), 'limit': 'Impact'},
}
# Half tones that each play may stray.
STRAY = 0.3
# The first clear hit of a fall comes this many seconds after the start of its wave. It belongs where this share of the slabs and blocks is down.
FIRST_HIT, FIRST_SHARE = 0.01, 0.1
# name -> how many at once, seconds in which the oldest dies away, attenuation. A sound counts from its impact on, so also while it waits for the fall.
LIMITS = {'Step': (8, 0.15, sounds.AUDIO + '/ATT_Dragon_Body'), 'Impact': (8, 0.25, hits.SLAM + '/ATT_Dragon_ClawSlam')}
# ESharedStateBehaviorType::SameNode
SAME_NODE = '0'
CUES = [patterns.CUES + '/GC_Dragon_' + name for name in ('ClawSlam', 'ClawSlamPress', 'DiveSlam', 'FireballExplosion')] + [patterns.CUES + '/' + sounds.landing.CUE, sounds.ground.cue_path('Heavy')]


def first_down(name, size):
    """Seconds after the impact until FIRST_SHARE of the slabs and blocks is down. The throw is that of _birth() in build_dragon_debris_fx.py."""
    pick, times = random.Random(1), []
    for group, values in debris.CLASSES[name]['Groups'].items():
        if group not in debris.SHADOWS:
            continue
        (slow, fast), (flat, steep) = values['Speed'], values['Up']
        for _ in range(2000 * values['Count']):
            big = pick.random() ** 2.2
            speed = 100.0 * math.sqrt(size) * (slow + (fast - slow) * pick.random() ** 1.5 * (1.0 - 0.55 * big))
            times.append(2.0 * speed * math.sin(math.radians(flat + (steep - flat) * pick.random() ** 0.8)) / debris.GRAVITY - debris.LEAD)
    return sorted(times)[int(FIRST_SHARE * len(times))]


def delay(spec):
    return round(first_down(*spec['falls']) - FIRST_HIT, 2) if spec['falls'] else 0.0


def _wave_names(group):
    return ['SW_Dragon_Debris%s_%02d' % (group, number) for number in WAVES[group]]


def _concurrency(name, count, seconds):
    path = FOLDER + '/SCON_Dragon_Debris' + name
    asset = EAL.load_asset(path) if EAL.does_asset_exist(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        path.rsplit('/', 1)[1], FOLDER, unreal.SoundConcurrency, unreal.SoundConcurrencyFactory())
    settings = asset.get_editor_property('concurrency')
    settings.set_editor_property('max_count', count)
    settings.set_editor_property('resolution_rule', unreal.MaxConcurrentResolutionRule.STOP_OLDEST)
    settings.set_editor_property('voice_steal_release_time', seconds)
    asset.set_editor_property('concurrency', settings)
    sfx._save(asset)
    return asset


async def _metasound(call_tool, name, spec):
    """As in build_dragon_sounds.py, with a delay before the wave: a cue has no delay of its own for a sound."""
    path = FOLDER + '/' + name
    if EAL.does_asset_exist(path):
        if not EAL.delete_asset(path):
            raise RuntimeError('could not delete ' + path)
        unreal.SystemLibrary.collect_garbage()
    call = lambda tool, **kwargs: call_tool(sfx.TOOLS + tool, builderName=BUILDER, **kwargs)
    if 'like' in spec:
        await call_tool(sfx.TOOLS + 'CreateSourcePresetBuilder', presetName=BUILDER, referencedSourcePath=FOLDER + '/' + spec['like'])
    else:
        await _graph(call, _wave_names(spec['waves']))
    sfx._check(await call('SetDefaults', defaults=[{'node': '', 'pin': 'Delay', 'value': str(delay(spec))}, {'node': '', 'pin': 'Gain', 'value': str(spec['gain'])}]), 'SetDefaults')
    built = await call('BuildToAsset', assetName=name, packagePath=FOLDER, author='BossFight')
    sound = EAL.load_asset(path)
    if not sound:
        raise RuntimeError('MetaSound not built: %s' % built)
    return sound


async def _graph(call, waves):
    await call('CreateSourceBuilder', outputFormat='Mono', bIsOneShot=True)
    sfx._check(await call('AddGraphInputs', inputs=[
        {'name': 'Waves', 'dataType': 'WaveAsset:Array'}, {'name': 'Delay', 'dataType': 'Time'}, {'name': 'Gain', 'dataType': 'Float'}]), 'AddGraphInputs')
    added = sfx._check(await call('AddNodes', nodes=[{'className': class_name} for class_name in (
        {'namespace': 'UE', 'name': 'Trigger Delay', 'variant': ''}, {'namespace': 'UE', 'name': 'RandomFloat', 'variant': ''}, sfx.RANDOM_GET,
        {'namespace': 'UE', 'name': 'Wave Player', 'variant': 'Mono'}, {'namespace': 'AudioMixer', 'name': 'Audio Mixer (Mono, 2)', 'variant': ''})]), 'AddNodes')
    late, pitch, wave, player, mixer = [node['ref'] for node in added['nodes']]
    sfx._check(await call('Connect', connections=[
        {'fromNode': sfx.ON_PLAY, 'toNode': late, 'toPin': 'In'},
        {'fromNode': 'Delay', 'toNode': late, 'toPin': 'Delay Time'},
        {'fromNode': late, 'fromPin': 'Out', 'toNode': pitch, 'toPin': 'Next'},
        {'fromNode': pitch, 'fromPin': 'On Next', 'toNode': wave, 'toPin': 'Next'},
        {'fromNode': pitch, 'fromPin': 'Value', 'toNode': player, 'toPin': 'Pitch Shift'},
        {'fromNode': 'Waves', 'toNode': wave, 'toPin': 'In Array'},
        {'fromNode': wave, 'fromPin': 'On Next', 'toNode': player, 'toPin': 'Play'},
        {'fromNode': wave, 'fromPin': 'Value', 'toNode': player, 'toPin': 'Wave Asset'},
        {'fromNode': player, 'fromPin': 'Out Mono', 'toNode': mixer, 'toPin': 'In 0'},
        {'fromNode': 'Gain', 'toNode': mixer, 'toPin': 'Gain 0'},
        {'fromNode': mixer, 'fromPin': 'Out', 'toNode': sfx.AUDIO_OUT % 'Mono' + ':0'},
        {'fromNode': player, 'fromPin': 'On Finished', 'toNode': sfx.ON_FINISHED}]), 'Connect')
    sfx._check(await call('SetDefaults', defaults=[
        {'node': '', 'pin': 'Waves', 'value': '[%s]' % ', '.join('"%s/%s.%s"' % (FOLDER, one, one) for one in waves)},
        {'node': pitch, 'pin': 'Min', 'value': str(-STRAY)}, {'node': pitch, 'pin': 'Max', 'value': str(STRAY)},
        {'node': wave, 'pin': 'Enable Shared State', 'value': 'true'}, {'node': wave, 'pin': 'Shared State Behavior', 'value': SAME_NODE},
        # The engine keeps at most this many of the last choices away.
        {'node': wave, 'pin': 'No Repeats', 'value': str(len(waves) // 2)}]), 'SetDefaults')
    await call('LayoutGraph')


async def assets(call_tool):
    """The waves and the MetaSounds. Afterwards the cues that play them have to be filled again."""
    waves = sum((_wave_names(group) for group in WAVES), [])
    sounds.shared_sources.generated([SOURCE + name + '.wav' for name in waves])
    limits = {name: (_concurrency(name, count, seconds), EAL.load_asset(attenuation)) for name, (count, seconds, attenuation) in LIMITS.items()}
    sounds._release(CUES)
    for name in waves:
        await sfx._import_wave(call_tool, {'folder': FOLDER, 'name': name, 'source': SOURCE + name + '.wav', 'volume': 1.0, 'loading': hits.LOADING})
    for name, spec in SOUNDS.items():
        sound = await _metasound(call_tool, name, spec)
        concurrency, attenuation = limits[spec['limit']]
        sound.set_editor_property('attenuation_settings', attenuation)
        sound.set_editor_property('concurrency_set', [concurrency])
        sfx._save(sound)
    return {name: delay(spec) for name, spec in SOUNDS.items()}


def cues():
    for strike in slam.STRIKES:
        slam.cue(strike)
    sounds.dive.cue()
    sounds.landing.cue()
    sounds.ground.cue('Heavy')
    patterns.cues()
    # cue_notify() does not save.
    sfx._save(EAL.load_asset(patterns.CUES + '/GC_Dragon_FireballExplosion'))


async def build(call_tool):
    delays = await assets(call_tool)
    cues()
    return delays
