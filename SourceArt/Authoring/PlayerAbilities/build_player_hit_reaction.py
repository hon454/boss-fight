# Builds the player's hit reaction and death montages, their abilities and DA_DamageReaction, and grants the abilities to
# BP_PlayerCharacter (spec 2026-12-09-player-hit-reaction-death-hp-bar AC2, AC4, AC5).
# Run in the editor with Tools\Editor.ps1 python after duplicate_player_clips.py:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerAbilities/build_player_hit_reaction.py', encoding='utf-8').read())
#   result = await build_player_hit_reaction(call_tool)
# Hurt_Light_F/B/L/R are named for the side the hit comes from. Each hit reaction montage blends in over 0 s, so the
# hit frame shows the hit pose. Each has dodge and guard Cancel Windows from 0.5 s, attack and move Cancel Windows from 0.7 s,
# and a dodge input window from the start to the dodge Cancel Window. Each window is a UBFAnimNotifyState_GrantTag on its own track.
# The guard opens with the dodge, not with the attack: the dragon's breath hits every 0.75 s and the hit stop slows the montage,
# so a guard opening at 0.7 s would not be up for the next hit (spec Q-030). build_hit_reaction_montages builds only these four.
# The death montage plays Die_01 at DEATH_RATE_SCALE with auto blend out off, so it holds the last pose until the retry
# stops it. Its Montage Notify DEATH_REST_NOTIFY marks where the body comes to rest; the death ability starts the
# lie and dissolve times from it (spec 2026-12-09-player-death-presentation AC1, AC3).
# The hit grade montages (spec 2026-12-09-player-hit-grades AC2-AC7) put three segments on one slot track: the fall clip,
# the fall clip's last 1/60 s stretched over HIT_GRADE_LIE_SECONDS, and the get-up clip. No blend out runs between them,
# so the body stays down until the get-up. State.IFrames runs from 0 s to the get-up's dodge time, the dodge Cancel Window
# from there to the end, and the dodge input window from the get-up start to the dodge time.
# build_player_hit_reaction builds them and puts them on GA_Player_HitReaction (SmallBlowMontage, LargeBlowMontages,
# FaceplantMontage). assign_hit_grade_montages only puts the montages already built on the ability.
# A montage whose source clip is not the listed clip is deleted and made again.
# AnimMontageFactory stores the clip length without the clip RateScale, and PostLoad corrects it, so each
# montage is reloaded once after it is saved.
import json

import unreal

ANIMATION_FOLDER = '/Game/_BossFight/Player/Animation'
MONTAGE_FOLDER = '/Game/_BossFight/Player/Montages'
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
GUARD_CANCEL_SECONDS = 0.5
LATE_CANCEL_SECONDS = 0.7

