# Builds what the player sees and hears of a Flask drink (Q-090): the gulp and the heal.
#   Player/Cues/GC_Player_Flask_Drink   GameplayCue.Player.Flask.Drink. The DRINK_TRACK notify state of AM_Player_Flask holds it from the time the
#                                       bottle is at the mouth, once per drink. Taking it away early fades the gulp out: the montage of an interrupted
#                                       drink closes its notify states at once.
#   Player/Cues/GC_Player_Flask_Heal    GameplayCue.Player.Flask.Heal. UBFFlaskAbility executes it in the frame that restores the HP, at HEAL_HEIGHT
#                                       above the centre of the capsule (HealCueHeight in DA_Player_Flask). It plays the heal effect and the heal sound together.
#   Player/Flask/NS_Player_FlaskHeal   copy of the Fab effect NS_Buff_09 with HEAL_USER as its defaults. The user chose it on 2026-12-25.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerAbilities/build_player_flask_cues.py', encoding='utf-8').read())
#   result = await build_player_flask_cues(call_tool)
# To change a sound, change its files, volume or start here and run it again. DRINK_SOUNDS and HEAL_SOUND may be empty: the cue is then silent.
# build_player_flask.py rebuilds the montage and places the drink notify with this file. build_player_flask_bottle.py builds DA_Player_Flask and
# places the heal height with this file.
import asyncio
import importlib
import json
import sys

import unreal

AUTHORING = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring'
if AUTHORING not in sys.path:
    sys.path.insert(0, AUTHORING)
import shared_sources

importlib.reload(shared_sources)

PLAYER = '/Game/_BossFight/Player'
CUE_FOLDER = PLAYER + '/Cues'
AUDIO = PLAYER + '/Audio/Flask'
MONTAGE_PATH = PLAYER + '/Montages/AM_Player_Flask'
DEFINITION_PATH = PLAYER + '/Flask/DA_Player_Flask'

# Files under the generated sources (shared_sources.py). With two or more takes each gulp plays another take than the one before. The user chose one take (2026-12-25).
DRINK_SOUNDS = ['PlayerFlask/SW_Player_Flask_Drink_01.wav']
# The user chose the level of the gulp against the heal by ear on 2026-12-25: 7.4 dB below it. Then the level of both
# in the game with the battle music: 4 dB above the first build. Change DRINK_VOLUME and HEAL_VOLUME together.
DRINK_VOLUME = 0.336
# Montage time, 0.2 s before the heal as in the clip the user heard. The bottle is at the mouth and starts to pour at 0.78 s, also in a
# chained drink, which plays the montage again from 0.60 s.
DRINK_START_SECONDS = 0.80
# Before the chain opens at 1.75 s, so that each drink of a chain opens the state again. A longer sound is faded out here.
DRINK_END_SECONDS = 1.70
DRINK_FADE_SECONDS = 0.1
DRINK_TRACK = 'FlaskDrinkSfx'

HEAL_SOUND = 'PlayerFlask/SW_Player_Flask_Heal.wav'
HEAL_VOLUME = 0.792
HEAL_HEIGHT = 15.0
HEAL_SOURCE = '/Game/_ThirdParty/DarkSoulsFX/FX/Buff/NS_Buff_09'
# The gold of the Flask's contents. A stronger Emissive burns the middle white on the bright arena floor.
HEAL_USER = {'User.Color': {'r': 10.0, 'g': 5.2, 'b': 0.7, 'a': 1.0}, 'User.Emissive': {'value': 0.6}}

# The whole wave loads with its cue, as in build_hit_sounds.py. With the engine's default, load on demand, the first heal of a session
# sounded 0.10 s late (recording 2026-12-25).
LOADING = unreal.SoundWaveLoadingBehavior.FORCE_INLINE

DRINK_CUE, DRINK_TAG = 'GC_Player_Flask_Drink', 'GameplayCue.Player.Flask.Drink'
HEAL_CUE, HEAL_TAG = 'GC_Player_Flask_Heal', 'GameplayCue.Player.Flask.Heal'
HEAL_FX = 'NS_Player_FlaskHeal'
DRINK_METASOUND = 'MS_Player_Flask_Drink'
DRINK_BUILDER = 'BF_PlayerFlaskDrinkMetaSound'

NIAGARA = 'NiagaraToolsets.NiagaraToolset_System.'
METASOUND = 'MetaSoundToolset.MetaSoundAuthoringToolset.'


def _save_package(asset):
    # EditorAssetLibrary.save_asset returned false for audio and cue assets on 2026-12-17 while save_packages wrote them.
    if not unreal.EditorLoadingAndSavingUtils.save_packages([asset.get_outermost()], False):
        raise RuntimeError('could not save ' + asset.get_path_name())


