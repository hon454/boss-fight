# Builds the player's hit reaction and death montages, their abilities and DA_DamageReaction, and grants the abilities to
# BP_PlayerCharacter (spec 2026-12-09-player-hit-reaction-death-hp-bar AC2, AC4, AC5).
# Run through unreal-mcp execute_python after duplicate_player_clips.py:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerAbilities/build_player_hit_reaction.py', encoding='utf-8').read())
#   result = await build_player_hit_reaction(call_tool)
# Hurt_Light_F/B/L/R are named for the side the hit comes from. Each hit reaction montage blends in over 0 s, so the
# hit frame shows the hit pose. Each has a dodge Cancel Window from 0.5 s, attack and move Cancel Windows from 0.7 s,
# and a dodge input window from the start to the dodge Cancel Window. Each window is a UBFAnimNotifyState_GrantTag on its own track.
# The death montage plays Die_01 at DEATH_RATE_SCALE with auto blend out off, so it holds the last pose until the respawn
# stops it. Its Montage Notify DEATH_REST_NOTIFY marks where the body comes to rest; the death ability starts the
# lie, dissolve and respawn wait from it (spec 2026-12-09-player-death-presentation AC1, AC3).
# A montage whose source clip is not the listed clip is deleted and made again.
# AnimMontageFactory stores the clip length without the clip RateScale, and PostLoad corrects it, so each
# montage is reloaded once after it is saved.
import json

import unreal

ANIMATION_FOLDER = '/Game/_BossFight/Player/Animation'
ABILITY_FOLDER = '/Game/_BossFight/Player/Abilities'
DATA_FOLDER = '/Game/_BossFight/Player/Data'
PLAYER = '/Game/_BossFight/Player/BP_PlayerCharacter'

HIT_REACTION_BLEND_IN_SECONDS = 0.0
HIT_REACTION_BLEND_OUT_SECONDS = 0.2
DEATH_BLEND_IN_SECONDS = 0.0
DEATH_BLEND_OUT_SECONDS = 0.2
DEATH_RATE_SCALE = 0.65
DEATH_REST_NOTIFY = 'DeathRest'
DEATH_REST_TRACK = 'DeathRest'
DEATH_REST_SECONDS = 1.75
DODGE_CANCEL_SECONDS = 0.5
LATE_CANCEL_SECONDS = 0.7

HIT_REACTION_WINDOWS = [
    ('CancelWindowDodge', 'State.CancelWindow.Dodge', DODGE_CANCEL_SECONDS, None),
    ('CancelWindowAttack', 'State.CancelWindow.Attack', LATE_CANCEL_SECONDS, None),
    ('CancelWindowMove', 'State.CancelWindow.Move', LATE_CANCEL_SECONDS, None),
    ('DodgeInputWindow', 'State.InputWindow.Dodge', 0.0, DODGE_CANCEL_SECONDS),
]

HIT_REACTION_MONTAGES = {
    'FRONT': {'montage': 'AM_Player_HitReact_F', 'clip': 'AS_Player_Hurt_Light_F'},
    'BACK': {'montage': 'AM_Player_HitReact_B', 'clip': 'AS_Player_Hurt_Light_B'},
    'LEFT': {'montage': 'AM_Player_HitReact_L', 'clip': 'AS_Player_Hurt_Light_L'},
    'RIGHT': {'montage': 'AM_Player_HitReact_R', 'clip': 'AS_Player_Hurt_Light_R'},
}
DEATH_MONTAGE = {'montage': 'AM_Player_Death', 'clip': 'AS_Player_Die_01'}

HIT_REACTION_ABILITY = 'GA_Player_HitReaction'
DEATH_ABILITY = 'GA_Player_Death'

DAMAGE_REACTION_DATA = 'DA_DamageReaction'
DAMAGE_REACTION_VALUES = {
    'HitDirectionFrontLimit': 45.0,
    'HitDirectionBackLimit': 135.0,
    'LieSeconds': 0.3,
    'DissolveSeconds': 2.0,
    'RespawnWaitSeconds': 0.5,
}


async def _set(call_tool, path, values):
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': path}, values=json.dumps(values))


def _source_clip_name(montage):
    for track in montage.get_editor_property('slot_anim_tracks'):
        for segment in track.get_editor_property('anim_track').get_editor_property('anim_segments'):
            reference = segment.get_editor_property('anim_reference')
            if reference:
                return reference.get_name()
    return None


