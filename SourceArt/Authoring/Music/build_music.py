# Builds the music: SW_Music_Battle and DA_BattleMusic for the fight (Q-082 and Q-092), SW_Music_Title and DA_TitleMusic for the title
# screen (Q-084), and the MetaSound MS_Music that plays and loops either. Points BP_GameMode and BP_TitleHUD at their data assets.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/Music/build_music.py', encoding='utf-8').read())
#   result = await build_music(call_tool)
# For one track without the MetaSound: result = await build_track(call_tool, TITLE)
# For the sound class alone: result = set_class()
# The waves are the files the user picked, unchanged.
# MS_Music knows no track: UBFMusicComponent passes the wave, the loop and the gain from the data asset, so another track needs only another
# entry like BATTLE and TITLE. The graph changes the gain itself, on the audio render thread. An audio component's own fade stands still while
# a map loads, and after the load it jumps by the length of the first frame.
# The generic helpers come from build_result_screen.py, which defines only constants and functions when it is run.
import asyncio
import importlib
import sys

import unreal

AUTHORING = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring'
if AUTHORING not in sys.path:
    sys.path.insert(0, AUTHORING)
import shared_sources

importlib.reload(shared_sources)

_RESULT_SCRIPT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/UI/build_result_screen.py'
_HELPERS = {}
exec(open(_RESULT_SCRIPT, encoding='utf-8').read(), _HELPERS)
_set = _HELPERS['_set']
_get = _HELPERS['_get']

FOLDER = '/Game/_BossFight/Shared/Music'
SOUND = 'MS_Music'
# Tells the music from every other sound, which has no class of its own (Q-095). The sound switches of BossFightTuning load it by its path.
CLASS = 'SC_Music'
DEFAULT_CLASS = '/Engine/EngineSounds/Master'
# The whole wave stays in memory, compressed, so neither the start nor the jump back to the loop start waits for the disk.
LOADING = unreal.SoundWaveLoadingBehavior.FORCE_INLINE
SAMPLE_RATE = 48000
# Above the effects, so a full mixer drops one of those and not the music, which nothing would start again.
PRIORITY = 100.0


def _loop(start_sample, end_sample):
    # The last sample of each file equals the one before start_sample: the end of the file blends into what comes before the loop. The wave
    # player stops one sample before the end of the file (it works out the loop's end from seconds in single precision), so the loop starts
    # one sample early and loses nothing. Half a sample more keeps the rounding down on that sample.
    return {'LoopStartSeconds': (start_sample - 1 + 0.5) / SAMPLE_RATE, 'LoopSeconds': (end_sample - start_sample + 0.5) / SAMPLE_RATE}


# source: under the generated sources (shared_sources.py).
BATTLE = {
    'source': 'BattleMusic/SW_Music_Battle.wav', 'wave': 'SW_Music_Battle', 'settings': 'DA_BattleMusic',
    'owner': '/Game/_BossFight/Player/BP_GameMode', 'component': 'BattleMusic',
    'values': {
        **_loop(83246, 7735817),
        # The user picked 4 dB over the 0.143 of Q-092 on 2027-01-01, from videos of 0, +4 and +7 dB (Q-184): the fight's sounds had grown
        # louder since. The rest is Q-082's.
        'Volume': 0.227,
        'PausedShare': 0.3,
        'FadeInSeconds': 0.0,
        'PauseFadeSeconds': 0.3,
        'VictoryFadeSeconds': 2.0,
        # The death banner's sound comes 1.0 s after the death (DA_ResultScreen), and the music has to be gone by then.
        'DeathFadeSeconds': 0.8,
        # As long as the screen stays black at a restart, and as the wait before the title's map loads, where the title's own music starts.
        # BossFight.Music.EndsInTime checks it.
        'LeaveFadeSeconds': _HELPERS['OPENING_BLACK_SECONDS'],
    },
}
TITLE = {
    'source': 'TitleMusic/SW_Music_Title.wav', 'wave': 'SW_Music_Title', 'settings': 'DA_TitleMusic',
    'owner': '/Game/_BossFight/UI/Title/BP_TitleHUD', 'component': 'TitleMusic',
    # The title has no pause, victory or death.
    'values': {
        **_loop(144000, 2448000),
        # Sounds as loud as the battle music (Q-104), so it rose by the same 4 dB from 0.204 on 2027-01-01 (Q-184).
        'Volume': 0.323,
        # The user picked it over 1.5 and 0.1 (Q-104): the music is up when the screen is, which clears in 0.6 s.
        'FadeInSeconds': 0.5,
        # As long as the title's screen closes to black (Q-104). BossFight.Music.EndsInTime checks that it is over before the fight shows.
        'LeaveFadeSeconds': _HELPERS['CLOSING_FADE_SECONDS'],
    },
}