HIT_REACTION_WINDOWS = [
    ('CancelWindowDodge', 'State.CancelWindow.Dodge', DODGE_CANCEL_SECONDS, None),
    ('CancelWindowGuard', 'State.CancelWindow.Guard', GUARD_CANCEL_SECONDS, None),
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

HIT_GRADE_LIE_SECONDS = 0.3
HIT_GRADE_HOLD_SAMPLE_SECONDS = 1.0 / 60.0
GETUP_DODGE_SECONDS = {'AS_Player_Getup_01': 1.033, 'AS_Player_Getup_02': 1.683}
HIT_GRADE_MONTAGES = {
    'SmallBlow': {'montage': 'AM_Player_SmallBlow', 'fall': 'AS_Player_Hurt_Heavy', 'getup': 'AS_Player_Getup_01'},
    'LargeBlowFront': {'montage': 'AM_Player_LargeBlow_F', 'fall': 'AS_Player_Knockdown_F', 'getup': 'AS_Player_Getup_02'},
    'LargeBlowBack': {'montage': 'AM_Player_LargeBlow_B', 'fall': 'AS_Player_Knockdown_B', 'getup': 'AS_Player_Getup_02'},
    'LargeBlowLeft': {'montage': 'AM_Player_LargeBlow_L', 'fall': 'AS_Player_Knockdown_L', 'getup': 'AS_Player_Getup_02'},
    'LargeBlowRight': {'montage': 'AM_Player_LargeBlow_R', 'fall': 'AS_Player_Knockdown_R', 'getup': 'AS_Player_Getup_02'},
    'Faceplant': {'montage': 'AM_Player_Faceplant', 'fall': 'AS_Player_Knockdown_D', 'getup': 'AS_Player_Getup_02'},
}

HIT_REACTION_ABILITY = 'GA_Player_HitReaction'
DEATH_ABILITY = 'GA_Player_Death'

DAMAGE_REACTION_DATA = 'DA_DamageReaction'
DAMAGE_REACTION_VALUES = {
    'HitDirectionFrontLimit': 45.0,
    'HitDirectionBackLimit': 135.0,
    'LieSeconds': 0.3,
    'DissolveSeconds': 2.0,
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


async def build_hit_reaction_montages(call_tool):
    saved = []
    report = {}
    montages = {}
    for direction, entry in HIT_REACTION_MONTAGES.items():
        montages[direction] = await _build_hit_reaction_montage(call_tool, entry, saved, report)
    report['saved'] = saved
    return montages, report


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


def _segment(clip, start, end, rate, position):
    # StartPos is read only from Python, so the whole segment is set from text.
    segment = unreal.AnimSegment()
    segment.import_text('(AnimReference="%s",StartPos=%f,AnimStartTime=%f,AnimEndTime=%f,AnimPlayRate=%f,LoopingCount=1)'
                        % (clip.get_path_name(), position, start, end, rate))
    return segment


def hit_grade_windows(entry):
    fall = unreal.load_asset('%s/%s' % (ANIMATION_FOLDER, entry['fall'])).get_play_length()
    getup_start = fall + HIT_GRADE_LIE_SECONDS
    dodge = getup_start + GETUP_DODGE_SECONDS[entry['getup']]
    return [
        ('IFrames', 'State.IFrames', 0.0, dodge),
        ('CancelWindowDodge', 'State.CancelWindow.Dodge', dodge, None),
        ('DodgeInputWindow', 'State.InputWindow.Dodge', getup_start, dodge),
    ]


async def _build_hit_grade_montage(call_tool, entry, folder, saved, report):
    path = '%s/%s' % (folder, entry['montage'])
    fall = unreal.load_asset('%s/%s' % (ANIMATION_FOLDER, entry['fall']))
    getup = unreal.load_asset('%s/%s' % (ANIMATION_FOLDER, entry['getup']))
    montage = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if not montage:
        factory = unreal.AnimMontageFactory()
        factory.set_editor_property('source_animation', fall)
        montage = unreal.AssetToolsHelpers.get_asset_tools().create_asset(entry['montage'], folder, unreal.AnimMontage, factory)
        if not montage:
            raise RuntimeError('could not create ' + path)
    fall_length = fall.get_play_length()
    hold = HIT_GRADE_HOLD_SAMPLE_SECONDS
    segments = [_segment(fall, 0.0, fall_length, 1.0, 0.0),
                _segment(fall, fall_length - hold, fall_length, hold / HIT_GRADE_LIE_SECONDS, fall_length),
                _segment(getup, 0.0, getup.get_play_length(), 1.0, fall_length + HIT_GRADE_LIE_SECONDS)]
    tracks = montage.get_editor_property('slot_anim_tracks')
    track = tracks[0]
    anim_track = track.get_editor_property('anim_track')
    anim_track.set_editor_property('anim_segments', segments)
    track.set_editor_property('anim_track', anim_track)
    tracks[0] = track
    montage.set_editor_property('slot_anim_tracks', tracks)
    _set_blend(montage, HIT_REACTION_BLEND_IN_SECONDS, HIT_REACTION_BLEND_OUT_SECONDS)
    montage.set_editor_property('enable_auto_blend_out', True)
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(montage, False))
    montage = _reload_so_post_load_applies_clip_rate_scale(montage)

    anim = unreal.AnimationLibrary
    tracks = [str(track) for track in anim.get_animation_notify_track_names(montage)]
    length = montage.get_play_length()
    for track, tag, start, end in hit_grade_windows(entry):
        if track in tracks:
            anim.remove_animation_notify_events_by_track(montage, track)
        else:
            anim.add_animation_notify_track(montage, track)
        end = length if end is None else end
        window = anim.add_animation_notify_state_event(montage, track, start, end - start, unreal.BFAnimNotifyState_GrantTag)
        if not window:
            raise RuntimeError('could not add %s to %s' % (track, path))
        await _set(call_tool, window.get_path_name(), {'GrantedTag': {'tagName': tag}})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(montage, False))
    montage = unreal.load_asset(path)
    entry_report = _report(montage)
    entry_report['segments'] = [(s.get_editor_property('anim_reference').get_name(), round(s.get_editor_property('start_pos'), 4),
                                 round(s.get_editor_property('anim_start_time'), 4), round(s.get_editor_property('anim_end_time'), 4),
                                 round(s.get_editor_property('anim_play_rate'), 4))
                                for s in montage.get_editor_property('slot_anim_tracks')[0].get_editor_property('anim_track').get_editor_property('anim_segments')]
    entry_report['expected_length'] = round(fall_length + HIT_GRADE_LIE_SECONDS + getup.get_play_length(), 4)
    report[entry['montage']] = entry_report
    return montage


