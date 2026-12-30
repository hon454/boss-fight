# Builds the burst of flame and the sound of an unblocked fire hit on the player (spec Q-098): NS_Hit_Fire, a copy of the Fab effect HIT_SOURCE
# with the values below as its defaults, and the cue GC_Hit_Fire (GameplayCue.Hit.Fire) that plays it with SW_Player_Hit_Fire on the body.
# BFDamageApplication::ApplyAttackDamage executes the cue. The pain voice stays with GameplayCue.Player.Hit.Fire.<Grade>.
# PlayerHit/build_player_hit_sfx.py imports the wave; run that first.
# Run in the editor with Tools\Editor.ps1 python after the editor target is built:
#   g = {}; exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/HitEffects/build_fire_hit.py', encoding='utf-8').read(), g); await g['build'](call_tool)
import asyncio
import json

import unreal

FOLDER = '/Game/_BossFight/Shared/FX/Hit'
CUE, TAG = 'GC_Hit_Fire', 'GameplayCue.Hit.Fire'
SOUND = '/Game/_BossFight/Player/Audio/Hit/SW_Player_Hit_Fire'
SOCKET = 'spine_03'
HIT_SOURCE = '/Game/_ThirdParty/DarkSoulsFX/FX/Hit/NS_Hit_09'
HIT = FOLDER + '/NS_Hit_Fire'
NIAGARA = 'NiagaraToolsets.NiagaraToolset_System.'
# A burst particle entry of a cue takes no user parameters, so the copy carries the values. Camera Offset (cm) brings the flame in front of the back
# of the knight, which the game camera sees. Size and Lifetime multiply what the effect has.
VALUES = {
    'User.Color': {'r': 8.0, 'g': 1.7, 'b': 0.2, 'a': 1.0},
    'User.Size': {'value': 2.6},
    'User.Lifetime': {'value': 1.2},
    'User.Camera Offset': {'value': 110.0},
}


async def _wait_for_compile(call_tool, system):
    await asyncio.sleep(0.7)  # the compile of the last edit starts a few ticks later
    for _ in range(240):
        state = await call_tool(NIAGARA + 'GetSystemCompileState', system=system)
        if not state['bIsCompiling'] and not state['bIsStale']:
            return
        await asyncio.sleep(0.5)
    raise RuntimeError('%s does not compile' % system['refPath'])


async def build_flame(call_tool, source=HIT_SOURCE, target=HIT, values=VALUES):
    if not unreal.EditorAssetLibrary.does_asset_exist(target) and not unreal.EditorAssetLibrary.duplicate_asset(source, target):
        raise RuntimeError('could not copy ' + source)
    system = {'refPath': '%s.%s' % (target, target.rsplit('/', 1)[1])}
    found = json.loads(json.dumps(await call_tool(NIAGARA + 'GetUserVariables', system=system), default=dict))['userVariables']
    changed = [variable for variable in found if variable['name'] in values]
    if len(changed) != len(values):
        raise RuntimeError('%s has other user variables: %s' % (target, [variable['name'] for variable in found]))
    for variable in changed:
        variable['defaultValue']['value'] = values[variable['name']]
    await call_tool(NIAGARA + 'AddUserVariables', system=system, variablesToAdd=changed)
    # A system saved before its compile ends compiles again at the first hit of each editor session.
    await _wait_for_compile(call_tool, system)
    if not unreal.EditorAssetLibrary.save_loaded_asset(unreal.load_asset(target), False):
        raise RuntimeError('could not save ' + target)


def effects(system_path, sound_path):
    paths = []
    for path in (system_path, sound_path):
        asset = unreal.load_asset(path)
        if not asset:
            raise RuntimeError('missing ' + path)
        paths.append(asset.get_path_name())
    burst = unreal.GameplayCueNotify_BurstEffects()
    burst.import_text('(BurstParticles=((NiagaraSystem="%s")),BurstSounds=((Sound="%s")))' % tuple(paths))
    return burst


def _build_cue():
    path = FOLDER + '/' + CUE
    blueprint = unreal.load_asset(path)
    if not blueprint:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property('parent_class', unreal.GameplayCueNotify_Burst)
        blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(CUE, FOLDER, unreal.Blueprint, factory)
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="%s")' % TAG)
    if tag.export_text() == '(TagName="")':
        raise RuntimeError('unknown gameplay tag ' + TAG)
    placement = unreal.GameplayCueNotify_PlacementInfo()
    placement.import_text('(SocketName="%s",AttachPolicy=AttachToTarget)' % SOCKET)
    defaults = unreal.get_default_object(blueprint.generated_class())
    defaults.set_editor_property('gameplay_cue_tag', tag)
    defaults.set_editor_property('default_placement_info', placement)
    defaults.set_editor_property('burst_effects', effects(HIT, SOUND))
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    if not unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False):
        raise RuntimeError('could not save ' + path)
    return path


async def build(call_tool):
    await build_flame(call_tool)
    return _build_cue()
