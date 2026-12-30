# Builds the Dodge Roll and Backstep montages and abilities and grants them to BP_PlayerCharacter.
# The Dodge Roll has five montages: Roll_F without lock-on, and one per lock-on direction (EBFDodgeRollDirection).
# The lock-on direction ranges and the body turn rate go to DA_PlayerMovement.
# A montage whose source clip is not the listed clip is deleted and made again.
# Run in the editor with Tools\Editor.ps1 python after duplicate_player_clips.py:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerAnimation/build_player_dodge.py', encoding='utf-8').read())
#   result = await build_player_dodge(call_tool)
# I-Frames start on the first frame.
# Clips play at rate 1.0 and keep their root motion distance (Roll about 450 cm, Dodge_03_B about 350 cm).
# Each montage has an attack, a dodge, a move and a guard Cancel Window to the montage end, and a dodge input window from its start time to the
# dodge Cancel Window (spec 2026-12-08-melee-attack-variants AC1, AC3, AC4). The guard Cancel Window opens with the move one
# (spec 2026-12-09-guard-and-guard-break AC1), and so does the Flask one (spec 2026-12-09-flask-stamina-bar AC1). A dodge pressed in the input window starts
# when the dodge Cancel Window opens. Each window is a UBFAnimNotifyState_GrantTag on its own track.
# AnimMontageFactory stores the clip length without the clip RateScale, and PostLoad corrects it, so each
# montage is reloaded once after it is saved.
import json

import unreal

ANIMATION_FOLDER = '/Game/_BossFight/Player/Animation'
MONTAGE_FOLDER = '/Game/_BossFight/Player/Montages'
ABILITY_FOLDER = '/Game/_BossFight/Player/Abilities'
PLAYER = '/Game/_BossFight/Player/BP_PlayerCharacter'
MOVEMENT_DATA = '/Game/_BossFight/Player/Data/DA_PlayerMovement'
NOTIFY_TRACK = 'IFrames'
IFRAMES_TAG = 'State.IFrames'
WINDOW_TRACKS = [
    ('CancelWindowAttack', 'State.CancelWindow.Attack', 'attack_cancel'),
    ('CancelWindowDodge', 'State.CancelWindow.Dodge', 'dodge_cancel'),
    ('CancelWindowMove', 'State.CancelWindow.Move', 'move_cancel'),
    ('CancelWindowGuard', 'State.CancelWindow.Guard', 'move_cancel'),
    ('CancelWindowFlask', 'State.CancelWindow.Flask', 'move_cancel'),
    ('DodgeInputWindow', 'State.InputWindow.Dodge', 'dodge_input'),
]

BLEND_IN_SECONDS = 0.1
BLEND_OUT_SECONDS = 0.2
DODGE_ROLL_IFRAMES_SECONDS = 0.43
BACKSTEP_IFRAMES_SECONDS = 0.25
DODGE_ROLL_WINDOWS = {'attack_cancel': 0.733, 'dodge_cancel': 0.767, 'move_cancel': 0.800, 'dodge_input_start': 0.200}
BACKSTEP_WINDOWS = {'attack_cancel': 0.550, 'dodge_cancel': 0.583, 'move_cancel': 0.617, 'dodge_input_start': 0.200}

LOCK_ON_DODGE_ROLL_FORWARD_LIMIT = 45.0
LOCK_ON_DODGE_ROLL_SIDE_LIMIT = 135.0
LOCK_ON_DODGE_ROLL_TURN_RATE_YAW = 720.0

DODGE_ROLL_MONTAGES = {
    'FORWARD': {'montage': 'AM_Player_DodgeRoll_F', 'clip': 'AS_Player_Roll_F', 'iframes_seconds': DODGE_ROLL_IFRAMES_SECONDS, 'windows': DODGE_ROLL_WINDOWS},
    'RIGHT': {'montage': 'AM_Player_DodgeRoll_R', 'clip': 'AS_Player_Roll_R', 'iframes_seconds': DODGE_ROLL_IFRAMES_SECONDS, 'windows': DODGE_ROLL_WINDOWS},
    'LEFT': {'montage': 'AM_Player_DodgeRoll_L', 'clip': 'AS_Player_Roll_L', 'iframes_seconds': DODGE_ROLL_IFRAMES_SECONDS, 'windows': DODGE_ROLL_WINDOWS},
    'BACK_RIGHT': {'montage': 'AM_Player_DodgeRoll_BR', 'clip': 'AS_Player_Roll_BR', 'iframes_seconds': DODGE_ROLL_IFRAMES_SECONDS, 'windows': DODGE_ROLL_WINDOWS},
    'BACK_LEFT': {'montage': 'AM_Player_DodgeRoll_BL', 'clip': 'AS_Player_Roll_BL', 'iframes_seconds': DODGE_ROLL_IFRAMES_SECONDS, 'windows': DODGE_ROLL_WINDOWS},
}
BACKSTEP_MONTAGE = {'montage': 'AM_Player_Backstep', 'clip': 'AS_Player_Dodge_03_B', 'iframes_seconds': BACKSTEP_IFRAMES_SECONDS, 'windows': BACKSTEP_WINDOWS}

