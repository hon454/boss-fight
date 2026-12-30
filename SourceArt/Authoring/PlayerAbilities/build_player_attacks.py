# Builds the Light Attack combo: three montages with their window notifies, three attack definitions,
# the melee attack ability blueprint and the weapon definition, and gives the weapon definition to BP_PlayerCharacter.
# Run in the editor with Tools\Editor.ps1 python after duplicate_player_clips.py:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerAbilities/build_player_attacks.py', encoding='utf-8').read())
#   result = await build_player_attacks(call_tool)
# The values are the proposals of spec 2026-12-08-melee-attack-foundation ("제안값"). The user tunes them at the M1 gate.
# Window times are clip times. Every Cancel Window lasts to the montage end.
# The attack Cancel Window values were tuned by the user in play (2026-12-09): attacks 1 and 2 open 0.083 s and
# attack 3 opens 0.2 s after the hit window ends.
# The dodge and move Cancel Windows keep the values of spec 2026-12-08-melee-attack-foundation.
# The guard Cancel Window opens with the move Cancel Window (spec 2026-12-09-guard-and-guard-break AC1).
# The Flask Cancel Window opens with the move Cancel Window too (spec 2026-12-09-flask-stamina-bar AC1).
# The dodge input window runs from the attack's start position to the dodge Cancel Window.
# Each window is a UBFAnimNotifyState_GrantTag on its own track. The hit window is its subclass UBFAnimNotifyState_HitWindow.
# Running it again rewrites the tracks and the values.
# AnimMontageFactory stores the clip length without the clip RateScale, and PostLoad corrects it, so each
# montage is reloaded once after it is saved (same as build_player_dodge.py).
import json

import unreal

ANIMATION_FOLDER = '/Game/_BossFight/Player/Animation'
MONTAGE_FOLDER = '/Game/_BossFight/Player/Montages'
ABILITY_FOLDER = '/Game/_BossFight/Player/Abilities'
DATA_FOLDER = '/Game/_BossFight/Player/Data'
PLAYER = '/Game/_BossFight/Player/BP_PlayerCharacter'

ABILITY = 'GA_Player_AttackLight'
ABILITY_TAG = 'Ability.Player.Attack.Light'
INPUT_TAG = 'InputTag.Attack.Light'
WEAPON = 'DA_Player_Sword'

BLEND_IN_SECONDS = 0.1
BLEND_OUT_SECONDS = 0.2

SWEEP_START = (0.0, 0.0, 17.0)
SWEEP_END = (0.0, 0.0, 116.0)
SWEEP_RADIUS = 8.0

WINDOW_TRACKS = [
    ('HitWindow', 'State.HitWindow', 'hit', 'BFAnimNotifyState_HitWindow'),
    ('TurnWindow', 'State.TurnWindow', 'turn', 'BFAnimNotifyState_GrantTag'),
    ('CancelWindowAttack', 'State.CancelWindow.Attack', 'attack_cancel', 'BFAnimNotifyState_GrantTag'),
    ('CancelWindowDodge', 'State.CancelWindow.Dodge', 'dodge_cancel', 'BFAnimNotifyState_GrantTag'),
    ('CancelWindowMove', 'State.CancelWindow.Move', 'move', 'BFAnimNotifyState_GrantTag'),
    ('CancelWindowGuard', 'State.CancelWindow.Guard', 'move', 'BFAnimNotifyState_GrantTag'),
    ('CancelWindowFlask', 'State.CancelWindow.Flask', 'move', 'BFAnimNotifyState_GrantTag'),
    ('DodgeInputWindow', 'State.InputWindow.Dodge', 'dodge_input', 'BFAnimNotifyState_GrantTag'),
]

