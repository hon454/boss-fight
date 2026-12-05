# Rebuilds the player locomotion blend spaces and the ABP_Player anim graph from the duplicated clips.
# The anim graph has no state machine: two blend space players, a blend by bool on IsStrafing, the default slot.
# Run duplicate_player_clips.py first, then through unreal-mcp execute_python:
#   exec(open(r'G:/BossFight/SourceArt/Authoring/PlayerAnimation/build_player_locomotion.py', encoding='utf-8').read())
#   result = await build_player_locomotion(call_tool)
#   result = await build_player_anim_blueprint(call_tool)
# Sample speeds are the stride speeds of the ball bone during playback, sequence rate scale included.
# The side clips turn the root toward travel and the back clips play a forward cycle in reverse with the root turned the other
# way. The narrow 105/110 pair keeps the hip flip between them short instead of blending through 90..135.
# Lock-on samples sit at the side clips' stride speed.
# A speed axis ends at the top sample rounded up: the axis max is a float, and a sample above it is dropped as out of bounds.
import json
import math

import unreal

CLIP_FOLDER = '/Game/_BossFight/Player/Animation'
SKELETON = '/Game/_BossFight/Player/Mesh/SKEL_DarkKnight'
MESH = '/Game/_BossFight/Player/Mesh/SK_DarkKnight'

WALK_SPEED = 83.3
RUN_SPEED = 446.2
SPRINT_SPEED = 570.8
LOCK_ON_WALK_SPEED = 83.3
LOCK_ON_RUN_SPEED = 402.8

SPEED_SMOOTHING_SECONDS = 0.15
DIRECTION_SMOOTHING_SECONDS = 0.15
STRAFE_BLEND_SECONDS = 0.2

ANIM_BLUEPRINT = 'ABP_Player'
BLUEPRINT_TOOLS = 'BlueprintToolsets.BlueprintToolset.'

LOCOMOTION = [
    ('Idle', 0.0),
    ('WalkForward', WALK_SPEED),
    ('RunForward', RUN_SPEED),
    ('Sprint', SPRINT_SPEED),
]

DIRECTIONS = [
    (-180.0, 'WalkBackwards', 'RunBack'),
    (-135.0, 'WalkBackLeft', 'RunBackLeft'),
    (-110.0, 'WalkBackLeft', 'RunBackLeft'),
    (-105.0, 'WalkLeft', 'RunLeft'),
    (-90.0, 'WalkLeft', 'RunLeft'),
    (-45.0, 'WalkForwardLeft', 'RunForwardLeft'),
    (0.0, 'WalkForward', 'RunForward'),
    (45.0, 'WalkForwardRight', 'RunForwardRight'),
    (90.0, 'WalkRight', 'RunRight'),
    (105.0, 'WalkRight', 'RunRight'),
    (110.0, 'WalkBackRight', 'RunBackRight'),
    (135.0, 'WalkBackRight', 'RunBackRight'),
    (180.0, 'WalkBackwards', 'RunBack'),
]


def _clip(name):
    return {'refPath': '%s/AS_Player_%s.AS_Player_%s' % (CLIP_FOLDER, name, name)}


def _find_or_create(name, factory):
    path = CLIP_FOLDER + '/' + name
    assets = unreal.EditorAssetLibrary
    if assets.does_asset_exist(path):
        existing = unreal.load_asset(path)
        return existing
    factory.set_editor_property('target_skeleton', unreal.load_asset(SKELETON))
    factory.set_editor_property('preview_skeletal_mesh', unreal.load_asset(MESH))
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, CLIP_FOLDER, None, factory)
    if not asset:
        raise RuntimeError('could not create ' + path)
    return asset


def _axis(name, minimum, maximum, grid, wrap):
    return {'DisplayName': name, 'Min': minimum, 'Max': maximum, 'GridNum': grid, 'bSnapToGrid': False, 'bWrapInput': wrap}


def _axis_max(top_sample):
    return float(math.ceil(top_sample))


def _smoothing(seconds):
    return {'InterpolationTime': seconds, 'DampingRatio': 1.0, 'MaxSpeed': 0.0, 'InterpolationType': 'BSIT_SpringDamper'}


def _sample(clip, x, y=0.0):
    return {'Animation': _clip(clip), 'SampleValue': {'X': x, 'Y': y, 'Z': 0.0}, 'RateScale': 1.0}


def _out_of_bounds(blend_space):
    axes = blend_space.get_editor_property('blend_parameters')
    result = []
    for sample in blend_space.get_editor_property('sample_data'):
        value = sample.get_editor_property('sample_value')
        for axis, coordinate in zip(axes, (value.x, value.y)):
            if coordinate < axis.get_editor_property('min') or coordinate > axis.get_editor_property('max'):
                result.append('%s %s (%g, %g)' % (blend_space.get_name(), sample.get_editor_property('animation').get_name(), value.x, value.y))
    return result


async def _set(call_tool, asset, values):
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': asset.get_path_name()}, values=json.dumps(values))


