# Builds the player sword swing sounds: imports the waves in SOURCES (generated sources, shared_sources.py) as SW_Player_Swing_Light1..3, makes one data-only
# GameplayCueNotify_Burst per light attack (GC_Player_Swing_Light1..3) that plays its wave on the weapon_r socket, and puts
# one BFAnimNotify_GameplayCue per light attack montage at the start of its SwordTrail notify, so the sound starts when the
# blade starts its fastest run. Light attack N executes GameplayCue.Player.Swing.LightN.
# Run in the editor with Tools\Editor.ps1 python after SourceArt/Authoring/SwordTrail/build_sword_trail.py has placed the trail notifies:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerSwing/build_player_swing_sfx.py', encoding='utf-8').read())
#   result = await build_player_swing_sfx(call_tool)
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
SOUND_FOLDER = PLAYER + '/Audio/Swing'
SOURCES = ['PlayerSwing/SW_Player_Swing_Light%d.wav' % i for i in (1, 2, 3)]
MONTAGES = [PLAYER + '/Montages/AM_Player_AttackLight_%d' % i for i in (1, 2, 3)]
TRAIL_TRACK = 'SwordTrail'
NOTIFY_TRACK = 'SwingSfx'
SOCKET = 'weapon_r'


def _tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="%s")' % name)
    if tag.export_text() == '(TagName="")':
        raise RuntimeError('unknown gameplay tag ' + name)
    return tag


async def _import_sound(call_tool, index):
    name = 'SW_Player_Swing_Light%d' % index
    source = shared_sources.generated(SOURCES)[index - 1]
    await call_tool('EditorToolset.SoundWaveToolset.ImportFile', folderPath=SOUND_FOLDER, assetName=name, sourceFile=source,
                    bReplaceExisting=True, bSave=True)
    return unreal.load_asset(SOUND_FOLDER + '/' + name)


def _build_cue(index, sound):
    name = 'GC_Player_Swing_Light%d' % index
    path = CUE_FOLDER + '/' + name
    bp = unreal.load_asset(path)
    if not bp:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', unreal.GameplayCueNotify_Burst)
        bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, CUE_FOLDER, unreal.Blueprint, factory)
    cdo = unreal.get_default_object(bp.generated_class())
    cdo.set_editor_property('gameplay_cue_tag', _tag('GameplayCue.Player.Swing.Light%d' % index))
    placement = unreal.GameplayCueNotify_PlacementInfo()
    placement.import_text('(SocketName="%s",AttachPolicy=AttachToTarget)' % SOCKET)
    cdo.set_editor_property('default_placement_info', placement)
    # FGameplayCueNotify_SoundInfo::Sound cannot be set from Python on an instance and SoundCue is the deprecated field the
    # engine does not play, so the effects are written as text.
    effects = unreal.GameplayCueNotify_BurstEffects()
    effects.import_text('(BurstSounds=((Sound="%s")))' % sound.get_path_name())
    cdo.set_editor_property('burst_effects', effects)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    unreal.EditorAssetLibrary.save_asset(path, False)
    return path


def _set_notify(index, path):
    library = unreal.AnimationLibrary
    montage = unreal.load_asset(path)
    trail = [e for e in library.get_animation_notify_events(montage)
             if e.get_editor_property('notify_state_class') and e.get_editor_property('notify_state_class').get_class().get_name() == 'BFAnimNotifyState_SwordTrail']
    if len(trail) != 1:
        raise RuntimeError('%s has %d SwordTrail notifies' % (path, len(trail)))
    start = library.get_anim_notify_event_trigger_time(trail[0])
    if library.is_valid_anim_notify_track_name(montage, NOTIFY_TRACK):
        library.remove_animation_notify_events_by_track(montage, NOTIFY_TRACK)
    else:
        library.add_animation_notify_track(montage, NOTIFY_TRACK, unreal.LinearColor(0.6, 0.75, 0.9, 1.0))
    notify = library.add_animation_notify_event(montage, NOTIFY_TRACK, start, unreal.BFAnimNotify_GameplayCue)
    notify.set_editor_property('cue_tag', _tag('GameplayCue.Player.Swing.Light%d' % index))
    unreal.EditorAssetLibrary.save_asset(path, False)
    return round(start, 4)


async def build_player_swing_sfx(call_tool):
    shared_sources.generated(SOURCES)
    result = {}
    for index, montage in enumerate(MONTAGES, start=1):
        sound = await _import_sound(call_tool, index)
        result['Light%d' % index] = {'sound': sound.get_path_name(), 'duration': round(sound.get_editor_property('duration'), 3),
                                     'cue': _build_cue(index, sound), 'notify_time': _set_notify(index, montage)}
    return result
