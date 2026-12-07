# Rebuilds the player locomotion blend spaces, writes DA_PlayerMovement and rebuilds the ABP_Player anim graph.
# Free movement is the state machine Locomotion (Idle, Move, Stop). Lock-on is a directional blend space beside it,
# picked by a blend by bool on IsStrafing, then the default slot and an Inertialization node before the output pose.
# The machine's transitions are standard crossfades, so a state keeps updating while it blends out. Lyra ABP_Mannequin_Base
# has one Inertialization node; where it sits was not read. Here it is after the slot so montage blends reach it too.
# UBFPlayerAnimInstance decides the transitions, the lock-on clip direction and the warp angle; the graph only reads them.
# OnMoveBecomeRelevant sets the Move start position each time Move is entered.
# Stop is a sequence evaluator. OnStopBecomeRelevant sets the stop clip of the gait the player stopped from;
# OnStopUpdate distance matches it to the predicted stop distance and plays the rest once the capsule has stopped.
# Its Sequence and Explicit Time are Always Dynamic so the node functions can set them.
# It does not loop, as in Lyra: the stop clip keeps advancing while Stop blends out to Idle, and a looping evaluator
# wrapped to the running pose at the start of the clip (sprint distance matching reaches the clip end before the blend ends).
# The entry functions are Become Relevant, as in Lyra: Initial Update ran only on the first entry even with
# Always Reset On Entry (MoveEntryCount and StopEntryCount stayed at 1 over several stops in one PIE session).
# Run duplicate_player_clips.py first, then through unreal-mcp execute_python:
#   exec(open(r'G:/BossFight/SourceArt/Authoring/PlayerAnimation/build_player_locomotion.py', encoding='utf-8').read())
#   result = await build_player_locomotion(call_tool)
#   result = await apply_player_movement(call_tool)
#   result = await build_player_anim_blueprint(call_tool)
# Capsule speeds are the user's pick (spec 2026-12-06-locomotion-speed-stop-state-machine, AC1).
# Walk and run use the mixed method: the clip plays at the square root of capsule speed / clip root speed and
# Stride Warping (Graph mode) lengthens the stride for the rest. Clip root speeds are read from the duplicated clips.
# Sprint is Run_01 with the mixed method too, the user's pick of three configurations (AC1, 2026-12-07).
# Stop braking is constant deceleration per gait (friction 0). Walk and run stop where their stop clip's root stops
# from full speed (AC7); sprint stops at SPRINT_STOP_DISTANCE, short of Run_Stop_01, as a tuning value.
# The character blends these by the speed at release, so a stop between two gait speeds brakes in between.
# The loops keep their root track with Force Root Lock, so the capsule carries the character.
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

WALK_SPEED = 150.0
RUN_SPEED = 430.0
SPRINT_SPEED = 650.0
LOCK_ON_WALK_SPEED = WALK_SPEED
LOCK_ON_RUN_SPEED = RUN_SPEED

MOVE_SPEED_THRESHOLD = 1.0
MOVE_START_POSITION = 0.62
IDLE_TO_MOVE_BLEND_SECONDS = 0.2
MOVE_TO_IDLE_BLEND_SECONDS = 0.2

STOP_SPEED_THRESHOLD = 50.0
MOVE_TO_STOP_BLEND_SECONDS = 0.2
STOP_TO_MOVE_BLEND_SECONDS = 0.2
STOP_TO_IDLE_BLEND_SECONDS = 0.2
STOP_CLIPS = {'WalkStop': ('Walk_Stop_F', WALK_SPEED), 'RunStop': ('Jog_Stop_F', RUN_SPEED), 'SprintStop': ('Run_Stop_01', SPRINT_SPEED)}
SPRINT_STOP_DISTANCE = 200.0
DISTANCE_CURVE = 'Distance'

SPEED_SMOOTHING_SECONDS = 0.15
DIRECTION_SMOOTHING_SECONDS = 0.15
STRAFE_BLEND_SECONDS = 0.2

MOVE_BLEND_SPACE = 'BS_Locomotion'
RETIRED_BLEND_SPACES = ['BS_Locomotion_Run02Slowed', 'BS_Locomotion_Run01Rate', 'BS_Locomotion_Run01Mixed']