BUILDER = 'BF_Music'
AUTHOR = 'BossFight'
TOOLS = 'MetaSoundToolset.MetaSoundAuthoringToolset.'
INPUTS = [{'name': 'Wave', 'dataType': 'WaveAsset'},
          {'name': 'LoopStart', 'dataType': 'Time', 'default': '0.0'},
          {'name': 'LoopLength', 'dataType': 'Time', 'default': '-1.0'},
          {'name': 'FadeInSeconds', 'dataType': 'Time', 'default': '0.0'},
          {'name': 'Gain', 'dataType': 'Float', 'default': '1.0'},
          {'name': 'GainSeconds', 'dataType': 'Time', 'default': '0.1'}]
WAVE_PLAYER = {'namespace': 'UE', 'name': 'Wave Player', 'variant': 'Stereo'}
INTERP_TO = {'namespace': 'UE', 'name': 'InterpTo', 'variant': 'Audio'}
# Rises from silence to one as the sound starts, and stays there: nothing triggers its release.
FADE_IN = {'namespace': 'ADSR Envelope', 'name': 'ADSR Envelope', 'variant': 'Float'}
MULTIPLY = {'namespace': 'UE', 'name': 'Multiply', 'variant': 'Float'}
# Its gains glide over each block. The smallest one has two inputs.
MIXER = {'namespace': 'AudioMixer', 'name': 'Audio Mixer (Stereo, 2)', 'variant': ''}


def _save(asset):
    if not unreal.EditorLoadingAndSavingUtils.save_packages([asset.get_outermost()], False):
        raise RuntimeError('could not save ' + asset.get_path_name())


def _check(report, step):
    if not report['bOk']:
        raise RuntimeError('%s failed: %s' % (step, report['errors']))
    return report


async def _import_wave(call_tool, track):
    source = shared_sources.generated([track['source']])[0]
    await call_tool('EditorToolset.SoundWaveToolset.ImportFile', folderPath=FOLDER, assetName=track['wave'], sourceFile=source, bReplaceExisting=True, bSave=False)
    wave = unreal.load_asset(FOLDER + '/' + track['wave'])
    wave.set_editor_property('loading_behavior', LOADING)
    _save(wave)
    return wave


def _build_class():
    sound_class = unreal.load_asset(FOLDER + '/' + CLASS)
    if not sound_class:
        sound_class = unreal.AssetToolsHelpers.get_asset_tools().create_asset(CLASS, FOLDER, unreal.SoundClass, unreal.SoundClassFactory())
    # The music sounds as it does in the engine's default class, which a new class differs from.
    sound_class.set_editor_property('properties', unreal.load_asset(DEFAULT_CLASS).get_editor_property('properties'))
    _save(sound_class)
    return sound_class


def set_class():
    sound = unreal.load_asset(FOLDER + '/' + SOUND)
    sound.set_editor_property('sound_class_object', _build_class())
    _save(sound)
    return sound.get_editor_property('sound_class_object').get_path_name()