DODGES = [
    {
        'montage': DODGE_ROLL_MONTAGES['FORWARD'],
        'lock_on_montages': DODGE_ROLL_MONTAGES,
        'ability': 'GA_Player_DodgeRoll',
        'ability_tag': 'Ability.Player.Dodge.DodgeRoll',
        'input_tag': 'InputTag.Dodge.DodgeRoll',
        'turn_to_move_input': True,
    },
    {
        'montage': BACKSTEP_MONTAGE,
        'lock_on_montages': {},
        'ability': 'GA_Player_Backstep',
        'ability_tag': 'Ability.Player.Dodge.Backstep',
        'input_tag': 'InputTag.Dodge.Backstep',
        'turn_to_move_input': False,
    },
]


async def _set(call_tool, path, values):
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': path}, values=json.dumps(values))


def _source_clip_name(montage):
    for track in montage.get_editor_property('slot_anim_tracks'):
        for segment in track.get_editor_property('anim_track').get_editor_property('anim_segments'):
            reference = segment.get_editor_property('anim_reference')
            if reference:
                return reference.get_name()
    return None


def _montage(entry):
    path = '%s/%s' % (MONTAGE_FOLDER, entry['montage'])
    montage = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if montage and _source_clip_name(montage) != entry['clip']:
        if not unreal.EditorAssetLibrary.delete_asset(path):
            raise RuntimeError('could not delete ' + path)
        montage = None
        unreal.SystemLibrary.collect_garbage()
    if not montage:
        factory = unreal.AnimMontageFactory()
        factory.set_editor_property('source_animation', unreal.load_asset('%s/%s' % (ANIMATION_FOLDER, entry['clip'])))
        montage = unreal.AssetToolsHelpers.get_asset_tools().create_asset(entry['montage'], MONTAGE_FOLDER, unreal.AnimMontage, factory)
        if not montage:
            raise RuntimeError('could not create ' + path)

    for name, seconds in (('blend_in', BLEND_IN_SECONDS), ('blend_out', BLEND_OUT_SECONDS)):
        blend = montage.get_editor_property(name)
        blend.set_editor_property('blend_time', seconds)
        montage.set_editor_property(name, blend)

    anim = unreal.AnimationLibrary
    if NOTIFY_TRACK in [str(track) for track in anim.get_animation_notify_track_names(montage)]:
        anim.remove_animation_notify_events_by_track(montage, NOTIFY_TRACK)
    else:
        anim.add_animation_notify_track(montage, NOTIFY_TRACK)
    state = anim.add_animation_notify_state_event(montage, NOTIFY_TRACK, 0.0, entry['iframes_seconds'], unreal.BFAnimNotifyState_GrantTag)
    if not state:
        raise RuntimeError('could not add the I-Frames notify to ' + path)

    length = unreal.load_asset('%s/%s' % (ANIMATION_FOLDER, entry['clip'])).get_play_length()
    tracks = [str(track) for track in anim.get_animation_notify_track_names(montage)]
    windows = [(state, IFRAMES_TAG)]
    for track, tag, kind in WINDOW_TRACKS:
        if track in tracks:
            anim.remove_animation_notify_events_by_track(montage, track)
        else:
            anim.add_animation_notify_track(montage, track)
        start, end = _window(entry['windows'], kind, length)
        window = anim.add_animation_notify_state_event(montage, track, start, end - start, unreal.BFAnimNotifyState_GrantTag)
        if not window:
            raise RuntimeError('could not add %s to %s' % (track, path))
        windows.append((window, tag))
    return montage, windows


def _window(windows, kind, length):
    if kind == 'dodge_input':
        return (windows['dodge_input_start'], windows['dodge_cancel'])
    return (windows[kind], length)


def _ability_blueprint(entry):
    path = '%s/%s' % (ABILITY_FOLDER, entry['ability'])
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', unreal.BFDodgeAbility)
    blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(entry['ability'], ABILITY_FOLDER, unreal.Blueprint, factory)
    if not blueprint:
        raise RuntimeError('could not create ' + path)
    return blueprint


def _reload_so_post_load_applies_clip_rate_scale(montage):
    path = montage.get_path_name()
    unreal.EditorLoadingAndSavingUtils.reload_packages([montage.get_outermost()])
    montage = unreal.load_asset(path)
    unreal.EditorAssetLibrary.save_loaded_asset(montage, False)
    return montage