ANIM_BLUEPRINT = 'ABP_Player'
STATE_MACHINE = 'Locomotion'
MOVE_BECOME_RELEVANT = 'OnMoveBecomeRelevant'
STOP_BECOME_RELEVANT = 'OnStopBecomeRelevant'
STOP_UPDATE = 'OnStopUpdate'
ORIENTATION_ANGLE_PIN = 3
BLUEPRINT_TOOLS = 'BlueprintToolsets.BlueprintToolset.'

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

STRIDE_WARPING = {
    'Mode': 'Graph',
    'PelvisBone': {'BoneName': 'pelvis'},
    'IKFootRootBone': {'BoneName': 'ik_foot_root'},
    'FootDefinitions': [
        {'IKFootBone': {'BoneName': 'ik_foot_l'}, 'FKFootBone': {'BoneName': 'foot_l'}, 'ThighBone': {'BoneName': 'thigh_l'}},
        {'IKFootBone': {'BoneName': 'ik_foot_r'}, 'FKFootBone': {'BoneName': 'foot_r'}, 'ThighBone': {'BoneName': 'thigh_r'}},
    ],
    'StrideScaleModifier': {'bClampResult': True, 'bInterpResult': True, 'ClampMin': 0.5, 'ClampMax': 2.0,
                            'InterpSpeedIncreasing': 10.0, 'InterpSpeedDecreasing': 10.0},
}


def _clip_path(name):
    return '%s/AS_Player_%s.AS_Player_%s' % (CLIP_FOLDER, name, name)


def _clip(name):
    return {'refPath': _clip_path(name)}


def clip_root_speed(name):
    sequence = unreal.load_asset(_clip_path(name))
    length = sequence.get_play_length()
    start = unreal.AnimationLibrary.get_bone_pose_for_time(sequence, 'root', 0.0, False).translation
    end = unreal.AnimationLibrary.get_bone_pose_for_time(sequence, 'root', length, False).translation
    return math.hypot(end.x - start.x, end.y - start.y) / length


def play_rate(clip, capsule_speed, method):
    ratio = capsule_speed / clip_root_speed(clip)
    if method == 'rate':
        return ratio
    if method == 'mixed':
        return math.sqrt(ratio)
    raise ValueError(method)


def _find_or_create(name, factory):
    path = CLIP_FOLDER + '/' + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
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


def _describe_samples(blend_space):
    return [(sample.get_editor_property('animation').get_name(), round(sample.get_editor_property('sample_value').x, 1),
             round(sample.get_editor_property('sample_value').y, 1), round(sample.get_editor_property('rate_scale'), 4))
            for sample in blend_space.get_editor_property('sample_data')]


async def _set(call_tool, asset, values):
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': asset.get_path_name()}, values=json.dumps(values))


async def _build_move_blend_space(call_tool):
    blend_space = _find_or_create(MOVE_BLEND_SPACE, unreal.BlendSpaceFactory1D())
    samples = [
        _sample('Walk_Loop_F', WALK_SPEED, 0.0, play_rate('Walk_Loop_F', WALK_SPEED, 'mixed')),
        _sample('Jog_Loop_F', RUN_SPEED, 0.0, play_rate('Jog_Loop_F', RUN_SPEED, 'mixed')),
        _sample('Run_01', SPRINT_SPEED, 0.0, play_rate('Run_01', SPRINT_SPEED, 'mixed')),
    ]
    await _set(call_tool, blend_space, {
        'BlendParameters': [_axis('Speed', 0.0, _axis_max(SPRINT_SPEED), 4, False), _axis('None', 0.0, 100.0, 4, False), _axis('None', 0.0, 100.0, 4, False)],
        'InterpolationParam': [_smoothing(SPEED_SMOOTHING_SECONDS), _smoothing(0.0), _smoothing(0.0)],
    })
    await _set(call_tool, blend_space, {'SampleData': []})
    await _set(call_tool, blend_space, {'SampleData': samples})
    return blend_space


