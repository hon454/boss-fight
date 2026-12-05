# Builds the Dodge Roll and Backstep montages and abilities and grants them to BP_PlayerCharacter.
# Run through unreal-mcp execute_python after duplicate_player_clips.py:
#   exec(open(r'G:/BossFight/SourceArt/Authoring/PlayerAnimation/build_player_dodge.py', encoding='utf-8').read())
#   result = await build_player_dodge(call_tool)
# I-Frames start on the first frame.
# AnimMontageFactory stores the clip length without the clip RateScale, and PostLoad corrects it, so each
# montage is reloaded once after it is saved.
import json

import unreal

ANIMATION_FOLDER = '/Game/_BossFight/Player/Animation'
ABILITY_FOLDER = '/Game/_BossFight/Player/Abilities'
PLAYER = '/Game/_BossFight/Player/BP_PlayerCharacter'
NOTIFY_TRACK = 'IFrames'
IFRAMES_TAG = 'State.IFrames'

BLEND_IN_SECONDS = 0.1
BLEND_OUT_SECONDS = 0.2

DODGES = [
    {
        'montage': 'AM_Player_DodgeRoll',
        'clip': 'AS_Player_Roll',
        'ability': 'GA_Player_DodgeRoll',
        'ability_tag': 'Ability.Player.Dodge.DodgeRoll',
        'input_tag': 'InputTag.Dodge.DodgeRoll',
        'turn_to_move_input': True,
        'iframes_seconds': 0.43,
    },
    {
        'montage': 'AM_Player_Backstep',
        'clip': 'AS_Player_StepBack',
        'ability': 'GA_Player_Backstep',
        'ability_tag': 'Ability.Player.Dodge.Backstep',
        'input_tag': 'InputTag.Dodge.Backstep',
        'turn_to_move_input': False,
        'iframes_seconds': 0.25,
    },
]


async def _set(call_tool, path, values):
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': path}, values=json.dumps(values))


def _montage(entry):
    path = '%s/%s' % (ANIMATION_FOLDER, entry['montage'])
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        montage = unreal.load_asset(path)
    else:
        factory = unreal.AnimMontageFactory()
        factory.set_editor_property('source_animation', unreal.load_asset('%s/%s' % (ANIMATION_FOLDER, entry['clip'])))
        montage = unreal.AssetToolsHelpers.get_asset_tools().create_asset(entry['montage'], ANIMATION_FOLDER, unreal.AnimMontage, factory)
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
    return montage, state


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


async def build_player_dodge(call_tool):
    saved = []
    grants = []
    report = {}
    for entry in DODGES:
        montage, state = _montage(entry)
        await _set(call_tool, state.get_path_name(), {'GrantedTag': {'tagName': IFRAMES_TAG}})
        saved.append(unreal.EditorAssetLibrary.save_loaded_asset(montage, False))
        montage = _reload_so_post_load_applies_clip_rate_scale(montage)

        blueprint = _ability_blueprint(entry)
        cdo = '%s/%s.Default__%s_C' % (ABILITY_FOLDER, entry['ability'], entry['ability'])
        await _set(call_tool, cdo, {
            'DodgeMontage': {'refPath': montage.get_path_name()},
            'bTurnToMoveInput': entry['turn_to_move_input'],
            'AbilityTags': {'gameplayTags': [{'tagName': entry['ability_tag']}]},
        })
        await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()})
        saved.append(unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False))
        grants.append({'ability': {'refPath': '%s/%s.%s_C' % (ABILITY_FOLDER, entry['ability'], entry['ability'])}, 'inputTag': {'tagName': entry['input_tag']}})

        event = unreal.AnimationLibrary.get_animation_notify_events(montage)
        iframes = [e for e in event if e.get_editor_property('notify_state_class') and e.get_editor_property('notify_state_class').get_class() == unreal.BFAnimNotifyState_GrantTag.static_class()]
        report[entry['montage']] = {
            'blend': (montage.get_editor_property('blend_in').get_editor_property('blend_time'), montage.get_editor_property('blend_out').get_editor_property('blend_time')),
            'iframes': [(unreal.AnimationLibrary.get_anim_notify_event_trigger_time(e), unreal.AnimationLibrary.get_anim_notify_event_duration(e)) for e in iframes],
            'slots': [str(track.get_editor_property('slot_name')) for track in montage.get_editor_property('slot_anim_tracks')],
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