ATTACKS = [
    {'definition': 'DA_Player_AttackLight_1', 'montage': 'AM_Player_AttackLight_1', 'clip': 'AS_Player_Attack_01',
     'start_seconds': 0.0, 'play_rate': 1.0, 'multiplier': 1.0, 'stamina': 12.0, 'weight': 'LIGHT',
     'hit': (0.400, 0.550), 'turn': (0.0, 0.350), 'attack_cancel': 0.633, 'dodge_cancel': 0.750, 'move': 1.000, 'dodge_input': (0.0, 0.750)},
    {'definition': 'DA_Player_AttackLight_2', 'montage': 'AM_Player_AttackLight_2', 'clip': 'AS_Player_Attack_02',
     'start_seconds': 0.0, 'play_rate': 1.0, 'multiplier': 1.05, 'stamina': 12.0, 'weight': 'LIGHT',
     'hit': (0.300, 0.467), 'turn': (0.0, 0.250), 'attack_cancel': 0.550, 'dodge_cancel': 0.667, 'move': 0.917, 'dodge_input': (0.0, 0.667)},
    {'definition': 'DA_Player_AttackLight_3', 'montage': 'AM_Player_AttackLight_3', 'clip': 'AS_Player_Attack_03',
     'start_seconds': 0.0, 'play_rate': 1.0, 'multiplier': 1.2, 'stamina': 14.0, 'weight': 'MEDIUM',
     'hit': (0.317, 0.450), 'turn': (0.0, 0.267), 'attack_cancel': 0.650, 'dodge_cancel': 0.650, 'move': 0.900, 'dodge_input': (0.0, 0.650)},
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


def _find_or_create_montage(entry):
    path = '%s/%s' % (MONTAGE_FOLDER, entry['montage'])
    montage = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if montage and _source_clip_name(montage) != entry['clip']:
        if not unreal.EditorAssetLibrary.delete_asset(path):
            raise RuntimeError('could not delete ' + path)
        montage = None
        unreal.SystemLibrary.collect_garbage()
    if not montage:
        clip = unreal.load_asset('%s/%s' % (ANIMATION_FOLDER, entry['clip']))
        if not clip:
            raise RuntimeError('missing clip ' + entry['clip'] + ', run duplicate_player_clips.py first')
        factory = unreal.AnimMontageFactory()
        factory.set_editor_property('source_animation', clip)
        montage = unreal.AssetToolsHelpers.get_asset_tools().create_asset(entry['montage'], MONTAGE_FOLDER, unreal.AnimMontage, factory)
        if not montage:
            raise RuntimeError('could not create ' + path)
    return montage


def _window(entry, kind, length):
    if kind in ('hit', 'turn', 'dodge_input'):
        return entry[kind]
    return (entry[kind], length)


async def _build_montage(call_tool, entry):
    montage = _find_or_create_montage(entry)
    for name, seconds in (('blend_in', BLEND_IN_SECONDS), ('blend_out', BLEND_OUT_SECONDS)):
        blend = montage.get_editor_property(name)
        blend.set_editor_property('blend_time', seconds)
        montage.set_editor_property(name, blend)

    anim = unreal.AnimationLibrary
    length = unreal.load_asset('%s/%s' % (ANIMATION_FOLDER, entry['clip'])).get_play_length()
    tracks = [str(track) for track in anim.get_animation_notify_track_names(montage)]
    states = []
    for track, tag, kind, state_class in WINDOW_TRACKS:
        if track in tracks:
            anim.remove_animation_notify_events_by_track(montage, track)
        else:
            anim.add_animation_notify_track(montage, track)
        start, end = _window(entry, kind, length)
        state = anim.add_animation_notify_state_event(montage, track, start, end - start, getattr(unreal, state_class))
        if not state:
            raise RuntimeError('could not add %s to %s' % (track, entry['montage']))
        states.append((state, tag))
    for state, tag in states:
        await _set(call_tool, state.get_path_name(), {'GrantedTag': {'tagName': tag}})

    unreal.EditorAssetLibrary.save_loaded_asset(montage, False)
    path = montage.get_path_name()
    unreal.EditorLoadingAndSavingUtils.reload_packages([montage.get_outermost()])
    montage = unreal.load_asset(path)
    unreal.EditorAssetLibrary.save_loaded_asset(montage, False)
    return montage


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


def _find_or_create_ability():
    path = '%s/%s' % (ABILITY_FOLDER, ABILITY)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', unreal.BFMeleeAttackAbility)
    blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(ABILITY, ABILITY_FOLDER, unreal.Blueprint, factory)
    if not blueprint:
        raise RuntimeError('could not create ' + path)
    return blueprint


def _tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="%s")' % name)
    return tag


def _report_montage(montage):
    anim = unreal.AnimationLibrary
    windows = []
    for event in anim.get_animation_notify_events(montage):
        state = event.get_editor_property('notify_state_class')
        if isinstance(state, unreal.BFAnimNotifyState_GrantTag):
            windows.append((state.get_class().get_name(), str(state.get_editor_property('granted_tag').get_editor_property('tag_name')),
                            round(anim.get_anim_notify_event_trigger_time(event), 4),
                            round(anim.get_anim_notify_event_trigger_time(event) + anim.get_anim_notify_event_duration(event), 4)))
    return {
        'clip': _source_clip_name(montage),
        'length': round(montage.get_play_length(), 4),
        'blend': (montage.get_editor_property('blend_in').get_editor_property('blend_time'), montage.get_editor_property('blend_out').get_editor_property('blend_time')),
        'windows': sorted(windows, key=lambda w: (w[2], w[1])),
    }


