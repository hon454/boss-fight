# Builds DA_Combat (UBFCombatSettings) and wires it to BP_PlayerCharacter.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerAbilities/build_combat_settings.py', encoding='utf-8').read())
#   result = await build_combat_settings(call_tool)
# The values are the proposals of spec 2026-12-08-melee-attack-foundation ("제안값"). The user tunes them at the M1 gate.
# MAX_SWEEP_SUBDIVISIONS is 16, not the proposal 8. The coordinator chose it at stage D1 because with 8 the 2nd attack missed
# a dummy the blade tip enters by 10 cm at 15fps for some frame phases (spec "구현 중에 확인한 것").
# WAIVE_STAMINA_COST is the default of the Stamina cost cheat (spec 2026-12-08-melee-attack-variants AC7). The console variable
# bf.Cheat.WaiveStaminaCost overrides it while running. It is off since the Stamina bar exists (spec 2026-12-09-flask-stamina-bar AC9).
# Running it again keeps one asset and writes the same values.
import json

import unreal

DATA_FOLDER = '/Game/_BossFight/Player/Data'
NAME = 'DA_Combat'
PLAYER = '/Game/_BossFight/Player/BP_PlayerCharacter'

INPUT_BUFFER_SECONDS = 0.35
ATTACK_TURN_RATE_YAW = 720.0
SWEEP_SUBDIVISION_DISTANCE = 20.0
MAX_SWEEP_SUBDIVISIONS = 16
WAIVE_STAMINA_COST = False


def _find_or_create_settings():
    path = '%s/%s' % (DATA_FOLDER, NAME)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.BFCombatSettings)
    settings = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, DATA_FOLDER, unreal.BFCombatSettings, factory)
    if not settings:
        raise RuntimeError('could not create ' + path)
    return settings


async def _set(call_tool, path, values):
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': path}, values=json.dumps(values))


async def _get(call_tool, path, names):
    return json.loads(await call_tool('EditorToolset.ObjectToolset.GetProperties', instance={'refPath': path}, properties=names))


async def build_combat_settings(call_tool):
    settings = _find_or_create_settings()
    await _set(call_tool, settings.get_path_name(), {
        'InputBufferSeconds': INPUT_BUFFER_SECONDS,
        'AttackTurnRateYaw': ATTACK_TURN_RATE_YAW,
        'SweepSubdivisionDistance': SWEEP_SUBDIVISION_DISTANCE,
        'MaxSweepSubdivisions': MAX_SWEEP_SUBDIVISIONS,
        'bWaiveStaminaCost': WAIVE_STAMINA_COST,
    })

    player_cdo = '%s.Default__BP_PlayerCharacter_C' % PLAYER
    await _set(call_tool, player_cdo, {'CombatSettings': {'refPath': settings.get_path_name()}})
    player = unreal.load_asset(PLAYER)
    await call_tool('BlueprintToolsets.BlueprintToolset.CompileBlueprint', blueprint={'refPath': player.get_path_name()})

    saved = [unreal.EditorAssetLibrary.save_loaded_asset(asset, False) for asset in (settings, player)]
    return {
        'saved': saved,
        'settings': await _get(call_tool, settings.get_path_name(), ['InputBufferSeconds', 'AttackTurnRateYaw', 'SweepSubdivisionDistance', 'MaxSweepSubdivisions', 'bWaiveStaminaCost']),
        'player': await _get(call_tool, player_cdo, ['CombatSettings']),
    }
