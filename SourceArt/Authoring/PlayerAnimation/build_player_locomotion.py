# Rebuilds the player locomotion blend spaces and the ABP_Player anim graph from the duplicated clips.
# The anim graph has no state machine: two blend space players, a blend by bool on IsStrafing, the default slot.
# The lock-on branch plays one of four directional loops and Orientation Warping turns the lower body to the move direction.
# UBFPlayerAnimInstance picks the clip direction and the warp angle; the graph only reads them.
# Run duplicate_player_clips.py first, then through unreal-mcp execute_python:
#   exec(open(r'G:/BossFight/SourceArt/Authoring/PlayerAnimation/build_player_locomotion.py', encoding='utf-8').read())
#   result = await build_player_locomotion(call_tool)
#   result = await build_player_anim_blueprint(call_tool)
#   result = await apply_player_movement(call_tool)
# Sample speeds are the root speeds of the Essential Sword & Shield Animation loops.
# The loops keep their root track with Force Root Lock, so the capsule carries the character at the same speed.
# The dash plays Run_01 faster through the blend space sample rate scale, so its speed is the clip speed times that rate.
# Lock-on samples use the four cardinal loops at the free walk and run speeds. The BR and BL loops are side steps
# with the body turned back, so they are not used (spec 2026-12-06-player-animation-on-essential, AC4).
# MESH_Z puts the lowest idle boot vertex on the floor. It is read from posed PIE vertices (GeometryScript
# copy_mesh_from_component), not from bone positions: the skinned toe sits several cm below the ball bone.
# A speed axis ends at the top sample rounded up: the axis max is a float, and a sample above it is dropped as out of bounds.
import json
import math

import unreal

CLIP_FOLDER = '/Game/_BossFight/Player/Animation'
SKELETON = '/Game/_BossFight/Player/Mesh/SKEL_DarkKnight'
MESH = '/Game/_BossFight/Player/Mesh/SK_DarkKnight'

WALK_SPEED = 92.0
RUN_SPEED = 306.0
DASH_CLIP_SPEED = 381.0
DASH_RATE_SCALE = 1.2
SPRINT_SPEED = DASH_CLIP_SPEED * DASH_RATE_SCALE
LOCK_ON_WALK_SPEED = WALK_SPEED
LOCK_ON_RUN_SPEED = RUN_SPEED

SPEED_SMOOTHING_SECONDS = 0.15
DIRECTION_SMOOTHING_SECONDS = 0.15
STRAFE_BLEND_SECONDS = 0.2

ANIM_BLUEPRINT = 'ABP_Player'
ORIENTATION_ANGLE_PIN = 3
BLUEPRINT_TOOLS = 'BlueprintToolsets.BlueprintToolset.'

LOCOMOTION = [
    ('Idle', 0.0, 1.0),
    ('Walk_Loop_F', WALK_SPEED, 1.0),
    ('Jog_Loop_F', RUN_SPEED, 1.0),
    ('Run_01', SPRINT_SPEED, DASH_RATE_SCALE),
]

DIRECTIONS = [
    (-180.0, 'B'),
    (-90.0, 'L'),
    (0.0, 'F'),
    (90.0, 'R'),
    (180.0, 'B'),
]

LOCK_ON_STRAFE_SIDE_CLIP_ANGLE = 60.0
LOCK_ON_STRAFE_BACK_CLIP_ANGLE = 120.0
LOCK_ON_STRAFE_CLIP_HYSTERESIS = 10.0

ORIENTATION_WARPING = {
    'Mode': 'Manual',
    'SpineBones': [{'BoneName': bone} for bone in ('spine_01', 'spine_02', 'spine_03', 'spine_04', 'spine_05')],
    'IKFootRootBone': {'BoneName': 'ik_foot_root'},
    'IKFootBones': [{'BoneName': 'ik_foot_l'}, {'BoneName': 'ik_foot_r'}],
    'DistributedBoneOrientationAlpha': 1.0,
}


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


