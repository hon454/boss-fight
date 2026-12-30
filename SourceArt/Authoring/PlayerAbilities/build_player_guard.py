# Builds the guard: the guard hit and Guard Break montages, IA_Guard and its keys,
# the guard abilities, DA_Player_Shield, the guard half angle in DA_DamageReaction, and grants them to BP_PlayerCharacter
# (spec 2026-12-09-guard-and-guard-break AC1, AC3 ~ AC5).
# Run in the editor with Tools\Editor.ps1 python after duplicate_player_clips.py, then build_player_stamina.py for the guard effects
# and build_player_locomotion.py build_player_anim_blueprint for the upper body layer:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerAbilities/build_player_guard.py', encoding='utf-8').read())
#   result = await build_player_guard(call_tool)
# The guard pose is not a montage. ABP_Player plays Guard_Begin, Guard_Idle and Guard_End in a state machine on its upper body
# layer. The guard hit and Guard Break montages play on the default slot, over the whole body.
# Guard_Hit_01 (small) and Guard_Hit_02 (large, 181.5 cm back) are picked by the attack definition's GuardHitSize.
# Guard Break opens the dodge Cancel Window at GUARD_BREAK_DODGE_CANCEL; everything else waits for the montage end (2.0 s).
# Its blend out starts at the clip end (BlendOutTriggerTime 0) and UBFGuardBreakAbility ends there, so Guard Break lasts the
# clip length; with the default trigger the blend out would end the ability 0.05 s late or, bound to it, 0.2 s early.
# Running it again rewrites the tracks and values.
# AnimMontageFactory stores the clip length without the clip RateScale, and PostLoad corrects it, so each
# montage is reloaded once after it is saved (same as build_player_hit_reaction.py).
import json

import unreal

ANIMATION_FOLDER = '/Game/_BossFight/Player/Animation'
MONTAGE_FOLDER = '/Game/_BossFight/Player/Montages'
ABILITY_FOLDER = '/Game/_BossFight/Player/Abilities'
DATA_FOLDER = '/Game/_BossFight/Player/Data'
INPUT_FOLDER = '/Game/_BossFight/Input'
PLAYER = '/Game/_BossFight/Player/BP_PlayerCharacter'

GUARD_BREAK_DODGE_CANCEL = 1.5

GUARD_HIT_BLEND_IN_SECONDS = 0.1
GUARD_HIT_BLEND_OUT_SECONDS = 0.2
GUARD_BREAK_BLEND_IN_SECONDS = 0.0
GUARD_BREAK_BLEND_OUT_SECONDS = 0.2
GUARD_BREAK_BLEND_OUT_TRIGGER_SECONDS = 0.0

GUARD_HIT_MONTAGES = {
    'SMALL': {'montage': 'AM_Player_GuardHit_Small', 'clip': 'AS_Player_Guard_Hit_01'},
    'LARGE': {'montage': 'AM_Player_GuardHit_Large', 'clip': 'AS_Player_Guard_Hit_02'},
}
GUARD_BREAK_MONTAGE = {'montage': 'AM_Player_GuardBreak', 'clip': 'AS_Player_Guard_Break'}
GUARD_BREAK_WINDOWS = [
    ('CancelWindowDodge', 'State.CancelWindow.Dodge', GUARD_BREAK_DODGE_CANCEL),
]

GUARD_ABILITY = 'GA_Player_Guard'
GUARD_HIT_ABILITY = 'GA_Player_GuardHit'
GUARD_BREAK_ABILITY = 'GA_Player_GuardBreak'

ACTION = 'IA_Guard'
CONTEXT = INPUT_FOLDER + '/IMC_Player'
CONFIG = INPUT_FOLDER + '/DA_InputConfig'
INPUT_TAG = 'InputTag.Guard'
KEYS = ['RightMouseButton', 'Gamepad_LeftShoulder']