def _cue_tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="%s")' % name)
    if tag.export_text() == '(TagName="")':
        raise RuntimeError('unknown gameplay tag ' + name)
    return tag


def _build_cue(name, parent, tag, member, struct, text):
    path = CUE_FOLDER + '/' + name
    blueprint = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if not blueprint:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', parent)
        blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, CUE_FOLDER, unreal.Blueprint, factory)
    cue = unreal.get_default_object(blueprint.generated_class())
    cue.set_editor_property('gameplay_cue_tag', _cue_tag(tag))
    placement = unreal.GameplayCueNotify_PlacementInfo()
    placement.import_text('(AttachPolicy=AttachToTarget)')
    cue.set_editor_property('default_placement_info', placement)
    # Python cannot set the EditDefaultsOnly members of a struct; text import can.
    effects = struct()
    effects.import_text(text)
    cue.set_editor_property(member, effects)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    _save_package(blueprint)
    return path


def _build_drink_cue(sound):
    text = '(LoopingSounds=((Sound="%s",LoopingFadeOutDuration=%s)))' % (sound.get_path_name(), DRINK_FADE_SECONDS) if sound else '()'
    return _build_cue(DRINK_CUE, unreal.GameplayCueNotify_Looping, DRINK_TAG, 'looping_effects', unreal.GameplayCueNotify_LoopingEffects, text)


def _build_heal_cue(effect, sound):
    sounds = ',BurstSounds=((Sound="%s"))' % sound.get_path_name() if sound else ''
    return _build_cue(HEAL_CUE, unreal.GameplayCueNotify_Burst, HEAL_TAG, 'burst_effects', unreal.GameplayCueNotify_BurstEffects,
                      '(BurstParticles=((NiagaraSystem="%s"))%s)' % (effect.get_path_name(), sounds))


def _sources(names):
    # An absolute path stays as it is and is checked with the others.
    full = [name if ':' in name else shared_sources.generated_path(name) for name in names]
    return shared_sources.check(full)


async def _import_wave(call_tool, source, name, volume):
    await call_tool('EditorToolset.SoundWaveToolset.ImportFile', folderPath=AUDIO, assetName=name, sourceFile=_sources([source])[0], bReplaceExisting=True, bSave=False)
    sound = unreal.load_asset(AUDIO + '/' + name)
    sound.set_editor_property('volume', volume)
    sound.set_editor_property('loading_behavior', LOADING)
    _save_package(sound)
    return sound


async def _build_drink_metasound(call_tool, waves):
    async def step(tool, **arguments):
        report = await call_tool(METASOUND + tool, builderName=DRINK_BUILDER, **arguments)
        if not report['bOk']:
            raise RuntimeError('%s failed: %s' % (tool, report['errors']))
        return report

    path = AUDIO + '/' + DRINK_METASOUND
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        # A loaded cue holds the old MetaSound in memory, and BuildToAsset then fails on the name. Release the cue first.
        if unreal.EditorAssetLibrary.does_asset_exist(CUE_FOLDER + '/' + DRINK_CUE):
            _build_drink_cue(None)
        if not unreal.EditorAssetLibrary.delete_asset(path):
            raise RuntimeError('could not delete ' + path)
        unreal.SystemLibrary.collect_garbage()
    # Not a one-shot: a looping cue holds the sound until it is removed, and fades it out then.
    await call_tool(METASOUND + 'CreateSourceBuilder', builderName=DRINK_BUILDER, outputFormat='Mono', bIsOneShot=False)
    await step('AddGraphInputs', inputs=[{'name': 'Waves', 'dataType': 'WaveAsset:Array'}])
    added = await step('AddNodes', nodes=[{'className': {'namespace': 'Array', 'name': 'Random Get', 'variant': 'WaveAsset:Array'}},
                                          {'className': {'namespace': 'UE', 'name': 'Wave Player', 'variant': 'Mono'}},
                                          {'className': {'namespace': 'AudioMixer', 'name': 'Audio Mixer (Mono, 2)', 'variant': ''}}])
    random_get, player, mixer = [node['ref'] for node in added['nodes']]
    await step('Connect', connections=[
        {'fromNode': 'UE.Source.OnPlay', 'toNode': random_get, 'toPin': 'Next'},
        {'fromNode': 'Waves', 'toNode': random_get, 'toPin': 'In Array'},
        {'fromNode': random_get, 'fromPin': 'On Next', 'toNode': player, 'toPin': 'Play'},
        {'fromNode': random_get, 'fromPin': 'Value', 'toNode': player, 'toPin': 'Wave Asset'},
        {'fromNode': player, 'fromPin': 'Out Mono', 'toNode': mixer, 'toPin': 'In 0'},
        {'fromNode': mixer, 'fromPin': 'Out', 'toNode': 'UE.OutputFormat.Mono.Audio:0'},
    ])
    # Shared state carries the no-repeat memory from one play to the next: each play is a new instance.
    # A Wave Player does not apply the SoundWave volume, so the mixer gain carries DRINK_VOLUME.
    await step('SetDefaults', defaults=[
        {'node': '', 'pin': 'Waves', 'value': '[%s]' % ', '.join('"%s"' % w.get_path_name() for w in waves)},
        {'node': random_get, 'pin': 'Enable Shared State', 'value': 'true'},
        {'node': mixer, 'pin': 'Gain 0', 'value': str(DRINK_VOLUME)},
    ])
    await call_tool(METASOUND + 'LayoutGraph', builderName=DRINK_BUILDER)
    built = await call_tool(METASOUND + 'BuildToAsset', builderName=DRINK_BUILDER, assetName=DRINK_METASOUND, packagePath=AUDIO, author='BossFight')
    asset = unreal.load_asset(path)
    if not asset:
        raise RuntimeError('MetaSound not built: %s' % built)
    _save_package(asset)
    return asset