async def build_hit_grade_montages(call_tool, folder=MONTAGE_FOLDER):
    saved = []
    report = {}
    montages = {}
    for key, entry in HIT_GRADE_MONTAGES.items():
        montages[key] = await _build_hit_grade_montage(call_tool, entry, folder, saved, report)
    report['saved'] = saved
    return montages, report


HIT_GRADE_LARGE_BLOW_DIRECTIONS = {'FRONT': 'LargeBlowFront', 'BACK': 'LargeBlowBack', 'LEFT': 'LargeBlowLeft', 'RIGHT': 'LargeBlowRight'}


def _assign_hit_grade_montages(cdo, montages):
    cdo.set_editor_property('small_blow_montage', montages['SmallBlow'])
    cdo.set_editor_property('large_blow_montages', {getattr(unreal.BFHitDirection, direction): montages[key] for direction, key in HIT_GRADE_LARGE_BLOW_DIRECTIONS.items()})
    cdo.set_editor_property('faceplant_montage', montages['Faceplant'])


def _hit_grade_report(cdo):
    return {
        'small_blow': cdo.get_editor_property('small_blow_montage').get_name(),
        'large_blow': {str(k): v.get_name() for k, v in cdo.get_editor_property('large_blow_montages').items()},
        'faceplant': cdo.get_editor_property('faceplant_montage').get_name(),
    }


async def assign_hit_grade_montages(call_tool, folder=MONTAGE_FOLDER):
    """Puts the built hit grade montages on GA_Player_HitReaction without building them again."""
    montages = {key: unreal.load_asset('%s/%s' % (folder, entry['montage'])) for key, entry in HIT_GRADE_MONTAGES.items()}
    missing = [key for key, montage in montages.items() if not montage]
    if missing:
        raise RuntimeError('missing hit grade montages: %s' % missing)
    hit_reaction = _find_or_create_ability(HIT_REACTION_ABILITY, unreal.BFHitReactionAbility)
    cdo = unreal.find_object(None, _cdo(HIT_REACTION_ABILITY))
    _assign_hit_grade_montages(cdo, montages)
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': hit_reaction.get_path_name()})
    saved = unreal.EditorAssetLibrary.save_loaded_asset(hit_reaction, False)
    cdo = unreal.find_object(None, _cdo(HIT_REACTION_ABILITY))
    return {'saved': saved, HIT_REACTION_ABILITY: _hit_grade_report(cdo)}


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
    report[DAMAGE_REACTION_DATA] = {name: data.get_editor_property(name) for name in ('hit_direction_front_limit', 'hit_direction_back_limit', 'lie_seconds', 'dissolve_seconds')}

    stagger_montages, stagger_report = await build_hit_reaction_montages(call_tool)
    montages = {getattr(unreal.BFHitDirection, direction): montage for direction, montage in stagger_montages.items()}
    saved.extend(stagger_report.pop('saved'))
    report.update(stagger_report)
    death_montage = _build_death_montage(saved, report)
    grade_montages, grade_report = await build_hit_grade_montages(call_tool)
    saved.extend(grade_report.pop('saved'))
    report['hit_grades'] = grade_report

    hit_reaction = _find_or_create_ability(HIT_REACTION_ABILITY, unreal.BFHitReactionAbility)
    unreal.find_object(None, _cdo(HIT_REACTION_ABILITY)).set_editor_property('hit_reaction_montages', montages)
    _assign_hit_grade_montages(unreal.find_object(None, _cdo(HIT_REACTION_ABILITY)), grade_montages)
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': hit_reaction.get_path_name()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(hit_reaction, False))

    death = _find_or_create_ability(DEATH_ABILITY, unreal.BFDeathAbility)
    await _set(call_tool, _cdo(DEATH_ABILITY), {'DeathMontage': {'refPath': death_montage.get_path_name()}, 'RestNotifyName': DEATH_REST_NOTIFY})
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': death.get_path_name()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(death, False))

    hit_reaction_cdo = unreal.find_object(None, _cdo(HIT_REACTION_ABILITY))
    report[HIT_REACTION_ABILITY] = {str(k): v.get_name() for k, v in hit_reaction_cdo.get_editor_property('hit_reaction_montages').items()}
    report[HIT_REACTION_ABILITY + '_grades'] = _hit_grade_report(hit_reaction_cdo)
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