SHIELD_DATA = 'DA_Player_Shield'
GUARD_NEGATION_PHYSICAL = 0.8
# Half of the physical one, so the shield does not stop the breath (approved balance value, spec 2026-12-12-dragon-phase1-patterns).
GUARD_NEGATION_FIRE = GUARD_NEGATION_PHYSICAL * 0.5
SHIELD_VALUES = {'GuardedDamageNegationPhysical': GUARD_NEGATION_PHYSICAL, 'GuardedDamageNegationFire': GUARD_NEGATION_FIRE}
DAMAGE_REACTION_DATA = 'DA_DamageReaction'
GUARD_HALF_ANGLE = 90.0
# A blocked hit may take Stamina below 0 down to -GUARD_STAMINA_FLOOR_SCALE x MaxStamina (user, 2026-12-09). Other costs stop at 0.
GUARD_STAMINA_FLOOR_SCALE = 1.0


def _clip(name):
    return unreal.load_asset('%s/%s' % (ANIMATION_FOLDER, name))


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
        factory.set_editor_property('source_animation', _clip(entry['clip']))
        montage = unreal.AssetToolsHelpers.get_asset_tools().create_asset(entry['montage'], MONTAGE_FOLDER, unreal.AnimMontage, factory)
        if not montage:
            raise RuntimeError('could not create ' + path)
    return montage


def _set_blend(montage, blend_in, blend_out):
    for name, seconds in (('blend_in', blend_in), ('blend_out', blend_out)):
        blend = montage.get_editor_property(name)
        blend.set_editor_property('blend_time', seconds)
        montage.set_editor_property(name, blend)


def _reload_so_post_load_applies_clip_rate_scale(montage):
    path = montage.get_path_name()
    unreal.EditorLoadingAndSavingUtils.reload_packages([montage.get_outermost()])
    montage = unreal.load_asset(path)
    unreal.EditorAssetLibrary.save_loaded_asset(montage, False)
    return montage


def _report_montage(montage):
    windows = []
    for event in unreal.AnimationLibrary.get_animation_notify_events(montage):
        state = event.get_editor_property('notify_state_class')
        if not state or state.get_class() != unreal.BFAnimNotifyState_GrantTag.static_class():
            continue
        start = unreal.AnimationLibrary.get_anim_notify_event_trigger_time(event)
        tag = str(state.get_editor_property('granted_tag').get_editor_property('tag_name'))
        windows.append((tag, round(start, 4), round(start + unreal.AnimationLibrary.get_anim_notify_event_duration(event), 4)))
    clip = _clip(_source_clip_name(montage))
    return {
        'clip': _source_clip_name(montage),
        'clip_root_motion': clip.get_editor_property('enable_root_motion') if clip else None,
        'length': round(montage.get_play_length(), 4),
        'blend': (montage.get_editor_property('blend_in').get_editor_property('blend_time'), montage.get_editor_property('blend_out').get_editor_property('blend_time')),
        'blend_out_trigger': montage.get_editor_property('blend_out_trigger_time'),
        'windows': sorted(windows, key=lambda w: (w[1], w[0])),
        'slots': [str(track.get_editor_property('slot_name')) for track in montage.get_editor_property('slot_anim_tracks')],
    }


async def _build_montage(call_tool, entry, blend_in, blend_out, windows, saved, report, blend_out_trigger=-1.0):
    montage = _find_or_create_montage(entry)
    _set_blend(montage, blend_in, blend_out)
    montage.set_editor_property('enable_auto_blend_out', True)
    montage.set_editor_property('blend_out_trigger_time', blend_out_trigger)
    anim = unreal.AnimationLibrary
    length = _clip(entry['clip']).get_play_length()
    tracks = [str(track) for track in anim.get_animation_notify_track_names(montage)]
    states = []
    for track, tag, start in windows:
        if track in tracks:
            anim.remove_animation_notify_events_by_track(montage, track)
        else:
            anim.add_animation_notify_track(montage, track)
        state = anim.add_animation_notify_state_event(montage, track, start, length - start, unreal.BFAnimNotifyState_GrantTag)
        if not state:
            raise RuntimeError('could not add %s to %s' % (track, entry['montage']))
        states.append((state, tag))
    for state, tag in states:
        await _set(call_tool, state.get_path_name(), {'GrantedTag': {'tagName': tag}})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(montage, False))
    montage = _reload_so_post_load_applies_clip_rate_scale(montage)
    report[entry['montage']] = _report_montage(montage)
    return montage