async def build_player_locomotion(call_tool):
    move = await _build_move_blend_space(call_tool)

    lock_on = _find_or_create('BS_LockOnLocomotion', unreal.BlendSpaceFactoryNew())
    samples = [_sample('Idle', direction, 0.0) for direction, _ in DIRECTIONS]
    for gait, speed in (('Walk', LOCK_ON_WALK_SPEED), ('Jog', LOCK_ON_RUN_SPEED)):
        samples += [_sample('%s_Loop_%s' % (gait, suffix), direction, speed, play_rate('%s_Loop_%s' % (gait, suffix), speed, 'mixed'))
                    for direction, suffix in DIRECTIONS]
    await _set(call_tool, lock_on, {
        'BlendParameters': [_axis('Direction', -180.0, 180.0, 8, True), _axis('Speed', 0.0, _axis_max(LOCK_ON_RUN_SPEED), 4, False), _axis('None', 0.0, 100.0, 4, False)],
        'InterpolationParam': [_smoothing(DIRECTION_SMOOTHING_SECONDS), _smoothing(SPEED_SMOOTHING_SECONDS), _smoothing(0.0)],
    })
    await _set(call_tool, lock_on, {'SampleData': []})
    await _set(call_tool, lock_on, {'SampleData': samples})

    built = [move, lock_on]
    saved = [unreal.EditorAssetLibrary.save_loaded_asset(asset, False) for asset in built]
    return {
        'saved': saved,
        'out_of_bounds': sum((_out_of_bounds(asset) for asset in built), []),
        'samples': {asset.get_name(): _describe_samples(asset) for asset in built},
    }


MOVEMENT_DATA = '/Game/_BossFight/Player/Data/DA_PlayerMovement'
PLAYER = '/Game/_BossFight/Player/BP_PlayerCharacter'
MESH_Z = -89.5


def stop_clip_distance(clip):
    values = unreal.AnimationLibrary.get_float_keys(unreal.load_asset(_clip_path(clip)), DISTANCE_CURVE)[1]
    if not values:
        raise RuntimeError('%s has no %s curve; run duplicate_player_clips.py' % (clip, DISTANCE_CURVE))
    return -values[0]


def stop_settings():
    result = {}
    for key, (clip, speed) in STOP_CLIPS.items():
        distance = SPRINT_STOP_DISTANCE if key == 'SprintStop' else stop_clip_distance(clip)
        result[key] = {'Clip': {'refPath': _clip_path(clip)}, 'BrakingDeceleration': round(speed * speed / (2.0 * distance), 1), 'BrakingFriction': 0.0}
    return result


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
        'MoveSpeedThreshold': MOVE_SPEED_THRESHOLD,
        'MoveStartPosition': MOVE_START_POSITION,
        'IdleToMoveBlendSeconds': IDLE_TO_MOVE_BLEND_SECONDS,
        'MoveToIdleBlendSeconds': MOVE_TO_IDLE_BLEND_SECONDS,
        'StopSpeedThreshold': STOP_SPEED_THRESHOLD,
        'MoveToStopBlendSeconds': MOVE_TO_STOP_BLEND_SECONDS,
        'StopToMoveBlendSeconds': STOP_TO_MOVE_BLEND_SECONDS,
        'StopToIdleBlendSeconds': STOP_TO_IDLE_BLEND_SECONDS,
        **stop_settings(),
    })
    player = unreal.load_asset(PLAYER)
    mesh = unreal.get_default_object(player.generated_class()).get_editor_property('mesh')
    location = mesh.get_editor_property('relative_location')
    await _set(call_tool, mesh, {'RelativeLocation': {'X': location.x, 'Y': location.y, 'Z': MESH_Z}})
    await call_tool(BLUEPRINT_TOOLS + 'CompileBlueprint', blueprint={'refPath': player.get_path_name()})
    saved = [unreal.EditorAssetLibrary.save_loaded_asset(asset, False) for asset in (data, player)]
    mesh = unreal.get_default_object(player.generated_class()).get_editor_property('mesh')
    names = ('walk_speed', 'run_speed', 'sprint_speed', 'lock_on_walk_speed', 'lock_on_run_speed', 'lock_on_strafe_side_clip_angle',
             'lock_on_strafe_back_clip_angle', 'lock_on_strafe_clip_hysteresis', 'move_speed_threshold', 'move_start_position',
             'idle_to_move_blend_seconds', 'move_to_idle_blend_seconds', 'stop_speed_threshold', 'move_to_stop_blend_seconds',
             'stop_to_move_blend_seconds', 'stop_to_idle_blend_seconds')
    values = {name: data.get_editor_property(name) for name in names}
    for name in ('walk_stop', 'run_stop', 'sprint_stop'):
        stop = data.get_editor_property(name)
        clip = stop.get_editor_property('clip')
        values[name] = {'clip': clip.get_name() if clip else None, 'braking_deceleration': stop.get_editor_property('braking_deceleration'),
                        'braking_friction': stop.get_editor_property('braking_friction')}
    return {'saved': saved, 'mesh_location': str(mesh.get_editor_property('relative_location')), 'values': values}


