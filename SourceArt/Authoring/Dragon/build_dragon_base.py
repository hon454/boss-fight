# Builds the dragon base of spec 2026-12-09-dragon-setup (AC1 without lock-on data, AC2 without the walk path).
# Run in the editor with Tools\Editor.ps1 python from the workspace that should own the result:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon/build_dragon_base.py', encoding='utf-8').read())
#   result = await build_dragon_anim_blueprint(call_tool)
#   result = await build_dragon_blueprint(call_tool)
# Saves only the assets it builds, by path. Re-running rebuilds the anim graph and rewrites the blueprint values.
# The anim graph starts from nothing: run build_dragon_lookat.py, build_dragon_eyelids.py and build_dragon_hit_reaction.py again afterwards.
import json

import unreal

DRAGON_FOLDER = '/Game/_BossFight/Dragon'
ANIM_BLUEPRINT = 'ABP_Dragon'
BLUEPRINT = 'BP_Dragon'
SKELETON = '/Game/_ThirdParty/UltimateDragonBoss/Meshes/SK_Dragon_Skeleton'
MESH = '/Game/_ThirdParty/UltimateDragonBoss/Meshes/SK_Dragon'
IDLE_CLIP = '/Game/_ThirdParty/UltimateDragonBoss/Animations/AS_Dragon_BattleReady.AS_Dragon_BattleReady'
# The function of UBFBossAnimInstance that starts the standing clip over. The slot holds the clip's time still under a montage, and the attack clips
# end on its first pose (Q-137).
STAND_BECOME_RELEVANT = 'OnStandBecomeRelevant'
INIT_EFFECT = DRAGON_FOLDER + '/Data/GE_Dragon_InitAttributes.GE_Dragon_InitAttributes_C'
# The Fab mesh faces +Y. The actor faces +X.
MESH_YAW = -90.0
BLUEPRINT_TOOLS = 'BlueprintToolsets.BlueprintToolset.'


def _node_path(node):
    return {'refPath': node['refPath']}


def _pin(node, index, direction):
    return {'node': _node_path(node), 'indexId': index, 'direction': direction}


async def _connect(call_tool, source, source_index, target, target_index):
    await call_tool(BLUEPRINT_TOOLS + 'ConnectPins', outputPin=_pin(source, source_index, 'EGPD_Output'), inputPin=_pin(target, target_index, 'EGPD_Input'))


def _create(graph, node_class, x, y):
    graph_object = unreal.find_object(None, graph['refPath'])
    return {'refPath': unreal.BFAnimationAuthoringLibrary.add_anim_graph_node(graph_object, node_class, unreal.Vector2D(x, y)).get_path_name()}


async def _set(call_tool, ref_path, values):
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': ref_path}, values=json.dumps(values))


def _find_or_create(name, asset_class, factory):
    path = DRAGON_FOLDER + '/' + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, DRAGON_FOLDER, asset_class, factory)
    if not asset:
        raise RuntimeError('could not create ' + path)
    return asset


def _anim_blueprint():
    factory = unreal.AnimBlueprintFactory()
    factory.set_editor_property('target_skeleton', unreal.load_asset(SKELETON))
    factory.set_editor_property('parent_class', unreal.BFBossAnimInstance)
    factory.set_editor_property('preview_skeletal_mesh', unreal.load_asset(MESH))
    return _find_or_create(ANIM_BLUEPRINT, unreal.AnimBlueprint, factory)


async def build_dragon_anim_blueprint(call_tool):
    blueprint = _anim_blueprint()
    graph = {'refPath': blueprint.get_path_name() + ':AnimGraph'}
    root = None
    for node in await call_tool(BLUEPRINT_TOOLS + 'FindNodes', graph=graph):
        if 'AnimGraphNode_Root' in node['refPath']:
            root = node
        else:
            await call_tool(BLUEPRINT_TOOLS + 'DeleteNode', node=_node_path(node))
    if not root:
        raise RuntimeError('AnimGraph has no output pose')

    idle = _create(graph, unreal.AnimGraphNode_SequencePlayer, -600, 0)
    await _set(call_tool, idle['refPath'], {'Node': {'Sequence': IDLE_CLIP, 'bLoopAnimation': True}})
    if not unreal.BFAnimationAuthoringLibrary.bind_node_function(unreal.find_object(None, idle['refPath']), unreal.BFAnimNodeFunction.BECOME_RELEVANT, STAND_BECOME_RELEVANT):
        raise RuntimeError('could not bind ' + STAND_BECOME_RELEVANT)
    slot = _create(graph, unreal.AnimGraphNode_Slot, -250, 0)
    await _connect(call_tool, idle, 0, slot, 0)
    await _connect(call_tool, slot, 0, root, 0)

    compiled = await call_tool(BLUEPRINT_TOOLS + 'CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()}, bWarningsAsErrors=True)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    defaults = unreal.get_default_object(blueprint.generated_class())
    return {'compiled': compiled, 'saved': saved, 'root_motion_mode': str(defaults.get_editor_property('root_motion_mode'))}


async def build_dragon_blueprint(call_tool):
    factory = unreal.BlueprintFactory()
    factory.set_editor_property('parent_class', unreal.BFBossCharacter)
    blueprint = _find_or_create(BLUEPRINT, unreal.Blueprint, factory)
    defaults = unreal.get_default_object(blueprint.generated_class())
    mesh = defaults.get_editor_property('mesh')
    capsule = defaults.get_editor_property('capsule_component')
    half_height = capsule.get_scaled_capsule_half_height()
    anim_blueprint = _anim_blueprint()
    await _set(call_tool, mesh.get_path_name(), {
        'SkeletalMeshAsset': MESH + '.SK_Dragon',
        'AnimClass': anim_blueprint.generated_class().get_path_name(),
        'RelativeLocation': {'X': 0.0, 'Y': 0.0, 'Z': -half_height},
        'RelativeRotation': {'Pitch': 0.0, 'Yaw': MESH_YAW, 'Roll': 0.0},
        'VisibilityBasedAnimTickOption': 'AlwaysTickPoseAndRefreshBones',
    })
    await _set(call_tool, defaults.get_path_name(), {'StartupEffects': [INIT_EFFECT]})
    compiled = await call_tool(BLUEPRINT_TOOLS + 'CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()}, bWarningsAsErrors=True)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    defaults = unreal.get_default_object(blueprint.generated_class())
    mesh = defaults.get_editor_property('mesh')
    return {
        'compiled': compiled,
        'saved': saved,
        'mesh': mesh.get_editor_property('skeletal_mesh_asset').get_path_name(),
        'anim_class': str(mesh.get_editor_property('anim_class')),
        'relative_location': str(mesh.get_editor_property('relative_location')),
        'relative_rotation': str(mesh.get_editor_property('relative_rotation')),
        'tick_option': str(mesh.get_editor_property('visibility_based_anim_tick_option')),
        'startup_effects': [str(e) for e in defaults.get_editor_property('startup_effects')],
        'capsule_half_height': half_height,
    }
