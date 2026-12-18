# Builds the damage effect, the hit feel settings and the hit stop cue, and wires them to the Light Attack ability.
# Also writes the Training Dummy's HP refill delay.
# Run in the editor with Tools\Editor.ps1 python after PlayerAbilities/build_player_attacks.py:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/Combat/build_damage_and_hit_feel.py', encoding='utf-8').read())
#   result = await build_damage_and_hit_feel(call_tool)
# The values are the proposals of spec 2026-12-08-melee-attack-foundation ("제안값"). The user tunes them at the M1 gate.
# HIT_SHAKE_FREQUENCY is not in the proposal table. It is provisional. 0 gives a single decaying push.
# Running it again keeps one asset each and writes the same values.
import json

import unreal

SHARED_FOLDER = '/Game/_BossFight/Shared'
ABILITY_FOLDER = '/Game/_BossFight/Player/Abilities'
DUMMY_FOLDER = '/Game/_BossFight/TrainingDummy'

DAMAGE_EFFECT = 'GE_Damage'
HIT_FEEL = 'DA_HitFeel'
HIT_STOP_CUE = 'GC_HitStop'
HIT_STOP_TAG = 'GameplayCue.HitStop'
ATTACK_ABILITY = 'GA_Player_AttackLight'
DUMMY = 'BP_TrainingDummy'
DAMAGE_EXECUTION = '/Script/BossFight.BFDamageExecution'

HIT_STOP_SECONDS = {'LIGHT': 0.05, 'MEDIUM': 0.08}
HIT_STOP_TIME_DILATION = 0.05
HIT_SHAKE_AMPLITUDE = 3.0
HIT_SHAKE_FREQUENCY = 30.0
DUMMY_HP_REFILL_DELAY_SECONDS = 3.0


def _cdo(folder, name):
    return '%s/%s.Default__%s_C' % (folder, name, name)


def _class(folder, name):
    return '%s/%s.%s_C' % (folder, name, name)


async def _set(call_tool, path, values):
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': path}, values=json.dumps(values))


async def _get(call_tool, path, names):
    return json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': path}, properties=names))


async def _compile_and_save(call_tool, blueprint, saved):
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()})
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False))


def _find_or_create_blueprint(folder, name, parent_class):
    path = '%s/%s' % (folder, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', parent_class)
    blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Blueprint, factory)
    if not blueprint:
        raise RuntimeError('could not create ' + path)
    return blueprint


def _find_or_create_data(folder, name, data_class):
    path = '%s/%s' % (folder, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', data_class)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, data_class, factory)
    if not asset:
        raise RuntimeError('could not create ' + path)
    return asset


def _registry_cue_name():
    data = unreal.AssetRegistryHelpers.get_asset_registry().get_asset_by_object_path('%s/%s.%s' % (SHARED_FOLDER, HIT_STOP_CUE, HIT_STOP_CUE))
    return data.get_tag_value('GameplayCueName')


async def build_damage_and_hit_feel(call_tool):
    saved = []

    effect = _find_or_create_blueprint(SHARED_FOLDER, DAMAGE_EFFECT, unreal.GameplayEffect)
    effect_cdo = _cdo(SHARED_FOLDER, DAMAGE_EFFECT)
    await _set(call_tool, effect_cdo, {'GEComponents': [], 'Modifiers': [], 'Executions': [], 'DurationPolicy': 'Instant'})
    await _set(call_tool, effect_cdo, {'Executions': [{'calculationClass': {'refPath': DAMAGE_EXECUTION}}]})
    await _compile_and_save(call_tool, effect, saved)

    hit_feel = _find_or_create_data(SHARED_FOLDER, HIT_FEEL, unreal.BFHitFeelSettings)
    hit_feel.set_editor_property('hit_stop_seconds', {getattr(unreal.BFAttackWeight, weight): seconds for weight, seconds in HIT_STOP_SECONDS.items()})
    hit_feel.set_editor_property('hit_stop_time_dilation', HIT_STOP_TIME_DILATION)
    hit_feel.set_editor_property('hit_shake_amplitude', HIT_SHAKE_AMPLITUDE)
    hit_feel.set_editor_property('hit_shake_frequency', HIT_SHAKE_FREQUENCY)
    saved.append(unreal.EditorAssetLibrary.save_loaded_asset(hit_feel, False))

    cue = _find_or_create_blueprint(SHARED_FOLDER, HIT_STOP_CUE, unreal.BFGameplayCueNotify_HitStop)
    cue_cdo = _cdo(SHARED_FOLDER, HIT_STOP_CUE)
    await _set(call_tool, cue_cdo, {'GameplayCueTag': {'tagName': HIT_STOP_TAG}, 'HitFeelSettings': {'refPath': hit_feel.get_path_name()}})
    await _compile_and_save(call_tool, cue, saved)

    await _set(call_tool, _cdo(ABILITY_FOLDER, ATTACK_ABILITY), {'DamageEffect': {'refPath': _class(SHARED_FOLDER, DAMAGE_EFFECT)}})
    await _compile_and_save(call_tool, unreal.load_asset('%s/%s' % (ABILITY_FOLDER, ATTACK_ABILITY)), saved)

    await _set(call_tool, _cdo(DUMMY_FOLDER, DUMMY), {'HPRefillDelaySeconds': DUMMY_HP_REFILL_DELAY_SECONDS})
    await _compile_and_save(call_tool, unreal.load_asset('%s/%s' % (DUMMY_FOLDER, DUMMY)), saved)

    hit_feel = unreal.load_asset('%s/%s' % (SHARED_FOLDER, HIT_FEEL))
    return {
        'saved': saved,
        'damage_effect': await _get(call_tool, effect_cdo, ['DurationPolicy', 'Modifiers', 'Executions', 'GEComponents']),
        'hit_feel': {
            'hit_stop_seconds': {str(k): round(v, 4) for k, v in hit_feel.get_editor_property('hit_stop_seconds').items()},
            'hit_stop_time_dilation': round(hit_feel.get_editor_property('hit_stop_time_dilation'), 4),
            'hit_shake_amplitude': round(hit_feel.get_editor_property('hit_shake_amplitude'), 4),
            'hit_shake_frequency': round(hit_feel.get_editor_property('hit_shake_frequency'), 4),
        },
        'cue': await _get(call_tool, cue_cdo, ['GameplayCueTag', 'HitFeelSettings']),
        'cue_registry_name': _registry_cue_name(),
        'ability': await _get(call_tool, _cdo(ABILITY_FOLDER, ATTACK_ABILITY), ['DamageEffect']),
        'dummy': await _get(call_tool, _cdo(DUMMY_FOLDER, DUMMY), ['HPRefillDelaySeconds']),
    }