async def _build_metasound(call_tool):
    path = FOLDER + '/' + SOUND
    if unreal.EditorAssetLibrary.does_asset_exist(path) and not unreal.EditorAssetLibrary.delete_asset(path):
        raise RuntimeError('could not delete ' + path)
    # The deleted sound keeps its name until the garbage collection, and the new one could not be made.
    unreal.SystemLibrary.collect_garbage()
    await asyncio.sleep(0.5)
    await call_tool(TOOLS + 'CreateSourceBuilder', builderName=BUILDER, outputFormat='Stereo', bIsOneShot=False)
    _check(await call_tool(TOOLS + 'AddGraphInputs', builderName=BUILDER, inputs=INPUTS), 'AddGraphInputs')
    added = _check(await call_tool(TOOLS + 'AddNodes', builderName=BUILDER, nodes=[{'className': WAVE_PLAYER}, {'className': INTERP_TO}, {'className': MIXER}, {'className': FADE_IN}, {'className': MULTIPLY}]), 'AddNodes')
    player, gain, mixer, fade_in, multiply = [node['ref'] for node in added['nodes']]
    _check(await call_tool(TOOLS + 'SetDefaults', builderName=BUILDER, defaults=[{'node': player, 'pin': 'Loop', 'value': 'true'}, {'node': fade_in, 'pin': 'Decay Time', 'value': '0.0'},
                                                                             {'node': fade_in, 'pin': 'Sustain Level', 'value': '1.0'}]), 'SetDefaults')
    edges = [
        {'fromNode': 'UE.Source.OnPlay', 'toNode': player, 'toPin': 'Play'},
        {'fromNode': 'Wave', 'toNode': player, 'toPin': 'Wave Asset'},
        {'fromNode': 'LoopStart', 'toNode': player, 'toPin': 'Loop Start'},
        {'fromNode': 'LoopLength', 'toNode': player, 'toPin': 'Loop Duration'},
        {'fromNode': 'Gain', 'toNode': gain, 'toPin': 'Target'},
        {'fromNode': 'GainSeconds', 'toNode': gain, 'toPin': 'Interp Time'},
        {'fromNode': 'UE.Source.OnPlay', 'toNode': fade_in, 'toPin': 'Trigger Attack'},
        {'fromNode': 'FadeInSeconds', 'toNode': fade_in, 'toPin': 'Attack Time'},
        {'fromNode': gain, 'fromPin': 'Value', 'toNode': multiply, 'toPin': 'PrimaryOperand'},
        {'fromNode': fade_in, 'fromPin': 'Out Envelope', 'toNode': multiply, 'toPin': 'AdditionalOperands'},
        {'fromNode': multiply, 'fromPin': 'Out', 'toNode': mixer, 'toPin': 'Gain 0'},
        {'fromNode': player, 'fromPin': 'Out Left', 'toNode': mixer, 'toPin': 'In 0 L'},
        {'fromNode': player, 'fromPin': 'Out Right', 'toNode': mixer, 'toPin': 'In 0 R'},
        {'fromNode': mixer, 'fromPin': 'Out L', 'toNode': 'UE.OutputFormat.Stereo.Audio:0'},
        {'fromNode': mixer, 'fromPin': 'Out R', 'toNode': 'UE.OutputFormat.Stereo.Audio:1'},
    ]
    _check(await call_tool(TOOLS + 'Connect', builderName=BUILDER, connections=edges), 'Connect')
    _check(await call_tool(TOOLS + 'LayoutGraph', builderName=BUILDER), 'LayoutGraph')
    await call_tool(TOOLS + 'BuildToAsset', builderName=BUILDER, assetName=SOUND, packagePath=FOLDER, author=AUTHOR)
    sound = unreal.load_asset(path)
    sound.set_editor_property('priority', PRIORITY)
    _save(sound)
    set_class()
    return sound


async def build_settings(call_tool, track):
    settings = unreal.load_asset(FOLDER + '/' + track['settings'])
    if not settings:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.BFMusicSettings)
        settings = unreal.AssetToolsHelpers.get_asset_tools().create_asset(track['settings'], FOLDER, unreal.BFMusicSettings, factory)
    values = {'Sound': {'refPath': '%s/%s.%s' % (FOLDER, SOUND, SOUND)}, 'Wave': {'refPath': '%s/%s.%s' % (FOLDER, track['wave'], track['wave'])},
              **track['values']}
    await _set(call_tool, settings.get_path_name(), values)
    _save(settings)
    return await _get(call_tool, settings.get_path_name(), list(values))


async def _set_owner(call_tool, track):
    name = track['owner'].rsplit('/', 1)[1]
    component = '%s.Default__%s_C:%s' % (track['owner'], name, track['component'])
    owner = unreal.load_asset(track['owner'])
    settings = '%s/%s.%s' % (FOLDER, track['settings'], track['settings'])
    if (await _get(call_tool, component, ['Settings']))['Settings'] != {'refPath': settings}:
        await _set(call_tool, component, {'Settings': {'refPath': settings}})
        _save(owner)
    return await _get(call_tool, component, ['Settings'])


async def build_track(call_tool, track):
    wave = await _import_wave(call_tool, track)
    return {'wave': wave.get_path_name(), 'seconds': wave.get_editor_property('duration'), 'settings': await build_settings(call_tool, track),
            'owner': await _set_owner(call_tool, track)}


async def build_music(call_tool):
    shared_sources.generated([track['source'] for track in (BATTLE, TITLE)])
    sound = await _build_metasound(call_tool)
    return {'sound': sound.get_path_name(), 'battle': await build_track(call_tool, BATTLE), 'title': await build_track(call_tool, TITLE)}