def _find_or_create_montage(entry):
    path = '%s/%s' % (ANIMATION_FOLDER, entry['montage'])
    montage = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if montage and _source_clip_name(montage) != entry['clip']:
        if not unreal.EditorAssetLibrary.delete_asset(path):
            raise RuntimeError('could not delete ' + path)
        montage = None
        unreal.SystemLibrary.collect_garbage()
    if not montage:
        factory = unreal.AnimMontageFactory()
        factory.set_editor_property('source_animation', unreal.load_asset('%s/%s' % (ANIMATION_FOLDER, entry['clip'])))
        montage = unreal.AssetToolsHelpers.get_asset_tools().create_asset(entry['montage'], ANIMATION_FOLDER, unreal.AnimMontage, factory)
        if not montage:
            raise RuntimeError('could not create ' + path)
    return montage


def _set_blend(montage, blend_in, blend_out):
    for name, seconds in (('blend_in', blend_in), ('blend_out', blend_out)):
        blend = montage.get_editor_property(name)
        blend.set_editor_property('blend_time', seconds)
        montage.set_editor_property(name, blend)


def _add_windows(montage, length):
    anim = unreal.AnimationLibrary
    tracks = [str(track) for track in anim.get_animation_notify_track_names(montage)]
    windows = []
    for track, tag, start, end in HIT_REACTION_WINDOWS:
        if track in tracks:
            anim.remove_animation_notify_events_by_track(montage, track)
        else:
            anim.add_animation_notify_track(montage, track)
        end = length if end is None else end
        window = anim.add_animation_notify_state_event(montage, track, start, end - start, unreal.BFAnimNotifyState_GrantTag)
        if not window:
            raise RuntimeError('could not add %s to %s' % (track, montage.get_path_name()))
        windows.append((window, tag))
    return windows


def _reload_so_post_load_applies_clip_rate_scale(montage):
    path = montage.get_path_name()
    unreal.EditorLoadingAndSavingUtils.reload_packages([montage.get_outermost()])
    montage = unreal.load_asset(path)
    unreal.EditorAssetLibrary.save_loaded_asset(montage, False)
    return montage


def _report(montage):
    events = unreal.AnimationLibrary.get_animation_notify_events(montage)
    windows = []
    for event in events:
        state = event.get_editor_property('notify_state_class')
        if not state or state.get_class() != unreal.BFAnimNotifyState_GrantTag.static_class():
            continue
        start = unreal.AnimationLibrary.get_anim_notify_event_trigger_time(event)
        tag = str(state.get_editor_property('granted_tag').get_editor_property('tag_name'))
        windows.append((tag, round(start, 4), round(start + unreal.AnimationLibrary.get_anim_notify_event_duration(event), 4)))
    clip = unreal.load_asset('%s/%s' % (ANIMATION_FOLDER, _source_clip_name(montage)))
    return {
        'clip': _source_clip_name(montage),
        'clip_root_motion': clip.get_editor_property('enable_root_motion') if clip else None,
        'length': round(montage.get_play_length(), 4),
        'blend': (montage.get_editor_property('blend_in').get_editor_property('blend_time'), montage.get_editor_property('blend_out').get_editor_property('blend_time')),
        'auto_blend_out': montage.get_editor_property('enable_auto_blend_out'),
        'windows': sorted(windows, key=lambda w: (w[1], w[0])),
        'slots': [str(track.get_editor_property('slot_name')) for track in montage.get_editor_property('slot_anim_tracks')],
    }


async def _build_hit_reaction_montage(call_tool, entry, saved, report):
    montage = _find_or_create_montage(entry)
    _set_blend(montage, HIT_REACTION_BLEND_IN_SECONDS, HIT_REACTION_BLEND_OUT_SECONDS)
    montage.set_editor_property('enable_auto_blend_out', True)
    length = unreal.load_asset('%s/%s' % (ANIMATION_FOLDER, entry['clip'])).get_play_length()
    for window, tag in _add_windows(montage, length):
        await _set(call_tool, window.get_path_name(), {'GrantedTag': {'tagName': tag}})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(montage, False))
    montage = _reload_so_post_load_applies_clip_rate_scale(montage)
    report[entry['montage']] = _report(montage)
    return montage


def _add_rest_notify(montage):
    anim = unreal.AnimationLibrary
    if DEATH_REST_TRACK in [str(track) for track in anim.get_animation_notify_track_names(montage)]:
        anim.remove_animation_notify_events_by_track(montage, DEATH_REST_TRACK)
    else:
        anim.add_animation_notify_track(montage, DEATH_REST_TRACK)
    notify = anim.add_animation_notify_event(montage, DEATH_REST_TRACK, DEATH_REST_SECONDS, unreal.AnimNotify_PlayMontageNotify)
    if not notify:
        raise RuntimeError('could not add %s to %s' % (DEATH_REST_NOTIFY, montage.get_path_name()))
    notify.set_editor_property('notify_name', DEATH_REST_NOTIFY)


def _rest_notifies(montage):
    found = []
    for event in unreal.AnimationLibrary.get_animation_notify_events(montage):
        notify = event.get_editor_property('notify')
        if notify and notify.get_class() == unreal.AnimNotify_PlayMontageNotify.static_class():
            found.append((str(notify.get_editor_property('notify_name')), round(unreal.AnimationLibrary.get_anim_notify_event_trigger_time(event), 4)))
    return found