def _report_definition(definition):
    next_light = definition.get_editor_property('next_light_attack')
    return {
        'montage': definition.get_editor_property('montage').get_name(),
        'start_seconds': round(definition.get_editor_property('montage_start_seconds'), 4),
        'play_rate': round(definition.get_editor_property('play_rate'), 4),
        'multiplier': round(definition.get_editor_property('attack_multiplier'), 4),
        'stamina': round(definition.get_editor_property('stamina_cost'), 4),
        'weight': str(definition.get_editor_property('weight')),
        'next_light': next_light.get_name() if next_light else None,
    }


async def build_player_attacks(call_tool):
    saved = []
    report = {'montages': {}, 'definitions': {}}

    definitions = []
    for entry in ATTACKS:
        montage = await _build_montage(call_tool, entry)
        report['montages'][entry['montage']] = _report_montage(montage)
        definition = _find_or_create_data(entry['definition'], unreal.BFAttackDefinition)
        definition.set_editor_property('montage', montage)
        definition.set_editor_property('montage_start_seconds', entry['start_seconds'])
        definition.set_editor_property('play_rate', entry['play_rate'])
        definition.set_editor_property('attack_multiplier', entry['multiplier'])
        definition.set_editor_property('stamina_cost', entry['stamina'])
        definition.set_editor_property('weight', getattr(unreal.BFAttackWeight, entry['weight']))
        definition.set_editor_property('contact', unreal.BFAttackContact.SLASH)
        definitions.append(definition)
    for index, definition in enumerate(definitions):
        definition.set_editor_property('next_light_attack', definitions[index + 1] if index + 1 < len(definitions) else None)
        definition.set_editor_property('next_heavy_attack', None)
    for definition in definitions:
        saved.append(unreal.EditorAssetLibrary.save_loaded_asset(definition, False))
        report['definitions'][definition.get_name()] = _report_definition(definition)

    blueprint = _find_or_create_ability()
    ability_cdo = '%s/%s.Default__%s_C' % (ABILITY_FOLDER, ABILITY, ABILITY)
    await _set(call_tool, ability_cdo, {'AbilityTags': {'gameplayTags': [{'tagName': ABILITY_TAG}]}})
    unreal.find_object(None, ability_cdo).set_editor_property('attack_input', unreal.BFAttackInput.LIGHT)
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False))
    ability_class = '%s/%s.%s_C' % (ABILITY_FOLDER, ABILITY, ABILITY)

    weapon = _find_or_create_data(WEAPON, unreal.BFWeaponDefinition)
    await _set(call_tool, weapon.get_path_name(), {'Abilities': [{'ability': {'refPath': ability_class}, 'inputTag': {'tagName': INPUT_TAG}}]})
    weapon.set_editor_property('first_attacks', {_tag(INPUT_TAG): definitions[0]})
    weapon.set_editor_property('sweep_shape', unreal.BFWeaponSweepShape(start=unreal.Vector(*SWEEP_START), end=unreal.Vector(*SWEEP_END), radius=SWEEP_RADIUS))
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(weapon, False))

    player_cdo = '%s.Default__BP_PlayerCharacter_C' % PLAYER
    await _set(call_tool, player_cdo, {'WeaponDefinition': {'refPath': weapon.get_path_name()}})
    player = unreal.load_asset(PLAYER)
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': player.get_path_name()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(player, False))

    ability = unreal.find_object(None, ability_cdo)
    shape = weapon.get_editor_property('sweep_shape')
    report['ability'] = {
        'tags': json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': ability_cdo}, properties=['AbilityTags'])),
        'attack_input': str(ability.get_editor_property('attack_input')),
    }
    report['weapon'] = {
        'abilities': json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': weapon.get_path_name()}, properties=['Abilities'])),
        'first_attacks': {str(k.get_editor_property('tag_name')): v.get_name() for k, v in weapon.get_editor_property('first_attacks').items()},
        'sweep': [[v.x, v.y, v.z] for v in (shape.get_editor_property('start'), shape.get_editor_property('end'))] + [shape.get_editor_property('radius')],
    }
    report['player'] = json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': player_cdo}, properties=['WeaponDefinition']))
    report['saved'] = saved
    return report