def _find_or_create(folder, name, asset_class, factory):
    path = '%s/%s' % (folder, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, asset_class, factory)
    if not asset:
        raise RuntimeError('could not create ' + path)
    return asset


def _ability(name, parent_class):
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', parent_class)
    return _find_or_create(ABILITY_FOLDER, name, unreal.Blueprint, factory)


def _data(name, data_class):
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', data_class)
    return _find_or_create(DATA_FOLDER, name, data_class, factory)


def _cdo(name):
    return '%s/%s.Default__%s_C' % (ABILITY_FOLDER, name, name)


def _class_path(name):
    return '%s/%s.%s_C' % (ABILITY_FOLDER, name, name)


def _tag_name(mapping):
    return str(unreal.GameplayTagLibrary.get_tag_name(mapping.get_editor_property('input_tag')))


async def _build_input(call_tool, saved):
    action = _find_or_create(INPUT_FOLDER, ACTION, unreal.InputAction, unreal.InputAction_Factory())
    action.set_editor_property('value_type', unreal.InputActionValueType.BOOLEAN)

    context = unreal.load_asset(CONTEXT)
    mappings = context.get_editor_property('default_key_mappings').get_editor_property('mappings')
    for key_name in KEYS:
        users = [m.action.get_name() for m in mappings if str(m.key.get_editor_property('key_name')) == key_name and m.action != action]
        if users:
            raise RuntimeError('%s is already mapped to %s' % (key_name, users))
    mapped = {str(m.key.get_editor_property('key_name')) for m in mappings if m.action == action}
    for key_name in KEYS:
        if key_name not in mapped:
            key = unreal.Key()
            key.set_editor_property('key_name', key_name)
            context.map_key(action, key)
    for m in list(context.get_editor_property('default_key_mappings').get_editor_property('mappings')):
        if m.action == action and str(m.key.get_editor_property('key_name')) not in KEYS:
            context.unmap_key(action, m.key)

    config = unreal.load_asset(CONFIG)
    entries = []
    found = False
    for mapping in config.get_editor_property('ability_input_mappings'):
        mapped_action = mapping.get_editor_property('input_action')
        if mapped_action == action:
            if found:
                continue
            found = True
            tag = INPUT_TAG
        else:
            tag = _tag_name(mapping)
        entries.append({'InputAction': {'refPath': mapped_action.get_path_name()} if mapped_action else None, 'InputTag': {'TagName': tag}})
    if not found:
        entries.append({'InputAction': {'refPath': action.get_path_name()}, 'InputTag': {'TagName': INPUT_TAG}})
    for value in ([], entries):
        await _set(call_tool, config.get_path_name(), {'AbilityInputMappings': value})

    saved.extend(unreal.EditorAssetLibrary.save_loaded_asset(asset, False) for asset in (action, context, config))
    return {
        'keys': sorted(str(m.key.get_editor_property('key_name')) for m in context.get_editor_property('default_key_mappings').get_editor_property('mappings') if m.action == action),
        'ability': [(_tag_name(m), m.get_editor_property('input_action').get_name() if m.get_editor_property('input_action') else None)
                    for m in config.get_editor_property('ability_input_mappings')],
    }


