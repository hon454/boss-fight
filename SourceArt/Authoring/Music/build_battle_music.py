# Builds the battle music (spec Q-082): SW_Music_Battle, the MetaSound MS_Music that plays and loops it, and DA_BattleMusic, and points
# BP_GameMode at the data asset.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/Music/build_battle_music.py', encoding='utf-8').read())
#   result = await build_battle_music(call_tool)
# To make only the wave and the MetaSound: result = await build_music_sound(call_tool)
# The wave is the file the user picked on 2026-12-25, unchanged, see SourceArt/Generated/BattleMusic/README.md.
# MS_Music knows no track: UBFBattleMusicComponent passes the wave, the loop and the gain from the data asset, so another track needs only
# another data asset. The graph changes the gain itself, on the audio render thread. An audio component's own fade stands still while a map loads.
# The generic helpers come from build_result_screen.py, which defines only constants and functions when it is run.
import asyncio

import unreal

_RESULT_SCRIPT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/UI/build_result_screen.py'
_HELPERS = {}
exec(open(_RESULT_SCRIPT, encoding='utf-8').read(), _HELPERS)
_set = _HELPERS['_set']
_get = _HELPERS['_get']

FOLDER = '/Game/_BossFight/Shared/Music'
SOURCE_FOLDER = 'SourceArt/Generated/BattleMusic/'
WAVE = 'SW_Music_Battle'
SOUND = 'MS_Music'
SETTINGS = 'DA_BattleMusic'
GAME_MODE = '/Game/_BossFight/Player/BP_GameMode'
# The whole wave stays in memory, compressed, so neither the start nor the jump back to the loop start waits for the disk.
LOADING = unreal.SoundWaveLoadingBehavior.FORCE_INLINE

SAMPLE_RATE = 48000
# loop.py joined the file's last sample to sample 4750144: the end of the file blends into what comes before that one. The wave player stops one
# sample before the end of the file (it works out the loop's end from seconds in single precision), and the last sample equals sample 4750143, so
# the loop starts there and loses nothing. Half a sample more keeps the rounding down on that sample.
LOOP_START_SAMPLE = 4750143
LOOP_SAMPLES = 8436660 - 4750144
LOOP_START_SECONDS = (LOOP_START_SAMPLE + 0.5) / SAMPLE_RATE
LOOP_SECONDS = (LOOP_SAMPLES + 0.5) / SAMPLE_RATE
# Above the effects, so a full mixer drops one of those and not the music, which nothing would start again.
PRIORITY = 100.0

# Spec Q-082's values. The volume is the middle one of the three the user judges; the measurement is in SourceArt/Generated/BattleMusic/README.md.
VOLUME = 0.12
PAUSED_SHARE = 0.3
PAUSE_FADE_SECONDS = 0.3
VICTORY_FADE_SECONDS = 2.0
# The spec proposed 2.0, but the death banner's sound comes 1.0 s after the death (DA_ResultScreen), and AC3 wants the music gone by then.
DEATH_FADE_SECONDS = 0.8
# As long as the screen stays black at a restart. The way to the title waits as long before the map loads (ABFMenuHUD::OpenMapDelaySeconds), and
# the load cuts a longer fade, so do not raise this alone. BossFight.Music.EndsInTime checks it.
LEAVE_FADE_SECONDS = _HELPERS['OPENING_BLACK_SECONDS']

BUILDER = 'BF_Music'
AUTHOR = 'BossFight'
TOOLS = 'MetaSoundToolset.MetaSoundAuthoringToolset.'
INPUTS = [{'name': 'Wave', 'dataType': 'WaveAsset'},
          {'name': 'LoopStart', 'dataType': 'Time', 'default': '0.0'},
          {'name': 'LoopLength', 'dataType': 'Time', 'default': '-1.0'},
          {'name': 'Gain', 'dataType': 'Float', 'default': '1.0'},
          {'name': 'GainSeconds', 'dataType': 'Time', 'default': '0.1'}]
WAVE_PLAYER = {'namespace': 'UE', 'name': 'Wave Player', 'variant': 'Stereo'}
INTERP_TO = {'namespace': 'UE', 'name': 'InterpTo', 'variant': 'Audio'}
# Its gains glide over each block. The smallest one has two inputs.
MIXER = {'namespace': 'AudioMixer', 'name': 'Audio Mixer (Stereo, 2)', 'variant': ''}


def _save(asset):
    if not unreal.EditorLoadingAndSavingUtils.save_packages([asset.get_outermost()], False):
        raise RuntimeError('could not save ' + asset.get_path_name())


def _check(report, step):
    if not report['bOk']:
        raise RuntimeError('%s failed: %s' % (step, report['errors']))
    return report


