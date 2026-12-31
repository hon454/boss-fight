# Builds the player dodge sounds: the dodge roll and the backstep. For each one it imports the wave, makes a data-only
# GameplayCueNotify_Burst that plays it attached to the player, and puts one BFAnimNotify_GameplayCue at the start of each of
# its montages, so the armor rattle starts with the dodge and runs into the landing footsteps (the footstep cue plays those).
# Every dodge roll executes GameplayCue.Player.DodgeRoll and the backstep executes GameplayCue.Player.Backstep.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerRoll/build_player_roll_sfx.py', encoding='utf-8').read())
#   result = await build_player_roll_sfx(call_tool)
# The waves are generated with ElevenLabs. A dodge's source is its path under the generated sources (shared_sources.py).
import importlib
import sys

import unreal

AUTHORING = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring'
if AUTHORING not in sys.path:
    sys.path.insert(0, AUTHORING)
import shared_sources

importlib.reload(shared_sources)

PLAYER = '/Game/_BossFight/Player'
CUE_FOLDER = PLAYER + '/Cues'
NOTIFY_TRACK = 'DodgeSfx'
NOTIFY_TIME = 0.0
# Both waves peak at -1 dBFS. -14 dB puts them where the user picked them against the -9 dB landing footsteps (2026-12-17).
SOUND_VOLUME = 0.2
DODGES = [
    {'sound_folder': PLAYER + '/Audio/Roll', 'sound': 'SW_Player_DodgeRoll', 'source': 'PlayerRoll/SW_Player_DodgeRoll.wav',
     'cue': 'GC_Player_DodgeRoll', 'tag': 'GameplayCue.Player.DodgeRoll',
     'montages': [PLAYER + '/Montages/AM_Player_DodgeRoll_%s' % d for d in ('F', 'L', 'R', 'BL', 'BR')]},
    {'sound_folder': PLAYER + '/Audio/Backstep', 'sound': 'SW_Player_Backstep', 'source': 'PlayerBackstep/SW_Player_Backstep.wav',
     'cue': 'GC_Player_Backstep', 'tag': 'GameplayCue.Player.Backstep',
     'montages': [PLAYER + '/Montages/AM_Player_Backstep']},
]
# The first version put the roll notify on this track. A rerun removes it.
OLD_NOTIFY_TRACKS = ['RollSfx']


def _save(asset):
    # EditorAssetLibrary.save_asset and the import tool's save returned false for these assets on 2026-12-17 while
    # save_packages wrote them, so every asset here is saved through its package.
    if not unreal.EditorLoadingAndSavingUtils.save_packages([asset.get_outermost()], False):
        raise RuntimeError('could not save ' + asset.get_path_name())


def _tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="%s")' % name)
    if tag.export_text() == '(TagName="")':
        raise RuntimeError('unknown gameplay tag ' + name)
    return tag


async def _import_sound(call_tool, dodge):
    source = shared_sources.generated([dodge['source']])[0]
    await call_tool('EditorToolset.SoundWaveToolset.ImportFile', folderPath=dodge['sound_folder'], assetName=dodge['sound'], sourceFile=source,
                    bReplaceExisting=True, bSave=False)
    sound = unreal.load_asset(dodge['sound_folder'] + '/' + dodge['sound'])
    sound.set_editor_property('volume', SOUND_VOLUME)
    _save(sound)
    return sound


def _build_cue(dodge, sound):
    path = CUE_FOLDER + '/' + dodge['cue']
    bp = unreal.load_asset(path)
    if not bp:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', unreal.GameplayCueNotify_Burst)
        bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset(dodge['cue'], CUE_FOLDER, unreal.Blueprint, factory)
    cdo = unreal.get_default_object(bp.generated_class())
    cdo.set_editor_property('gameplay_cue_tag', _tag(dodge['tag']))
    placement = unreal.GameplayCueNotify_PlacementInfo()
    placement.import_text('(AttachPolicy=AttachToTarget)')
    cdo.set_editor_property('default_placement_info', placement)
    # FGameplayCueNotify_SoundInfo::Sound cannot be set from Python on an instance, so the effects are written as text.
    effects = unreal.GameplayCueNotify_BurstEffects()
    effects.import_text('(BurstSounds=((Sound="%s")))' % sound.get_path_name())
    cdo.set_editor_property('burst_effects', effects)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    _save(bp)
    return path


def _set_notify(dodge, path):
    library = unreal.AnimationLibrary
    montage = unreal.load_asset(path)
    for track in OLD_NOTIFY_TRACKS:
        if library.is_valid_anim_notify_track_name(montage, track):
            library.remove_animation_notify_track(montage, track)
    if library.is_valid_anim_notify_track_name(montage, NOTIFY_TRACK):
        library.remove_animation_notify_events_by_track(montage, NOTIFY_TRACK)
    else:
        library.add_animation_notify_track(montage, NOTIFY_TRACK, unreal.LinearColor(0.6, 0.75, 0.9, 1.0))
    notify = library.add_animation_notify_event(montage, NOTIFY_TRACK, NOTIFY_TIME, unreal.BFAnimNotify_GameplayCue)
    notify.set_editor_property('cue_tag', _tag(dodge['tag']))
    _save(montage)
    return path


async def build_player_roll_sfx(call_tool):
    shared_sources.generated([dodge['source'] for dodge in DODGES])
    result = {}
    for dodge in DODGES:
        sound = await _import_sound(call_tool, dodge)
        result[dodge['cue']] = {'sound': sound.get_path_name(), 'duration': round(sound.get_editor_property('duration'), 3),
                                'volume': sound.get_editor_property('volume'), 'cue': _build_cue(dodge, sound),
                                'montages': [_set_notify(dodge, m) for m in dodge['montages']]}
    return result