async def build_player_guard(call_tool):
    saved = []
    report = {}

    hit_montages = {}
    for size, entry in GUARD_HIT_MONTAGES.items():
        hit_montages[getattr(unreal.BFGuardHitSize, size)] = await _build_montage(call_tool, entry, GUARD_HIT_BLEND_IN_SECONDS, GUARD_HIT_BLEND_OUT_SECONDS, [], saved, report)
    break_montage = await _build_montage(call_tool, GUARD_BREAK_MONTAGE, GUARD_BREAK_BLEND_IN_SECONDS, GUARD_BREAK_BLEND_OUT_SECONDS, GUARD_BREAK_WINDOWS, saved, report,
                                        GUARD_BREAK_BLEND_OUT_TRIGGER_SECONDS)

    report['input'] = await _build_input(call_tool, saved)

    guard = _ability(GUARD_ABILITY, unreal.BFGuardAbility)
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': guard.get_path_name()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(guard, False))

    guard_hit = _ability(GUARD_HIT_ABILITY, unreal.BFGuardHitAbility)
    unreal.find_object(None, _cdo(GUARD_HIT_ABILITY)).set_editor_property('guard_hit_montages', hit_montages)
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': guard_hit.get_path_name()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(guard_hit, False))

    guard_break = _ability(GUARD_BREAK_ABILITY, unreal.BFGuardBreakAbility)
    await _set(call_tool, _cdo(GUARD_BREAK_ABILITY), {'GuardBreakMontage': {'refPath': break_montage.get_path_name()}})
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': guard_break.get_path_name()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(guard_break, False))

    shield = _data(SHIELD_DATA, unreal.BFShieldDefinition)
    await _set(call_tool, shield.get_path_name(), SHIELD_VALUES)
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(shield, False))

    damage_reaction = unreal.load_asset('%s/%s' % (DATA_FOLDER, DAMAGE_REACTION_DATA))
    await _set(call_tool, damage_reaction.get_path_name(), {'GuardHalfAngle': GUARD_HALF_ANGLE, 'GuardStaminaFloorScale': GUARD_STAMINA_FLOOR_SCALE})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(damage_reaction, False))

    player_cdo = '%s.Default__BP_PlayerCharacter_C' % PLAYER
    grants = [
        {'ability': {'refPath': _class_path(GUARD_ABILITY)}, 'inputTag': {'tagName': INPUT_TAG}},
        {'ability': {'refPath': _class_path(GUARD_HIT_ABILITY)}},
        {'ability': {'refPath': _class_path(GUARD_BREAK_ABILITY)}},
    ]
    current = json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': player_cdo}, properties=['StartupAbilities']))['StartupAbilities']
    # A guard ability that is already granted keeps its place in the list. A missing one goes to the end.
    missing = {grant['ability']['refPath']: grant for grant in grants}
    startup = [missing.pop(grant['ability']['refPath'], grant) for grant in current if grant['ability']] + list(missing.values())
    await _set(call_tool, player_cdo, {'StartupAbilities': []})
    await _set(call_tool, player_cdo, {'StartupAbilities': startup, 'ShieldDefinition': {'refPath': shield.get_path_name()}})
    player = unreal.load_asset(PLAYER)
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': player.get_path_name()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(player, False))

    guard_hit_cdo = unreal.find_object(None, _cdo(GUARD_HIT_ABILITY))
    report[GUARD_HIT_ABILITY] = {str(k): v.get_name() for k, v in guard_hit_cdo.get_editor_property('guard_hit_montages').items()}
    report[GUARD_BREAK_ABILITY] = unreal.find_object(None, _cdo(GUARD_BREAK_ABILITY)).get_editor_property('guard_break_montage').get_name()
    report[SHIELD_DATA] = {name: shield.get_editor_property(name) for name in ('guarded_damage_negation_physical', 'guarded_damage_negation_fire')}
    report[DAMAGE_REACTION_DATA] = damage_reaction.get_editor_property('guard_half_angle')
    report['player'] = json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': player_cdo},
                                                  properties=['StartupAbilities', 'ShieldDefinition', 'GuardCostEffect', 'StartupEffects', 'StaminaRegenHoldTags']))
    report['saved'] = saved
    return report