def _plain(value):
    return json.loads(json.dumps(value, default=lambda x: dict(x)))


async def _wait_for_compile(call_tool, system):
    await asyncio.sleep(0.7)  # the compile of the last edit starts a few ticks later
    for _ in range(240):
        state = _plain(await call_tool(NIAGARA + 'GetSystemCompileState', system=system))
        if not state['bIsCompiling'] and not state['bIsStale']:
            return
        await asyncio.sleep(0.5)
    raise RuntimeError('%s does not compile' % HEAL_FX)


async def _build_heal_effect(call_tool):
    path = PLAYER + '/Flask/' + HEAL_FX
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.duplicate_asset(HEAL_SOURCE, path)
    system = {'refPath': '%s.%s' % (path, HEAL_FX)}
    found = _plain(await call_tool(NIAGARA + 'GetSystemSummary', system=system))['userVariables']
    changed = [v for v in found if v['name'] in HEAL_USER]
    if len(changed) != len(HEAL_USER):
        raise RuntimeError('%s has lost a user variable: %s' % (HEAL_FX, [v['name'] for v in found]))
    for variable in changed:
        variable['defaultValue']['value'] = HEAL_USER[variable['name']]
    await call_tool(NIAGARA + 'AddUserVariables', system=system, variablesToAdd=changed)
    # A system saved before its compile ends compiles again at the first heal of each editor session (112 ms frame, 2026-12-25).
    await _wait_for_compile(call_tool, system)
    effect = unreal.load_asset(path)
    _save_package(effect)
    return effect


def place_drink_cue(montage):
    library = unreal.AnimationLibrary
    if library.is_valid_anim_notify_track_name(montage, DRINK_TRACK):
        library.remove_animation_notify_events_by_track(montage, DRINK_TRACK)
    else:
        library.add_animation_notify_track(montage, DRINK_TRACK, unreal.LinearColor(1.0, 0.7, 0.2, 1.0))
    state = library.add_animation_notify_state_event(montage, DRINK_TRACK, DRINK_START_SECONDS, DRINK_END_SECONDS - DRINK_START_SECONDS,
                                                     unreal.BFAnimNotifyState_GameplayCue)
    if not state:
        raise RuntimeError('could not add %s to %s' % (DRINK_TRACK, montage.get_name()))
    state.set_editor_property('cue_tag', _cue_tag(DRINK_TAG))


def place_heal_cue():
    definition = unreal.load_asset(DEFINITION_PATH)
    definition.set_editor_property('heal_cue_height', HEAL_HEIGHT)
    _save_package(definition)


async def build_player_flask_cues(call_tool, drink_sounds=None, heal_sound=None):
    # The two arguments try sounds that are not in the project, by absolute path.
    drink_sounds = drink_sounds or DRINK_SOUNDS
    heal_sound = heal_sound or HEAL_SOUND
    _sources([*drink_sounds, *([heal_sound] if heal_sound else [])])
    waves = [await _import_wave(call_tool, source, 'SW_Player_Flask_Drink_%02d' % (i + 1), DRINK_VOLUME) for i, source in enumerate(drink_sounds)]
    drink = await _build_drink_metasound(call_tool, waves) if waves else None
    heal = await _import_wave(call_tool, heal_sound, 'SW_Player_Flask_Heal', HEAL_VOLUME) if heal_sound else None
    result = {'drink_cue': _build_drink_cue(drink), 'heal_cue': _build_heal_cue(await _build_heal_effect(call_tool), heal)}
    montage = unreal.load_asset(MONTAGE_PATH)
    place_drink_cue(montage)
    _save_package(montage)
    place_heal_cue()
    return result