async def build_player_locomotion(call_tool):
    locomotion = _find_or_create('BS_Locomotion', unreal.BlendSpaceFactory1D())
    await _set(call_tool, locomotion, {
        'BlendParameters': [_axis('Speed', 0.0, _axis_max(SPRINT_SPEED), 4, False), _axis('None', 0.0, 100.0, 4, False), _axis('None', 0.0, 100.0, 4, False)],
        'InterpolationParam': [_smoothing(SPEED_SMOOTHING_SECONDS), _smoothing(0.0), _smoothing(0.0)],
    })
    await _set(call_tool, locomotion, {'SampleData': []})
    await _set(call_tool, locomotion, {'SampleData': [_sample(clip, speed) for clip, speed in LOCOMOTION]})

    lock_on = _find_or_create('BS_LockOnLocomotion', unreal.BlendSpaceFactoryNew())
    samples = [_sample('Idle', direction, 0.0) for direction, _, _ in DIRECTIONS]
    samples += [_sample(walk, direction, LOCK_ON_WALK_SPEED) for direction, walk, _ in DIRECTIONS]
    samples += [_sample(run, direction, LOCK_ON_RUN_SPEED) for direction, _, run in DIRECTIONS]
    await _set(call_tool, lock_on, {
        'BlendParameters': [_axis('Direction', -180.0, 180.0, 8, True), _axis('Speed', 0.0, _axis_max(LOCK_ON_RUN_SPEED), 4, False), _axis('None', 0.0, 100.0, 4, False)],
        'InterpolationParam': [_smoothing(DIRECTION_SMOOTHING_SECONDS), _smoothing(SPEED_SMOOTHING_SECONDS), _smoothing(0.0)],
    })
    await _set(call_tool, lock_on, {'SampleData': []})
    await _set(call_tool, lock_on, {'SampleData': samples})

    saved = [unreal.EditorAssetLibrary.save_loaded_asset(asset, False) for asset in (locomotion, lock_on)]
    return {
        'saved': saved,
        'out_of_bounds': _out_of_bounds(locomotion) + _out_of_bounds(lock_on),
        'locomotion_samples': len(locomotion.get_editor_property('sample_data')),
        'lock_on_samples': len(lock_on.get_editor_property('sample_data')),
    }


def _node_path(node):
    return {'refPath': node['refPath']}


def _pin(node, index, direction):
    return {'node': _node_path(node), 'indexId': index, 'direction': direction}


async def _connect(call_tool, source, source_index, target, target_index):
    await call_tool(BLUEPRINT_TOOLS + 'ConnectPins', outputPin=_pin(source, source_index, 'EGPD_Output'), inputPin=_pin(target, target_index, 'EGPD_Input'))


async def _create(call_tool, graph, type_id, x, y):
    return await call_tool(BLUEPRINT_TOOLS + 'CreateNode', graph=graph, typeId=type_id, pos={'x': x, 'y': y})


def _find_or_create_anim_blueprint():
    path = CLIP_FOLDER + '/' + ANIM_BLUEPRINT
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.AnimBlueprintFactory()
    factory.set_editor_property('target_skeleton', unreal.load_asset(SKELETON))
    factory.set_editor_property('parent_class', unreal.BFPlayerAnimInstance)
    factory.set_editor_property('preview_skeletal_mesh', unreal.load_asset(MESH))
    blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(ANIM_BLUEPRINT, CLIP_FOLDER, unreal.AnimBlueprint, factory)
    if not blueprint:
        raise RuntimeError('could not create ' + path)
    return blueprint


async def build_player_anim_blueprint(call_tool):
    blueprint = _find_or_create_anim_blueprint()
    graph = {'refPath': blueprint.get_path_name() + ':AnimGraph'}

    root = None
    for node in await call_tool(BLUEPRINT_TOOLS + 'FindNodes', graph=graph):
        if 'AnimGraphNode_Root' in node['refPath']:
            root = node
        else:
            await call_tool(BLUEPRINT_TOOLS + 'DeleteNode', node=_node_path(node))
    if not root:
        raise RuntimeError('AnimGraph has no output pose')

    locomotion = await _create(call_tool, graph, 'Animation|BlendSpaces|BlendspacePlayer', -700, -250)
    lock_on = await _create(call_tool, graph, 'Animation|BlendSpaces|BlendspacePlayer', -700, 150)
    strafe = await _create(call_tool, graph, 'Animation|Blends|BlendPosesbybool', -350, 0)
    slot = await _create(call_tool, graph, "Animation|Montage|Slot'DefaultSlot'", -150, 0)
    ground_speed = await _create(call_tool, graph, 'Variables|Locomotion|GetGroundSpeed', -1000, -200)
    lock_on_speed = await _create(call_tool, graph, 'Variables|Locomotion|GetGroundSpeed', -1000, 250)
    direction = await _create(call_tool, graph, 'Variables|Locomotion|GetDirection', -1000, 150)
    is_strafing = await _create(call_tool, graph, 'Variables|Locomotion|GetIsStrafing', -600, 400)

    await _set(call_tool, unreal.find_object(None, locomotion['refPath']), {'Node': {'BlendSpace': {'refPath': CLIP_FOLDER + '/BS_Locomotion.BS_Locomotion'}}})
    await _set(call_tool, unreal.find_object(None, lock_on['refPath']), {'Node': {'BlendSpace': {'refPath': CLIP_FOLDER + '/BS_LockOnLocomotion.BS_LockOnLocomotion'}}})

    await _connect(call_tool, ground_speed, 0, locomotion, 0)
    await _connect(call_tool, direction, 0, lock_on, 0)
    await _connect(call_tool, lock_on_speed, 0, lock_on, 1)
    await _connect(call_tool, lock_on, 0, strafe, 0)
    await _connect(call_tool, locomotion, 0, strafe, 1)
    await _connect(call_tool, is_strafing, 0, strafe, 4)
    await _connect(call_tool, strafe, 0, slot, 0)
    await _connect(call_tool, slot, 0, root, 0)
    for blend_time_pin in (2, 3):
        await call_tool(BLUEPRINT_TOOLS + 'SetPinValue', pin=_pin(strafe, blend_time_pin, 'EGPD_Input'), value=str(STRAFE_BLEND_SECONDS))

    compiled = await call_tool(BLUEPRINT_TOOLS + 'CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()}, bWarningsAsErrors=True)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    return {'compiled': compiled, 'saved': saved, 'root_motion_mode': str(unreal.get_default_object(blueprint.generated_class()).get_editor_property('root_motion_mode'))}