def _node_path(node):
    return {'refPath': node['refPath']}


def _pin(node, index, direction):
    return {'node': _node_path(node), 'indexId': index, 'direction': direction}


async def _connect(call_tool, source, source_index, target, target_index):
    await call_tool(BLUEPRINT_TOOLS + 'ConnectPins', outputPin=_pin(source, source_index, 'EGPD_Output'), inputPin=_pin(target, target_index, 'EGPD_Input'))


async def _create(call_tool, graph, type_id, x, y):
    return await call_tool(BLUEPRINT_TOOLS + 'CreateNode', graph=graph, typeId=type_id, pos={'x': x, 'y': y})


async def _set_node(call_tool, node, values):
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': node['refPath']}, values=json.dumps(values))


async def _input_pins(call_tool, node):
    info = await call_tool(BLUEPRINT_TOOLS + 'GetNodeInfos', nodes=[_node_path(node)])
    return {pin['name']: pin['pinId']['indexId'] for pin in info[0]['inputPins']}


async def _stride_warping(call_tool, graph, source, x, y):
    types = await call_tool(BLUEPRINT_TOOLS + 'FindNodeTypes', graph=graph, typeIdFilter='StrideWarping')
    warping = await _create(call_tool, graph, next(t for t in types if t.startswith('Animation|')), x, y)
    await _set_node(call_tool, warping, {'Node': STRIDE_WARPING})
    pins = await _input_pins(call_tool, warping)
    speed = await _create(call_tool, graph, 'Variables|Locomotion|GetGroundSpeed', x - 250, y + 200)
    to_component = await _create(call_tool, graph, 'Animation|ConvertSpaces|LocalToComponent', x - 220, y)
    await _connect(call_tool, source, 0, to_component, 0)
    await _connect(call_tool, to_component, 0, warping, pins['ComponentPose'])
    await _connect(call_tool, speed, 0, warping, pins['LocomotionSpeed'])
    return warping


async def _state_result(call_tool, state_graph):
    nodes = await call_tool(BLUEPRINT_TOOLS + 'FindNodes', graph=state_graph)
    return next(node for node in nodes if 'StateResult' in node['refPath'])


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