async def _import_wave(call_tool):
    source = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + SOURCE_FOLDER
    await call_tool('EditorToolset.SoundWaveToolset.ImportFile', folderPath=FOLDER, assetName=WAVE, sourceFile=source + WAVE + '.wav', bReplaceExisting=True, bSave=False)
    wave = unreal.load_asset(FOLDER + '/' + WAVE)
    wave.set_editor_property('loading_behavior', LOADING)
    _save(wave)
    return wave


async def _build_metasound(call_tool):
    path = FOLDER + '/' + SOUND
    if unreal.EditorAssetLibrary.does_asset_exist(path) and not unreal.EditorAssetLibrary.delete_asset(path):
        raise RuntimeError('could not delete ' + path)
    # The deleted sound keeps its name until the garbage collection, and the new one could not be made.
    unreal.SystemLibrary.collect_garbage()
    await asyncio.sleep(0.5)
    await call_tool(TOOLS + 'CreateSourceBuilder', builderName=BUILDER, outputFormat='Stereo', bIsOneShot=False)
    _check(await call_tool(TOOLS + 'AddGraphInputs', builderName=BUILDER, inputs=INPUTS), 'AddGraphInputs')
    added = _check(await call_tool(TOOLS + 'AddNodes', builderName=BUILDER, nodes=[{'className': WAVE_PLAYER}, {'className': INTERP_TO}, {'className': MIXER}]), 'AddNodes')
    player, gain, mixer = [node['ref'] for node in added['nodes']]
    _check(await call_tool(TOOLS + 'SetDefaults', builderName=BUILDER, defaults=[{'node': player, 'pin': 'Loop', 'value': 'true'}]), 'SetDefaults')
    edges = [
        {'fromNode': 'UE.Source.OnPlay', 'toNode': player, 'toPin': 'Play'},
        {'fromNode': 'Wave', 'toNode': player, 'toPin': 'Wave Asset'},
        {'fromNode': 'LoopStart', 'toNode': player, 'toPin': 'Loop Start'},
        {'fromNode': 'LoopLength', 'toNode': player, 'toPin': 'Loop Duration'},
        {'fromNode': 'Gain', 'toNode': gain, 'toPin': 'Target'},
        {'fromNode': 'GainSeconds', 'toNode': gain, 'toPin': 'Interp Time'},
        {'fromNode': gain, 'fromPin': 'Value', 'toNode': mixer, 'toPin': 'Gain 0'},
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
    return sound


async def build_music_sound(call_tool):
    wave = await _import_wave(call_tool)
    sound = await _build_metasound(call_tool)
    return {'wave': wave.get_path_name(), 'seconds': wave.get_editor_property('duration'), 'sound': sound.get_path_name()}


async def build_settings(call_tool, volume=VOLUME):
    settings = unreal.load_asset(FOLDER + '/' + SETTINGS)
    if not settings:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property('data_asset_class', unreal.BFBattleMusicSettings)
        settings = unreal.AssetToolsHelpers.get_asset_tools().create_asset(SETTINGS, FOLDER, unreal.BFBattleMusicSettings, factory)
    values = {'Sound': {'refPath': '%s/%s.%s' % (FOLDER, SOUND, SOUND)}, 'Wave': {'refPath': '%s/%s.%s' % (FOLDER, WAVE, WAVE)},
              'LoopStartSeconds': LOOP_START_SECONDS, 'LoopSeconds': LOOP_SECONDS, 'Volume': volume, 'PausedShare': PAUSED_SHARE,
              'PauseFadeSeconds': PAUSE_FADE_SECONDS, 'VictoryFadeSeconds': VICTORY_FADE_SECONDS, 'DeathFadeSeconds': DEATH_FADE_SECONDS,
              'LeaveFadeSeconds': LEAVE_FADE_SECONDS}
    await _set(call_tool, settings.get_path_name(), values)
    _save(settings)
    return await _get(call_tool, settings.get_path_name(), list(values))


async def _set_game_mode(call_tool):
    component = '%s.Default__BP_GameMode_C:BattleMusic' % GAME_MODE
    game_mode = unreal.load_asset(GAME_MODE)
    settings = '%s/%s.%s' % (FOLDER, SETTINGS, SETTINGS)
    if (await _get(call_tool, component, ['Settings']))['Settings'] != {'refPath': settings}:
        await _set(call_tool, component, {'Settings': {'refPath': settings}})
        _save(game_mode)
    return await _get(call_tool, component, ['Settings'])


async def build_battle_music(call_tool):
    return {'sound': await build_music_sound(call_tool), 'settings': await build_settings(call_tool), 'game_mode': await _set_game_mode(call_tool)}
