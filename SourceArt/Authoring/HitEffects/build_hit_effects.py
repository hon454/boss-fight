# Builds DA_SlashEffects, the flash and the blood of a hit that cuts (spec Q-089), in Content/_BossFight/Shared/FX/Hit and gives it to the cue
# Content/_BossFight/Shared/GC_Hit_Slash (UBFGameplayCueNotify_Slash). The flash is NS_Hit_Slash, a copy of the Fab effect NS_Hit_01 that stands
# HIT_TOWARD_CAMERA nearer to the camera.
# HitSounds/build_hit_sounds.py makes the cue and gives it its sound; run that first. Blood/build_blood_fx.py makes the blood.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   g = {}; exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/HitEffects/build_hit_effects.py', encoding='utf-8').read(), g); await g['build'](call_tool)
# To change the flash, name another system: any with the user parameters Color, Size and Lifetime takes the values below.
import asyncio
import json

import unreal

CUE = '/Game/_BossFight/Shared/GC_Hit_Slash'
FOLDER, SETTINGS = '/Game/_BossFight/Shared/FX/Hit', 'DA_SlashEffects'
BLOOD = '/Game/_BossFight/Shared/FX/Blood/NS_Blood_Stream'
HIT_SOURCE = '/Game/_ThirdParty/DarkSoulsFX/FX/Hit/NS_Hit_01'
HIT = FOLDER + '/NS_Hit_Slash'
NIAGARA = 'NiagaraToolsets.NiagaraToolset_System.'

# --- Values. HIT_TOWARD_CAMERA (cm) keeps the scales of the dragon from covering the flash.
HIT_TOWARD_CAMERA = 160.0
# The user chose the colour and the size of the flash on 2026-12-26: nearly white, paler by the alpha. Less of the colour itself hardly pales it.
# Boss is the sword on the dragon, Player the claws on the knight.
# TowardAttacker (cm) takes the effects out of the dragon's body: its scales stand out of the bodies that the sword hits. TowardBodyCenter is the
# part of the way from the hit to the middle of the one hit. VerticalScale lays a cut that goes down flat, so that the blood does not go into
# the floor; the leans bend it towards the attacker and up (1 is as long as the cut).
EFFECTS = {
    'boss_effects': {'HitSystem': HIT, 'HitColor': (4.58, 4.72, 4.95, 0.33), 'HitSize': 0.85, 'HitLifetime': 0.75, 'BloodSystem': BLOOD, 'BloodScale': 1.0, 'BloodSortPriority': 0,
                     'Placement': {'TowardAttacker': 24.0, 'TowardBodyCenter': 0.0, 'Up': 8.0, 'VerticalScale': 0.3, 'AttackerLean': 0.35, 'UpLean': 0.2}},
    'player_effects': {'HitSystem': None, 'BloodSystem': BLOOD, 'BloodScale': 1.15, 'BloodSortPriority': 10,
                       'Placement': {'TowardAttacker': 0.0, 'TowardBodyCenter': 0.5, 'Up': 12.0, 'VerticalScale': 0.3, 'AttackerLean': 0.0, 'UpLean': 0.3}},
}


def _text(value):
    if isinstance(value, dict):
        return '(%s)' % ','.join('%s=%s' % (key, _text(entry)) for key, entry in value.items())
    if isinstance(value, tuple):
        return '(R=%f,G=%f,B=%f,A=%f)' % value
    if isinstance(value, str):
        asset = unreal.load_asset(value)
        if not asset:
            raise RuntimeError('missing ' + value)
        return '"%s"' % asset.get_path_name()
    return str(value)


def _settings():
    settings = unreal.load_asset(FOLDER + '/' + SETTINGS)
    if settings:
        return settings
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.BFSlashEffectSettings)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(SETTINGS, FOLDER, unreal.BFSlashEffectSettings, factory)


def apply(effects):
    # The fields are EditDefaultsOnly, so Python cannot set them on struct instances; text import can.
    settings = _settings()
    for name, values in effects.items():
        entry = unreal.BFSlashEffects()
        entry.import_text(_text(values))
        settings.set_editor_property(name, entry)
    return {name: settings.get_editor_property(name).export_text() for name in effects}


async def _wait_for_compile(call_tool, system):
    await asyncio.sleep(0.7)  # the compile of the last edit starts a few ticks later
    for _ in range(240):
        state = await call_tool(NIAGARA + 'GetSystemCompileState', system=system)
        if not state['bIsCompiling'] and not state['bIsStale']:
            return
        await asyncio.sleep(0.5)
    raise RuntimeError('%s does not compile' % HIT)


async def _build_flash(call_tool):
    if not unreal.EditorAssetLibrary.does_asset_exist(HIT) and not unreal.EditorAssetLibrary.duplicate_asset(HIT_SOURCE, HIT):
        raise RuntimeError('could not copy ' + HIT_SOURCE)
    system = {'refPath': '%s.%s' % (HIT, HIT.rsplit('/', 1)[1])}
    found = json.loads(json.dumps(await call_tool(NIAGARA + 'GetUserVariables', system=system), default=dict))['userVariables']
    offset = [variable for variable in found if variable['name'] == 'User.Camera Offset']
    if len(offset) != 1:
        raise RuntimeError('%s has lost User.Camera Offset: %s' % (HIT, [variable['name'] for variable in found]))
    offset[0]['defaultValue']['value'] = {'value': HIT_TOWARD_CAMERA}
    await call_tool(NIAGARA + 'AddUserVariables', system=system, variablesToAdd=offset)
    # A system saved before its compile ends compiles again at the first hit of each editor session.
    await _wait_for_compile(call_tool, system)
    if not unreal.EditorAssetLibrary.save_loaded_asset(unreal.load_asset(HIT), False):
        raise RuntimeError('could not save ' + HIT)


async def build(call_tool):
    await _build_flash(call_tool)
    applied = apply(EFFECTS)
    settings = _settings()
    blueprint = unreal.load_asset(CUE)
    unreal.BlueprintEditorLibrary.reparent_blueprint(blueprint, unreal.BFGameplayCueNotify_Slash)
    unreal.get_default_object(blueprint.generated_class()).set_editor_property('settings', settings)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    for asset in (settings, blueprint):
        if not unreal.EditorAssetLibrary.save_loaded_asset(asset, False):
            raise RuntimeError('could not save ' + asset.get_path_name())
    return applied
