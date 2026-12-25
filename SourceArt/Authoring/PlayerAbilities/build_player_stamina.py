# Builds the Stamina GameplayEffects and wires them to the dodge abilities, the sprint, the Light Attack and BP_PlayerCharacter.
# Run in the editor with Tools\Editor.ps1 python after build_player_dodge.py and build_player_attacks.py:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerAbilities/build_player_stamina.py', encoding='utf-8').read())
#   result = await build_player_stamina(call_tool)
# rebuild_stamina_pool(call_tool) rebuilds only MaxStamina and the two regen effects.
# The values are provisional. The user raised the maximum by 20% on 2026-12-25.
# Spending Stamina restarts GE_Player_StaminaRegenDelay from ABFPlayerCharacter. While it is active the target
# carries State.StaminaRegenDelay and GE_Player_StaminaRegen is inhibited by its ongoing tag requirement.
# While the player carries one of REGEN_HOLD_TAGS (an attack, Dodge Roll or Backstep in progress), ABFPlayerCharacter also
# keeps State.StaminaRegenDelay, and restarts the delay when the last of them goes (spec 2026-12-08-melee-attack-foundation AC18).
# The Light Attack spends GE_Player_AttackCost once per attack with the attack definition's StaminaCost as SetByCaller.StaminaCost.
# A blocked hit spends GE_Player_GuardCost from ABFPlayerCharacter with the attack definition's GuardStaminaCost the same way.
# While the player guards (State.Guard), GE_Player_StaminaRegen is inhibited and GE_Player_StaminaRegenGuard ticks at
# GUARD_REGEN_SCALE of the rate. It is also inhibited by the regen delay, and resets its period when it resumes (no tick on
# raising the guard). GE_Player_StaminaRegen uses NeverReset: its 0.1 s ticks stay on one fixed schedule and a tick that falls
# while it is inhibited is skipped. With ExecuteAndResetPeriod every release of the guard ticked at once, so tapping the guard
# refilled faster than standing still (spec 2026-12-09-flask-stamina-bar AC9). With NeverReset a guard tick (half the amount)
# needs 0.1 s of guarding and takes the place of one full tick, so guarding never refills faster than idle. The first tick after
# the regen delay now comes within 0.1 s of its end instead of at once.
# A guard hit holds the regen like an attack. A Guard Break does not: its regen delay counts from the hit that emptied Stamina,
# so Stamina comes back during Guard Break and its dodge window can be used (user, 2026-12-09)
# (spec 2026-12-09-guard-and-guard-break AC1, AC4, AC5).
import json

import unreal

DATA_FOLDER = '/Game/_BossFight/Player/Data'
ABILITY_FOLDER = '/Game/_BossFight/Player/Abilities'
PLAYER = '/Game/_BossFight/Player/BP_PlayerCharacter'
STAMINA = '/Script/BossFight.BFPlayerAttributeSet:Stamina'
STAMINA_OWNER = '/Script/BossFight.BFPlayerAttributeSet'
REGEN_DELAY_TAG = 'State.StaminaRegenDelay'
REGEN_HOLD_TAGS = ['State.Attack', 'State.Dodge', 'State.GuardHit']
GUARD_TAG = 'State.Guard'
# The gauge shows no delayed fill for an effect with this asset tag.
CONTINUOUS_DRAIN_TAG = 'Effect.ContinuousDrain'
ATTACK_COST_TAG = 'SetByCaller.StaminaCost'
ATTACK_ABILITY = 'GA_Player_AttackLight'
INIT_ATTRIBUTES_EFFECT = 'GE_Player_InitAttributes'
POOL_EFFECTS = [INIT_ATTRIBUTES_EFFECT, 'GE_Player_StaminaRegen', 'GE_Player_StaminaRegenGuard']

DODGE_ROLL_COST = 20.0
BACKSTEP_COST = 12.0
SPRINT_DRAIN_PER_SECOND = 15.0
REGEN_DELAY_SECONDS = 1.0
# 126 at 54 per second fills in 2.33 s, the same as 105 at 45 (Q-076).
MAX_STAMINA = 126.0
REGEN_PER_SECOND = 54.0
PERIOD_SECONDS = 0.1
GUARD_REGEN_SCALE = 0.5

COSTS = [
    ('GE_Player_DodgeRollCost', 'GA_Player_DodgeRoll', DODGE_ROLL_COST),
    ('GE_Player_BackstepCost', 'GA_Player_Backstep', BACKSTEP_COST),
]


def _stamina_modifier(magnitude):
    return {
        'attribute': {'attributeName': 'Stamina', 'attribute': STAMINA, 'attributeOwner': {'refPath': STAMINA_OWNER}},
        'modifierOp': 'AddBase',
        'modifierMagnitude': {'magnitudeCalculationType': 'ScalableFloat', 'scalableFloatMagnitude': {'value': magnitude}},
    }