def _sample(clip, x, y=0.0, rate_scale=1.0):
    return {'Animation': _clip(clip), 'SampleValue': {'X': x, 'Y': y, 'Z': 0.0}, 'RateScale': rate_scale}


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
    await _set(call_tool, locomotion, {'SampleData': [_sample(clip, speed, 0.0, rate) for clip, speed, rate in LOCOMOTION]})

    lock_on = _find_or_create('BS_LockOnLocomotion', unreal.BlendSpaceFactoryNew())
    samples = [_sample('Idle', direction, 0.0) for direction, _ in DIRECTIONS]
    samples += [_sample('Walk_Loop_' + suffix, direction, LOCK_ON_WALK_SPEED) for direction, suffix in DIRECTIONS]
    samples += [_sample('Jog_Loop_' + suffix, direction, LOCK_ON_RUN_SPEED) for direction, suffix in DIRECTIONS]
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
    clip_direction = await _create(call_tool, graph, 'Variables|Locomotion|GetLockOnClipDirection', -1000, 150)
    warp_angle = await _create(call_tool, graph, 'Variables|Locomotion|GetOrientationWarpAngle', -700, 450)
    to_component = await _create(call_tool, graph, 'Animation|ConvertSpaces|LocalToComponent', -500, 150)
    warping = await _create(call_tool, graph, 'Animation|SkeletalControls|OrientationWarping', -400, 250)
    to_local = await _create(call_tool, graph, 'Animation|ConvertSpaces|ComponentToLocal', -300, 150)
    is_strafing = await _create(call_tool, graph, 'Variables|Locomotion|GetIsStrafing', -600, 400)

    await _set(call_tool, unreal.find_object(None, locomotion['refPath']), {'Node': {'BlendSpace': {'refPath': CLIP_FOLDER + '/BS_Locomotion.BS_Locomotion'}}})
    await _set(call_tool, unreal.find_object(None, lock_on['refPath']), {'Node': {'BlendSpace': {'refPath': CLIP_FOLDER + '/BS_LockOnLocomotion.BS_LockOnLocomotion'}}})

    await _connect(call_tool, ground_speed, 0, locomotion, 0)
    await _set(call_tool, unreal.find_object(None, warping['refPath']), {'Node': ORIENTATION_WARPING})

    await _connect(call_tool, clip_direction, 0, lock_on, 0)
    await _connect(call_tool, lock_on_speed, 0, lock_on, 1)
    await _connect(call_tool, lock_on, 0, to_component, 0)
    await _connect(call_tool, to_component, 0, warping, 0)
    await _connect(call_tool, warp_angle, 0, warping, ORIENTATION_ANGLE_PIN)
    await _connect(call_tool, warping, 0, to_local, 0)
    await _connect(call_tool, to_local, 0, strafe, 0)
    await _connect(call_tool, locomotion, 0, strafe, 1)
    await _connect(call_tool, is_strafing, 0, strafe, 4)
    await _connect(call_tool, strafe, 0, slot, 0)
    await _connect(call_tool, slot, 0, root, 0)
    for blend_time_pin in (2, 3):
        await call_tool(BLUEPRINT_TOOLS + 'SetPinValue', pin=_pin(strafe, blend_time_pin, 'EGPD_Input'), value=str(STRAFE_BLEND_SECONDS))

    compiled = await call_tool(BLUEPRINT_TOOLS + 'CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()}, bWarningsAsErrors=True)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    return {'compiled': compiled, 'saved': saved, 'root_motion_mode': str(unreal.get_default_object(blueprint.generated_class()).get_editor_property('root_motion_mode'))}


MOVEMENT_DATA = '/Game/_BossFight/Player/Data/DA_PlayerMovement'
PLAYER = '/Game/_BossFight/Player/BP_PlayerCharacter'
MESH_Z = -89.5


async def apply_player_movement(call_tool):
    data = unreal.load_asset(MOVEMENT_DATA)
    await _set(call_tool, data, {
        'WalkSpeed': WALK_SPEED,
        'RunSpeed': RUN_SPEED,
        'SprintSpeed': SPRINT_SPEED,
        'LockOnWalkSpeed': LOCK_ON_WALK_SPEED,
        'LockOnRunSpeed': LOCK_ON_RUN_SPEED,
        'LockOnStrafeSideClipAngle': LOCK_ON_STRAFE_SIDE_CLIP_ANGLE,
        'LockOnStrafeBackClipAngle': LOCK_ON_STRAFE_BACK_CLIP_ANGLE,
        'LockOnStrafeClipHysteresis': LOCK_ON_STRAFE_CLIP_HYSTERESIS,
    })
    player = unreal.load_asset(PLAYER)
    mesh = unreal.get_default_object(player.generated_class()).get_editor_property('mesh')
    location = mesh.get_editor_property('relative_location')
    await _set(call_tool, mesh, {'RelativeLocation': {'X': location.x, 'Y': location.y, 'Z': MESH_Z}})
    await call_tool(BLUEPRINT_TOOLS + 'CompileBlueprint', blueprint={'refPath': player.get_path_name()})
    saved = [unreal.EditorAssetLibrary.save_loaded_asset(asset, False) for asset in (data, player)]
    mesh = unreal.get_default_object(player.generated_class()).get_editor_property('mesh')
    return {'saved': saved, 'mesh_location': str(mesh.get_editor_property('relative_location')),
            'speeds': {name: data.get_editor_property(name) for name in ('walk_speed', 'run_speed', 'sprint_speed', 'lock_on_walk_speed', 'lock_on_run_speed',
                                                                         'lock_on_strafe_side_clip_angle', 'lock_on_strafe_back_clip_angle', 'lock_on_strafe_clip_hysteresis')}}
