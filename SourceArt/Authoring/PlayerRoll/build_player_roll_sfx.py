# Builds the player dodge roll sound: imports SOURCE as SW_Player_DodgeRoll, makes the data-only GameplayCueNotify_Burst
# GC_Player_DodgeRoll that plays it attached to the player, and puts one BFAnimNotify_GameplayCue at the start of every dodge
# roll montage, so the armor rattle starts with the roll and runs into the landing footsteps. Every roll executes
# GameplayCue.Player.DodgeRoll. The backstep has no roll sound.
# Run through unreal-mcp execute_python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerRoll/build_player_roll_sfx.py', encoding='utf-8').read())
#   result = await build_player_roll_sfx(call_tool)
# The wave is generated with ElevenLabs, see SourceArt/Generated/PlayerRoll/README.md.
import unreal

PLAYER = '/Game/_BossFight/Player'
SOUND_FOLDER = PLAYER + '/Audio/Roll'
SOUND_NAME = 'SW_Player_DodgeRoll'
SOURCE = 'SourceArt/Generated/PlayerRoll/SW_Player_DodgeRoll.wav'
# The wave peaks at -1 dBFS. -14 dB puts it where the user picked it against the landing footsteps (2026-12-17).
SOUND_VOLUME = 0.2
CUE_NAME = 'GC_Player_DodgeRoll'
CUE_TAG = 'GameplayCue.Player.DodgeRoll'
MONTAGES = [PLAYER + '/Animation/AM_Player_DodgeRoll_%s' % d for d in ('F', 'L', 'R', 'BL', 'BR')]
NOTIFY_TRACK = 'RollSfx'
NOTIFY_TIME = 0.0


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


async def _import_sound(call_tool):
    source = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + SOURCE
    await call_tool('EditorToolset.SoundWaveToolset.ImportFile', folderPath=SOUND_FOLDER, assetName=SOUND_NAME, sourceFile=source,
                    bReplaceExisting=True, bSave=False)
    path = SOUND_FOLDER + '/' + SOUND_NAME
    sound = unreal.load_asset(path)
    sound.set_editor_property('volume', SOUND_VOLUME)
    _save(sound)
    return sound


def _build_cue(sound):
    path = PLAYER + '/' + CUE_NAME
    bp = unreal.load_asset(path)
    if not bp:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', unreal.GameplayCueNotify_Burst)
        bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset(CUE_NAME, PLAYER, unreal.Blueprint, factory)
    cdo = unreal.get_default_object(bp.generated_class())
    cdo.set_editor_property('gameplay_cue_tag', _tag(CUE_TAG))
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


def _set_notify(path):
    library = unreal.AnimationLibrary
    montage = unreal.load_asset(path)
    if library.is_valid_anim_notify_track_name(montage, NOTIFY_TRACK):
        library.remove_animation_notify_events_by_track(montage, NOTIFY_TRACK)
    else:
        library.add_animation_notify_track(montage, NOTIFY_TRACK, unreal.LinearColor(0.6, 0.75, 0.9, 1.0))
    notify = library.add_animation_notify_event(montage, NOTIFY_TRACK, NOTIFY_TIME, unreal.BFAnimNotify_GameplayCue)
    notify.set_editor_property('cue_tag', _tag(CUE_TAG))
    _save(montage)
    return path


async def build_player_roll_sfx(call_tool):
    sound = await _import_sound(call_tool)
    return {'sound': sound.get_path_name(), 'duration': round(sound.get_editor_property('duration'), 3),
            'volume': sound.get_editor_property('volume'), 'cue': _build_cue(sound), 'montages': [_set_notify(m) for m in MONTAGES]}