def _stamina_set_by_caller_modifier(tag):
    return {
        'attribute': {'attributeName': 'Stamina', 'attribute': STAMINA, 'attributeOwner': {'refPath': STAMINA_OWNER}},
        'modifierOp': 'AddBase',
        'modifierMagnitude': {'magnitudeCalculationType': 'SetByCaller', 'setByCallerMagnitude': {'dataTag': {'tagName': tag}}},
    }


def _scalable(value):
    return {'magnitudeCalculationType': 'ScalableFloat', 'scalableFloatMagnitude': {'value': value}}


def _effect_blueprint(name):
    path = '%s/%s' % (DATA_FOLDER, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', unreal.GameplayEffect)
    blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, DATA_FOLDER, unreal.Blueprint, factory)
    if not blueprint:
        raise RuntimeError('could not create ' + path)
    return blueprint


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


async def _effect(call_tool, name, values, saved):
    blueprint = _effect_blueprint(name)
    values = dict(values)
    await _set(call_tool, _cdo(DATA_FOLDER, name), {'GEComponents': [], 'Modifiers': [], 'DurationPolicy': values.pop('DurationPolicy')})
    await _set(call_tool, _cdo(DATA_FOLDER, name), values)
    await _compile_and_save(call_tool, blueprint, saved)


def _without_channels(value):
    # SetProperties refuses the evaluation channel fields that GetProperties returns.
    if isinstance(value, dict):
        return {key: _without_channels(item) for key, item in value.items() if 'channel' not in key.lower()}
    return [_without_channels(item) for item in value] if isinstance(value, list) else value


async def _set_max_stamina(call_tool, saved):
    # GE_Player_InitAttributes holds the start values of every player attribute and has no build script of its own. Only
    # MaxStamina is changed; the other modifiers are written back as they were read.
    cdo = _cdo(DATA_FOLDER, INIT_ATTRIBUTES_EFFECT)
    modifiers = _without_channels((await _get(call_tool, cdo, ['Modifiers']))['Modifiers'])
    pools = [m for m in modifiers if m['attribute']['attribute'] == STAMINA_OWNER + ':MaxStamina']
    if len(pools) != 1:
        raise RuntimeError('%s has %d MaxStamina modifiers' % (INIT_ATTRIBUTES_EFFECT, len(pools)))
    pools[0]['modifierMagnitude']['scalableFloatMagnitude']['value'] = MAX_STAMINA
    await _set(call_tool, cdo, {'Modifiers': modifiers})
    await _compile_and_save(call_tool, unreal.load_asset('%s/%s' % (DATA_FOLDER, INIT_ATTRIBUTES_EFFECT)), saved)


async def _build_pool(call_tool, saved):
    await _set_max_stamina(call_tool, saved)

    await _effect(call_tool, 'GE_Player_StaminaRegen', {
        'DurationPolicy': 'Infinite',
        'Period': {'value': PERIOD_SECONDS},
        'bExecutePeriodicEffectOnApplication': False,
        'PeriodicInhibitionPolicy': 'NeverReset',
        'Modifiers': [_stamina_modifier(REGEN_PER_SECOND * PERIOD_SECONDS)],
        'GEComponents': [{
            'refPath': '/Script/GameplayAbilities.TargetTagRequirementsGameplayEffectComponent',
            'OngoingTagRequirements': {'ignoreTags': {'gameplayTags': [{'tagName': REGEN_DELAY_TAG}, {'tagName': GUARD_TAG}]}},
        }],
    }, saved)

    await _effect(call_tool, 'GE_Player_StaminaRegenGuard', {
        'DurationPolicy': 'Infinite',
        'Period': {'value': PERIOD_SECONDS},
        'bExecutePeriodicEffectOnApplication': False,
        'PeriodicInhibitionPolicy': 'ResetPeriod',
        'Modifiers': [_stamina_modifier(REGEN_PER_SECOND * GUARD_REGEN_SCALE * PERIOD_SECONDS)],
        'GEComponents': [{
            'refPath': '/Script/GameplayAbilities.TargetTagRequirementsGameplayEffectComponent',
            'OngoingTagRequirements': {'requireTags': {'gameplayTags': [{'tagName': GUARD_TAG}]},
                                       'ignoreTags': {'gameplayTags': [{'tagName': REGEN_DELAY_TAG}]}},
        }],
    }, saved)


async def _report_effects(call_tool, names):
    return {name: await _get(call_tool, _cdo(DATA_FOLDER, name), ['DurationPolicy', 'Period', 'PeriodicInhibitionPolicy', 'bExecutePeriodicEffectOnApplication', 'DurationMagnitude', 'Modifiers', 'GEComponents'])
            for name in names}


async def rebuild_stamina_pool(call_tool):
    # Rebuilds only the maximum and the two regen effects. The costs, the abilities and the player are not written.
    saved = []
    await _build_pool(call_tool, saved)
    return {'saved': saved, **await _report_effects(call_tool, POOL_EFFECTS)}