def _report(montage):
    events = unreal.AnimationLibrary.get_animation_notify_events(montage)
    grants = [e for e in events if e.get_editor_property('notify_state_class') and e.get_editor_property('notify_state_class').get_class() == unreal.BFAnimNotifyState_GrantTag.static_class()]
    windows = []
    for e in grants:
        start = unreal.AnimationLibrary.get_anim_notify_event_trigger_time(e)
        tag = str(e.get_editor_property('notify_state_class').get_editor_property('granted_tag').get_editor_property('tag_name'))
        windows.append((tag, round(start, 4), round(start + unreal.AnimationLibrary.get_anim_notify_event_duration(e), 4)))
    return {
        'clip': _source_clip_name(montage),
        'length': round(montage.get_play_length(), 4),
        'blend': (montage.get_editor_property('blend_in').get_editor_property('blend_time'), montage.get_editor_property('blend_out').get_editor_property('blend_time')),
        'windows': sorted(windows, key=lambda w: (w[1], w[0])),
        'slots': [str(track.get_editor_property('slot_name')) for track in montage.get_editor_property('slot_anim_tracks')],
    }


async def _build_montage(call_tool, entry, saved, report):
    montage, windows = _montage(entry)
    for state, tag in windows:
        await _set(call_tool, state.get_path_name(), {'GrantedTag': {'tagName': tag}})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(montage, False))
    montage = _reload_so_post_load_applies_clip_rate_scale(montage)
    report[entry['montage']] = _report(montage)
    return montage


async def apply_dodge_roll_settings(call_tool):
    data = unreal.load_asset(MOVEMENT_DATA)
    await _set(call_tool, data.get_path_name(), {
        'LockOnDodgeRollForwardLimit': LOCK_ON_DODGE_ROLL_FORWARD_LIMIT,
        'LockOnDodgeRollSideLimit': LOCK_ON_DODGE_ROLL_SIDE_LIMIT,
        'LockOnDodgeRollTurnRateYaw': LOCK_ON_DODGE_ROLL_TURN_RATE_YAW,
    })
    saved = unreal.EditorAssetLibrary.save_loaded_asset(data, False)
    return {'saved': saved, 'values': {name: data.get_editor_property(name) for name in ('lock_on_dodge_roll_forward_limit', 'lock_on_dodge_roll_side_limit', 'lock_on_dodge_roll_turn_rate_yaw')}}


async def build_player_dodge(call_tool):
    saved = []
    grants = []
    report = {'settings': await apply_dodge_roll_settings(call_tool)}
    for entry in DODGES:
        montage = await _build_montage(call_tool, entry['montage'], saved, report)
        lock_on = {}
        for direction, lock_on_entry in entry['lock_on_montages'].items():
            lock_on_montage = montage if lock_on_entry is entry['montage'] else await _build_montage(call_tool, lock_on_entry, saved, report)
            lock_on[getattr(unreal.BFDodgeRollDirection, direction)] = lock_on_montage

        blueprint = _ability_blueprint(entry)
        cdo = '%s/%s.Default__%s_C' % (ABILITY_FOLDER, entry['ability'], entry['ability'])
        await _set(call_tool, cdo, {
            'DodgeMontage': {'refPath': montage.get_path_name()},
            'bTurnToMoveInput': entry['turn_to_move_input'],
            'AbilityTags': {'gameplayTags': [{'tagName': entry['ability_tag']}]},
        })
        unreal.find_object(None, cdo).set_editor_property('lock_on_dodge_roll_montages', lock_on)
        await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()})
        saved.append(unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False))
        grants.append({'ability': {'refPath': '%s/%s.%s_C' % (ABILITY_FOLDER, entry['ability'], entry['ability'])}, 'inputTag': {'tagName': entry['input_tag']}})
        cdo_object = unreal.find_object(None, cdo)
        report[entry['ability']] = {
            'dodge_montage': cdo_object.get_editor_property('dodge_montage').get_name(),
            'lock_on': {str(k): v.get_name() for k, v in cdo_object.get_editor_property('lock_on_dodge_roll_montages').items()},
        }

    player_cdo = '%s.Default__BP_PlayerCharacter_C' % PLAYER
    current = json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': player_cdo}, properties=['StartupAbilities']))['StartupAbilities']
    dodge_classes = {grant['ability']['refPath'] for grant in grants}
    kept = [grant for grant in current if grant['ability'] and grant['ability']['refPath'] not in dodge_classes]
    await _set(call_tool, player_cdo, {'StartupAbilities': []})
    await _set(call_tool, player_cdo, {'StartupAbilities': kept + grants})
    player = unreal.load_asset(PLAYER)
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': player.get_path_name()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(player, False))
    report['saved'] = saved
    return report