async def _build_locomotion_state_machine(call_tool, graph, movement):
    authoring = unreal.BFAnimationAuthoringLibrary
    machine = await _create(call_tool, graph, 'Animation|StateMachines|StateMachine', -700, -250)
    machine_graph = authoring.get_state_machine_graph(unreal.find_object(None, machine['refPath']))
    unreal.BlueprintEditorLibrary.rename_graph(machine_graph, STATE_MACHINE)

    idle = authoring.add_state(machine_graph, 'Idle', unreal.Vector2D(0.0, 0.0))
    move = authoring.add_state(machine_graph, 'Move', unreal.Vector2D(400.0, 0.0))
    stop = authoring.add_state(machine_graph, 'Stop', unreal.Vector2D(200.0, 300.0))
    if not authoring.connect_entry(machine_graph, idle):
        raise RuntimeError('could not connect the entry to Idle')
    authoring.set_state_always_reset_on_entry(move, True)
    authoring.set_state_always_reset_on_entry(stop, True)
    blend = movement.get_editor_property
    for source, target, blend_seconds, rule in (
            (idle, move, blend('idle_to_move_blend_seconds'), 'bShouldEnterMove'),
            (move, stop, blend('move_to_stop_blend_seconds'), 'bShouldEnterStop'),
            (move, idle, blend('move_to_idle_blend_seconds'), 'bShouldEnterIdle'),
            (stop, move, blend('stop_to_move_blend_seconds'), 'bShouldEnterMove'),
            (stop, idle, blend('stop_to_idle_blend_seconds'), 'bShouldLeaveStop')):
        transition = authoring.add_transition(source, target, blend_seconds)
        if not transition or not authoring.bind_transition_rule_to_bool(transition, rule):
            raise RuntimeError('could not bind %s on %s' % (rule, transition))

    idle_graph = {'refPath': authoring.get_bound_graph(idle).get_path_name()}
    idle_player = await _create(call_tool, idle_graph, 'Animation|Sequences|SequencePlayer', -300, 0)
    await _set_node(call_tool, idle_player, {'Node': {'Sequence': _clip('Idle')}})
    await _connect(call_tool, idle_player, 0, await _state_result(call_tool, idle_graph), 0)

    move_graph = {'refPath': authoring.get_bound_graph(move).get_path_name()}
    move_player = await _create(call_tool, move_graph, 'Animation|BlendSpaces|BlendspacePlayer', -900, 0)
    await _set_node(call_tool, move_player, {'Node': {'BlendSpace': {'refPath': '%s/%s.%s' % (CLIP_FOLDER, MOVE_BLEND_SPACE, MOVE_BLEND_SPACE)}}})
    if not authoring.bind_node_function(unreal.find_object(None, move_player['refPath']), unreal.BFAnimNodeFunction.BECOME_RELEVANT, MOVE_BECOME_RELEVANT):
        raise RuntimeError('could not bind ' + MOVE_BECOME_RELEVANT)
    move_speed = await _create(call_tool, move_graph, 'Variables|Locomotion|GetGroundSpeed', -1150, 50)
    await _connect(call_tool, move_speed, 0, move_player, 0)
    warping = await _stride_warping(call_tool, move_graph, move_player, -400, 0)
    to_local = await _create(call_tool, move_graph, 'Animation|ConvertSpaces|ComponentToLocal', -150, 0)
    await _connect(call_tool, warping, 0, to_local, 0)
    await _connect(call_tool, to_local, 0, await _state_result(call_tool, move_graph), 0)

    stop_graph = {'refPath': authoring.get_bound_graph(stop).get_path_name()}
    stop_evaluator = await _create(call_tool, stop_graph, 'Animation|Sequences|SequenceEvaluator', -300, 0)
    await _set_node(call_tool, stop_evaluator, {'Node': {'Sequence': _clip(STOP_CLIPS['RunStop'][0]), 'bTeleportToExplicitTime': True, 'bShouldLoop': False}})
    evaluator = unreal.find_object(None, stop_evaluator['refPath'])
    for name in ('Sequence', 'ExplicitTime'):
        if not authoring.set_node_property_always_dynamic(evaluator, name, True):
            raise RuntimeError('could not make %s always dynamic' % name)
    for function, name in ((unreal.BFAnimNodeFunction.BECOME_RELEVANT, STOP_BECOME_RELEVANT), (unreal.BFAnimNodeFunction.UPDATE, STOP_UPDATE)):
        if not authoring.bind_node_function(evaluator, function, name):
            raise RuntimeError('could not bind ' + name)
    await _connect(call_tool, stop_evaluator, 0, await _state_result(call_tool, stop_graph), 0)
    return machine, machine_graph