async def build_player_stamina(call_tool):
    saved = []
    for effect, ability, cost in COSTS:
        await _effect(call_tool, effect, {
            'DurationPolicy': 'Instant',
            'Modifiers': [_stamina_modifier(-cost)],
        }, saved)
        await _set(call_tool, _cdo(ABILITY_FOLDER, ability), {'CostGameplayEffectClass': {'refPath': _class(DATA_FOLDER, effect)}})
        await _compile_and_save(call_tool, unreal.load_asset('%s/%s' % (ABILITY_FOLDER, ability)), saved)

    await _effect(call_tool, 'GE_Player_AttackCost', {
        'DurationPolicy': 'Instant',
        'Modifiers': [_stamina_set_by_caller_modifier(ATTACK_COST_TAG)],
    }, saved)
    await _set(call_tool, _cdo(ABILITY_FOLDER, ATTACK_ABILITY), {'StaminaCostEffect': {'refPath': _class(DATA_FOLDER, 'GE_Player_AttackCost')}})
    await _compile_and_save(call_tool, unreal.load_asset('%s/%s' % (ABILITY_FOLDER, ATTACK_ABILITY)), saved)

    await _effect(call_tool, 'GE_Player_GuardCost', {
        'DurationPolicy': 'Instant',
        'Modifiers': [_stamina_set_by_caller_modifier(ATTACK_COST_TAG)],
    }, saved)

    await _effect(call_tool, 'GE_Player_SprintDrain', {
        'DurationPolicy': 'Infinite',
        'Period': {'value': PERIOD_SECONDS},
        'bExecutePeriodicEffectOnApplication': True,
        'Modifiers': [_stamina_modifier(-SPRINT_DRAIN_PER_SECOND * PERIOD_SECONDS)],
        'GEComponents': [{
            'refPath': '/Script/GameplayAbilities.AssetTagsGameplayEffectComponent',
            'InheritableAssetTags': {'added': {'gameplayTags': [{'tagName': CONTINUOUS_DRAIN_TAG}]}},
        }],
    }, saved)
    await _set(call_tool, _cdo(ABILITY_FOLDER, 'GA_Player_Sprint'), {'StaminaDrainEffect': {'refPath': _class(DATA_FOLDER, 'GE_Player_SprintDrain')}})
    await _compile_and_save(call_tool, unreal.load_asset('%s/GA_Player_Sprint' % ABILITY_FOLDER), saved)

    await _effect(call_tool, 'GE_Player_StaminaRegenDelay', {
        'DurationPolicy': 'HasDuration',
        'DurationMagnitude': _scalable(REGEN_DELAY_SECONDS),
        'GEComponents': [{
            'refPath': '/Script/GameplayAbilities.TargetTagsGameplayEffectComponent',
            'InheritableGrantedTagsContainer': {'added': {'gameplayTags': [{'tagName': REGEN_DELAY_TAG}]}},
        }],
    }, saved)

    await _build_pool(call_tool, saved)

    player_cdo = '%s.Default__BP_PlayerCharacter_C' % PLAYER
    regen_classes = [_class(DATA_FOLDER, 'GE_Player_StaminaRegen'), _class(DATA_FOLDER, 'GE_Player_StaminaRegenGuard')]
    startup = [effect for effect in (await _get(call_tool, player_cdo, ['StartupEffects']))['StartupEffects'] if effect]
    granted = {effect.get('refPath') for effect in startup}
    await _set(call_tool, player_cdo, {
        'StartupEffects': startup + [{'refPath': regen_class} for regen_class in regen_classes if regen_class not in granted],
        'StaminaRegenDelayEffect': {'refPath': _class(DATA_FOLDER, 'GE_Player_StaminaRegenDelay')},
        'GuardCostEffect': {'refPath': _class(DATA_FOLDER, 'GE_Player_GuardCost')},
        'StaminaRegenHoldTags': {'gameplayTags': [{'tagName': tag} for tag in REGEN_HOLD_TAGS]},
    })
    await _compile_and_save(call_tool, unreal.load_asset(PLAYER), saved)

    report = {'saved': saved, **await _report_effects(call_tool, [
        'GE_Player_DodgeRollCost', 'GE_Player_BackstepCost', 'GE_Player_AttackCost', 'GE_Player_GuardCost', 'GE_Player_SprintDrain',
        'GE_Player_StaminaRegenDelay', *POOL_EFFECTS])}
    report['abilities'] = {ability: await _get(call_tool, _cdo(ABILITY_FOLDER, ability), ['CostGameplayEffectClass']) for _, ability, _ in COSTS}
    report['attack'] = await _get(call_tool, _cdo(ABILITY_FOLDER, ATTACK_ABILITY), ['StaminaCostEffect', 'CostGameplayEffectClass'])
    report['sprint'] = await _get(call_tool, _cdo(ABILITY_FOLDER, 'GA_Player_Sprint'), ['StaminaDrainEffect'])
    report['player'] = await _get(call_tool, player_cdo, ['StartupEffects', 'StaminaRegenDelayEffect', 'GuardCostEffect', 'StaminaRegenHoldTags'])
    return report