def _build_death_montage(saved, report):
    montage = _find_or_create_montage(DEATH_MONTAGE)
    _set_blend(montage, DEATH_BLEND_IN_SECONDS, DEATH_BLEND_OUT_SECONDS)
    montage.set_editor_property('enable_auto_blend_out', False)
    montage.set_editor_property('rate_scale', DEATH_RATE_SCALE)
    _add_rest_notify(montage)
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(montage, False))
    montage = _reload_so_post_load_applies_clip_rate_scale(montage)
    report[DEATH_MONTAGE['montage']] = _report(montage)
    report[DEATH_MONTAGE['montage']]['rate_scale'] = round(montage.get_editor_property('rate_scale'), 4)
    report[DEATH_MONTAGE['montage']]['rest_notifies'] = _rest_notifies(montage)
    return montage


def _find_or_create_ability(name, parent_class):
    path = '%s/%s' % (ABILITY_FOLDER, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', parent_class)
    blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, ABILITY_FOLDER, unreal.Blueprint, factory)
    if not blueprint:
        raise RuntimeError('could not create ' + path)
    return blueprint


def _find_or_create_data(name, data_class):
    path = '%s/%s' % (DATA_FOLDER, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', data_class)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, DATA_FOLDER, data_class, factory)
    if not asset:
        raise RuntimeError('could not create ' + path)
    return asset


def _cdo(name):
    return '%s/%s.Default__%s_C' % (ABILITY_FOLDER, name, name)


def _class_path(name):
    return '%s/%s.%s_C' % (ABILITY_FOLDER, name, name)


async def build_player_hit_reaction(call_tool):
    saved = []
    report = {}

    data = _find_or_create_data(DAMAGE_REACTION_DATA, unreal.BFDamageReactionSettings)
    await _set(call_tool, data.get_path_name(), DAMAGE_REACTION_VALUES)
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(data, False))
    report[DAMAGE_REACTION_DATA] = {name: data.get_editor_property(name) for name in ('hit_direction_front_limit', 'hit_direction_back_limit', 'lie_seconds', 'dissolve_seconds', 'respawn_wait_seconds')}

    montages = {}
    for direction, entry in HIT_REACTION_MONTAGES.items():
        montages[getattr(unreal.BFHitDirection, direction)] = await _build_hit_reaction_montage(call_tool, entry, saved, report)
    death_montage = _build_death_montage(saved, report)

    hit_reaction = _find_or_create_ability(HIT_REACTION_ABILITY, unreal.BFHitReactionAbility)
    unreal.find_object(None, _cdo(HIT_REACTION_ABILITY)).set_editor_property('hit_reaction_montages', montages)
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': hit_reaction.get_path_name()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(hit_reaction, False))

    death = _find_or_create_ability(DEATH_ABILITY, unreal.BFDeathAbility)
    await _set(call_tool, _cdo(DEATH_ABILITY), {'DeathMontage': {'refPath': death_montage.get_path_name()}, 'RestNotifyName': DEATH_REST_NOTIFY})
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': death.get_path_name()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(death, False))

    hit_reaction_cdo = unreal.find_object(None, _cdo(HIT_REACTION_ABILITY))
    report[HIT_REACTION_ABILITY] = {str(k): v.get_name() for k, v in hit_reaction_cdo.get_editor_property('hit_reaction_montages').items()}
    death_cdo = unreal.find_object(None, _cdo(DEATH_ABILITY))
    report[DEATH_ABILITY] = {'montage': death_cdo.get_editor_property('death_montage').get_name(), 'rest_notify': str(death_cdo.get_editor_property('rest_notify_name'))}

    player_cdo = '%s.Default__BP_PlayerCharacter_C' % PLAYER
    grants = [
        {'ability': {'refPath': _class_path(HIT_REACTION_ABILITY)}},
        {'ability': {'refPath': _class_path(DEATH_ABILITY)}},
    ]
    current = json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': player_cdo}, properties=['StartupAbilities']))['StartupAbilities']
    new_classes = {grant['ability']['refPath'] for grant in grants}
    kept = [grant for grant in current if grant['ability'] and grant['ability']['refPath'] not in new_classes]
    await _set(call_tool, player_cdo, {'StartupAbilities': []})
    await _set(call_tool, player_cdo, {'StartupAbilities': kept + grants, 'DamageReactionSettings': {'refPath': data.get_path_name()}})
    player = unreal.load_asset(PLAYER)
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': player.get_path_name()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(player, False))

    after = json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': player_cdo}, properties=['StartupAbilities', 'DamageReactionSettings']))
    report['player'] = after
    report['saved'] = saved
    return report