async def build_player_anim_blueprint(call_tool):
    blueprint = _find_or_create_anim_blueprint()
    movement = unreal.load_asset(MOVEMENT_DATA)
    graph = {'refPath': blueprint.get_path_name() + ':AnimGraph'}

    root = None
    for node in await call_tool(BLUEPRINT_TOOLS + 'FindNodes', graph=graph):
        if 'AnimGraphNode_Root' in node['refPath']:
            root = node
        else:
            await call_tool(BLUEPRINT_TOOLS + 'DeleteNode', node=_node_path(node))
    if not root:
        raise RuntimeError('AnimGraph has no output pose')

    machine, machine_graph = await _build_locomotion_state_machine(call_tool, graph, movement)

    lock_on = await _create(call_tool, graph, 'Animation|BlendSpaces|BlendspacePlayer', -1400, 300)
    await _set_node(call_tool, lock_on, {'Node': {'BlendSpace': {'refPath': CLIP_FOLDER + '/BS_LockOnLocomotion.BS_LockOnLocomotion'}}})
    clip_direction = await _create(call_tool, graph, 'Variables|Locomotion|GetLockOnClipDirection', -1700, 300)
    lock_on_speed = await _create(call_tool, graph, 'Variables|Locomotion|GetGroundSpeed', -1700, 400)
    await _connect(call_tool, clip_direction, 0, lock_on, 0)
    await _connect(call_tool, lock_on_speed, 0, lock_on, 1)
    stride = await _stride_warping(call_tool, graph, lock_on, -950, 300)
    orientation = await _create(call_tool, graph, 'Animation|SkeletalControls|OrientationWarping', -700, 300)
    await _set_node(call_tool, orientation, {'Node': ORIENTATION_WARPING})
    warp_angle = await _create(call_tool, graph, 'Variables|Locomotion|GetOrientationWarpAngle', -950, 550)
    to_local = await _create(call_tool, graph, 'Animation|ConvertSpaces|ComponentToLocal', -450, 300)
    await _connect(call_tool, stride, 0, orientation, 0)
    await _connect(call_tool, warp_angle, 0, orientation, ORIENTATION_ANGLE_PIN)
    await _connect(call_tool, orientation, 0, to_local, 0)

    strafe = await _create(call_tool, graph, 'Animation|Blends|BlendPosesbybool', -250, 0)
    is_strafing = await _create(call_tool, graph, 'Variables|Locomotion|GetIsStrafing', -450, 500)
    slot = await _create(call_tool, graph, "Animation|Montage|Slot'DefaultSlot'", -50, 0)
    inertialization_types = await call_tool(BLUEPRINT_TOOLS + 'FindNodeTypes', graph=graph, typeIdFilter='Inertialization')
    inertialization = await _create(call_tool, graph, next(t for t in inertialization_types if t.startswith('Animation|') and t.endswith('Inertialization')), 150, 0)
    await _connect(call_tool, to_local, 0, strafe, 0)
    await _connect(call_tool, machine, 0, strafe, 1)
    await _connect(call_tool, is_strafing, 0, strafe, 4)
    await _connect(call_tool, strafe, 0, slot, 0)
    await _connect(call_tool, slot, 0, inertialization, 0)
    await _connect(call_tool, inertialization, 0, root, 0)
    for blend_time_pin in (2, 3):
        await call_tool(BLUEPRINT_TOOLS + 'SetPinValue', pin=_pin(strafe, blend_time_pin, 'EGPD_Input'), value=str(STRAFE_BLEND_SECONDS))

    compiled = await call_tool(BLUEPRINT_TOOLS + 'CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()}, bWarningsAsErrors=True)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    return {
        'compiled': compiled,
        'saved': saved,
        'state_machine': list(unreal.BFAnimationAuthoringLibrary.describe_state_machine(machine_graph)),
        'root_motion_mode': str(unreal.get_default_object(blueprint.generated_class()).get_editor_property('root_motion_mode')),
    }


def remove_retired_blend_spaces():
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    options = unreal.AssetRegistryDependencyOptions(include_soft_package_references=True, include_hard_package_references=True)
    result = {}
    for name in RETIRED_BLEND_SPACES:
        path = CLIP_FOLDER + '/' + name
        if not unreal.EditorAssetLibrary.does_asset_exist(path):
            result[name] = 'absent'
            continue
        referencers = [str(r) for r in registry.get_referencers(path, options) or [] if str(r) != path and unreal.EditorAssetLibrary.does_asset_exist(str(r))]
        result[name] = {'referencers': referencers} if referencers else unreal.EditorAssetLibrary.delete_asset(path)
    return result
