# Rebuilds the player locomotion blend spaces, writes DA_PlayerMovement and rebuilds the ABP_Player anim graph.
# Free movement is the state machine Locomotion (Idle, Move, Stop). Lock-on is a directional blend space beside it,
# picked by a blend by bool on IsStrafing, then the default slot and an Inertialization node before the output pose.
# Between the strafe blend and the slot sits the upper body layer: the locomotion
# pose is cached once, and a Layered blend per bone (spine_01 and its children, mesh space rotation) puts the Guard state
# machine over it with a fixed weight of 1. A weight bound to a slot weight left the upper body unchanged in the premise check,
# because a branch at weight 0 is not updated. The Guard machine's Down state plays the cached locomotion pose, so the layer
# changes nothing until the guard is raised. Begin and End play their clip once; Begin hands over to Idle and End to Down
# when the clip runs out. Guard_Idle drifts up to 7 cm from its first pose over its loop and Guard_End starts from that first
# pose, so lowering (and turning back in the middle of Begin or End) uses inertialization: the next clip starts at once and the
# pose difference decays, instead of a cut or a crossfade that delays the clip. Raising works the same way: the locomotion
# idle drifts up to 7 cm from Guard_Begin's first pose. Begin and End hand over when their clip ends,
# and End hands back to the locomotion pose by inertialization too. The legs keep the locomotion below the layer. Full body montages (guard hit, Guard Break, attacks)
# play on the default slot after the layer, which keeps updating the pose under it. After the Guard layer sits the Flask layer:
# the Guard layer's pose is cached once, and a second Layered blend per bone
# (spine_01 and its children, mesh space rotation with a ramp of weights up the spine, see FLASK_LAYER_BLEND_DEPTH) puts the slot
# UPPER_BODY_SLOT over it, so the Flask montage reaches only spine_01 and its children and the legs keep walking. With no montage
# on the slot both inputs are the same pose, so the Guard layer passes through unchanged. The Flask clip is mirrored, so its hips
# stand 50 degrees from the locomotion Idle hips (25 degrees from walking hips). Mesh space at full weight from spine_01 put that
# whole difference into the pelvis-spine_01 joint (48 degrees); local space kept the clip's bend but turned the chest and
# head with the locomotion hips, so the character drank looking to the side (chest 21, head 36-43 degrees off the front).
# The ramp keeps the head on the clip's facing and spreads the twist over the spine.
# The slot is in the skeleton's DefaultGroup, so a full body montage started on the
# default slot stops it, as a Dodge Roll should.
# The machine's transitions are standard crossfades, so a state keeps updating while it blends out. Lyra ABP_Mannequin_Base
# has one Inertialization node; where it sits was not read. Here it is after the slot so montage blends reach it too.
# UBFPlayerAnimInstance decides the transitions, the lock-on clip direction and the warp angle; the graph only reads them.
# OnMoveBecomeRelevant sets the Move start position each time Move is entered.
# Stop is a sequence evaluator. OnStopBecomeRelevant sets the stop clip of the gait the player stopped from;
# OnStopUpdate distance matches it to the predicted stop distance and plays the rest once the capsule has stopped.
# Its Sequence and Explicit Time are Always Dynamic so the node functions can set them.
# It does not loop, as in Lyra: the stop clip keeps advancing while Stop blends out to Idle, and a looping evaluator
# wrapped to the running pose at the start of the clip (sprint distance matching reaches the clip end before the blend ends).
# The turn in place of a standing locked-on body is a sequence evaluator blended over the lock-on pose, below the guard layer, so
# the legs step under a raised shield. OnTurnInPlaceUpdate sets its clip and time. TurnInPlaceWeight is the share of the clip: a
# 45 degree turn takes half of the 90 degree clip, so that the planted foot turns back as far as the capsule turns. It does not
# teleport to the explicit time, so the footsteps of the clip fire.
# The entry functions are Become Relevant, as in Lyra: Initial Update ran only on the first entry even with
# Always Reset On Entry (MoveEntryCount and StopEntryCount stayed at 1 over several stops in one PIE session).
# Run duplicate_player_clips.py first, then in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/PlayerAnimation/build_player_locomotion.py', encoding='utf-8').read())
#   result = await build_player_locomotion(call_tool)
#   result = await apply_player_movement(call_tool)
#   result = await build_player_anim_blueprint(call_tool)
# insert_turn_in_place(call_tool) puts only the turn in place into the graph that is there.
# Capsule speeds are the user's pick.
# Walk and run use the mixed method: the clip plays at the square root of capsule speed / clip root speed and
# Stride Warping (Graph mode) lengthens the stride for the rest. Clip root speeds are read from the duplicated clips.
# Sprint is Run_01 with the mixed method too, the user's pick of three configurations (2026-12-07).
# Stop braking is constant deceleration per gait (friction 0). Walk and run stop where their stop clip's root stops
# from full speed; sprint stops at SPRINT_STOP_DISTANCE, short of Run_Stop_01, as a tuning value.
# The character blends these by the speed at release, so a stop between two gait speeds brakes in between.
# The loops keep their root track with Force Root Lock, so the capsule carries the character.
# Lock-on samples use the four cardinal loops at the free walk and run speeds. The BR and BL loops are side steps
# with the body turned back, so they are not used.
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
TURN_IN_PLACE_ANGLE = 45.0
QUARTER_TURN_SECONDS = 0.17
HALF_TURN_SECONDS = 0.27
TURN_IN_PLACE_CLIP_SECONDS = 0.8
SPRINT_STOP_TURN_DELAY_SECONDS = 1.3
# Above 90, since the 90 degree clip covers a little more at full weight with little slip.
HALF_TURN_CLIP_ANGLE = 100.0
TURN_IN_PLACE_BLEND_IN_SECONDS = 0.1
TURN_IN_PLACE_BLEND_OUT_SECONDS = 0.2
# The clip and the time at which its root has finished the turn, as duplicate_player_clips.py baked it (TURN_CLIPS).
TURN_IN_PLACE_CLIPS = {'QuarterTurnLeft': ('TurnInPlace_90_L', 1.0), 'QuarterTurnRight': ('TurnInPlace_90_R', 1.0),
                       'HalfTurnLeft': ('TurnInPlace_180_L', 1.1), 'HalfTurnRight': ('TurnInPlace_180_R', 1.1)}
TURN_IN_PLACE_UPDATE = 'OnTurnInPlaceUpdate'
TURN_IN_PLACE_WEIGHT = 'TurnInPlaceWeight'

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

LOCOMOTION_CACHE = 'Locomotion'
GUARD_STATE_MACHINE = 'Guard'
UPPER_BODY_ROOT_BONE = 'spine_01'
UPPER_BODY_SLOT = 'UpperBody'
# The change between the two Flask slots goes through a Dead Blending node of its own: the Inertialization node at the end of the graph
# drops the speed that runs past the target, so a press late in the stow stopped the hand in one frame. The guard's requests must not
# reach that node. A cached pose updates through the first of its users with the same weight, so the Flask layer updates its base pose
# first (bUpdateBasePoseFirst) and the end node does not forward (bForwardRequestsThroughSkippedCachedPoseNodes).
UPPER_BODY_CHAIN_SLOT = 'UpperBodyChain'
FLASK_CHAIN_BLEND_SECONDS = 0.25
FLASK_CHAIN_VARIABLE = 'bFlaskChaining'
UPPER_BODY_CACHE = 'UpperBodyBase'
# Flask layer weights: a ramp up the spine in mesh space, after Lyra's upper body mask (ABP_Mannequin_Base, SK_Mannequin
# UpperBodyLowerBodySplitMask, mesh space rotation: spine_01..05 0.2..0.6, clavicles and neck_01 0.75, arms and head 1.0).
# Here spine_01 at depth 6 gives spine_01..05 1/6..5/6 and 1.0 from the clavicles and neck_01 up. Lyra's 0.75 on the clavicles
# and neck moved the drinking hand against the head (hand_r in the Head frame 4.3 cm off the clip, nearest hand to Head 28.4 ->
# 23.0 cm), so every bone above spine_05 takes the clip at full weight: arms, neck and head keep the clip's pose to each
# other (0.6 cm) and the flask stays where the clip puts it. The head keeps the clip's facing (front), and the twist between the locomotion hips and the clip chest is spread over
# spine_01..05 (8-11 deg a joint standing). The clip itself drinks with the chest 24 deg off the front and the head turned to the
# front, so the chest stays 15 deg (standing) to 18 deg (walking) off the front; turning it to the front would turn the head away.
# The pelvis stays on locomotion so the feet do not move.
FLASK_LAYER_BLEND_DEPTH = 6
FLASK_LAYER_MESH_SPACE_ROTATION = True
UPPER_BODY_SLOT_GROUP = 'DefaultGroup'
GUARD_RAISE_BLEND_SECONDS = 0.3
GUARD_LOWER_BLEND_SECONDS = 0.3
GUARD_END_TO_DOWN_BLEND_SECONDS = 0.2
GUARD_CLIPS = {'Begin': ('Guard_Begin', False), 'Idle': ('Guard_Idle', True), 'End': ('Guard_End', False)}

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


NOTIFY_TRIGGER_MODE = 'HighestWeightedAnimation'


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
        'NotifyTriggerMode': NOTIFY_TRIGGER_MODE,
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
        'NotifyTriggerMode': NOTIFY_TRIGGER_MODE,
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
        'TurnInPlaceAngle': TURN_IN_PLACE_ANGLE,
        'QuarterTurnSeconds': QUARTER_TURN_SECONDS,
        'HalfTurnSeconds': HALF_TURN_SECONDS,
        'TurnInPlaceClipSeconds': TURN_IN_PLACE_CLIP_SECONDS,
        'SprintStopTurnDelaySeconds': SPRINT_STOP_TURN_DELAY_SECONDS,
        'HalfTurnClipAngle': HALF_TURN_CLIP_ANGLE,
        'TurnInPlaceBlendInSeconds': TURN_IN_PLACE_BLEND_IN_SECONDS,
        'TurnInPlaceBlendOutSeconds': TURN_IN_PLACE_BLEND_OUT_SECONDS,
        **{name: {'Clip': _clip(clip), 'TurnEndSeconds': seconds} for name, (clip, seconds) in TURN_IN_PLACE_CLIPS.items()},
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
             'stop_to_move_blend_seconds', 'stop_to_idle_blend_seconds', 'turn_in_place_angle', 'quarter_turn_seconds', 'half_turn_seconds',
             'turn_in_place_clip_seconds', 'sprint_stop_turn_delay_seconds', 'half_turn_clip_angle', 'turn_in_place_blend_in_seconds',
             'turn_in_place_blend_out_seconds')
    values = {name: data.get_editor_property(name) for name in names}
    for name in ('quarter_turn_left', 'quarter_turn_right', 'half_turn_left', 'half_turn_right'):
        turn = data.get_editor_property(name)
        clip = turn.get_editor_property('clip')
        values[name] = {'clip': clip.get_name() if clip else None, 'turn_end_seconds': turn.get_editor_property('turn_end_seconds')}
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


def _create_anim_node(graph, node_class, x, y):
    node = unreal.BFAnimationAuthoringLibrary.add_anim_graph_node(unreal.load_object(None, graph['refPath']), node_class, unreal.Vector2D(x, y))
    if not node:
        raise RuntimeError('Cannot create ' + node_class.__name__)
    return {'refPath': node.get_path_name()}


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


async def _build_guard_state_machine(call_tool, graph, save_cached_pose):
    authoring = unreal.BFAnimationAuthoringLibrary
    machine = await _create(call_tool, graph, 'Animation|StateMachines|StateMachine', 150, 300)
    machine_graph = authoring.get_state_machine_graph(unreal.find_object(None, machine['refPath']))
    unreal.BlueprintEditorLibrary.rename_graph(machine_graph, GUARD_STATE_MACHINE)

    states = {
        'Down': authoring.add_state(machine_graph, 'Down', unreal.Vector2D(0.0, 0.0)),
        'Begin': authoring.add_state(machine_graph, 'Begin', unreal.Vector2D(400.0, -150.0)),
        'Idle': authoring.add_state(machine_graph, 'Idle', unreal.Vector2D(800.0, 0.0)),
        'End': authoring.add_state(machine_graph, 'End', unreal.Vector2D(400.0, 200.0)),
    }
    if not authoring.connect_entry(machine_graph, states['Down']):
        raise RuntimeError('could not connect the entry to Down')
    for name in ('Begin', 'End'):
        authoring.set_state_always_reset_on_entry(states[name], True)
    crossfade = unreal.TransitionLogicType.TLT_STANDARD_BLEND
    inertial = unreal.TransitionLogicType.TLT_INERTIALIZATION
    for source, target, blend_seconds, rule, logic in (
            ('Down', 'Begin', GUARD_RAISE_BLEND_SECONDS, 'bGuardRaised', inertial),
            ('Begin', 'Idle', 0.0, None, crossfade),
            ('Begin', 'End', GUARD_LOWER_BLEND_SECONDS, 'bGuardLowered', inertial),
            ('Idle', 'End', GUARD_LOWER_BLEND_SECONDS, 'bGuardLowered', inertial),
            ('End', 'Down', GUARD_END_TO_DOWN_BLEND_SECONDS, None, inertial),
            ('End', 'Begin', GUARD_RAISE_BLEND_SECONDS, 'bGuardRaised', inertial)):
        transition = authoring.add_transition(states[source], states[target], blend_seconds)
        if transition:
            transition.set_editor_property('logic_type', logic)
        bound = authoring.set_transition_automatic_rule(transition, True) if rule is None else authoring.bind_transition_rule_to_bool(transition, rule)
        if transition and rule is None:
            # An automatic rule fires when the time left in the clip falls under the blend time unless a trigger time is set.
            # Firing at the clip end keeps Guard_End whole; a 0.2 s early crossfade sped up its tail by up to 1.7x.
            transition.set_editor_property('automatic_rule_trigger_time', 0.0)
        if not transition or not bound:
            raise RuntimeError('could not set the rule of %s -> %s' % (source, target))

    down_graph = authoring.get_bound_graph(states['Down'])
    cached = authoring.add_use_cached_pose(down_graph, save_cached_pose, unreal.Vector2D(-300.0, 0.0))
    if not cached:
        raise RuntimeError('could not add the cached locomotion pose to Down')
    down_ref = {'refPath': down_graph.get_path_name()}
    await _connect(call_tool, {'refPath': cached.get_path_name()}, 0, await _state_result(call_tool, down_ref), 0)
    for name, (clip, loop) in GUARD_CLIPS.items():
        state_graph = {'refPath': authoring.get_bound_graph(states[name]).get_path_name()}
        player = await _create(call_tool, state_graph, 'Animation|Sequences|SequencePlayer', -300, 0)
        await _set_node(call_tool, player, {'Node': {'Sequence': _clip(clip), 'bLoopAnimation': loop}})
        await _connect(call_tool, player, 0, await _state_result(call_tool, state_graph), 0)
    return machine, machine_graph


def _register_upper_body_slot():
    skeleton = unreal.load_asset(SKELETON)
    if not unreal.BFAnimationAuthoringLibrary.add_slot_to_group(skeleton, UPPER_BODY_SLOT, UPPER_BODY_SLOT_GROUP):
        raise RuntimeError('could not add the slot %s to %s' % (UPPER_BODY_SLOT, SKELETON))
    unreal.EditorAssetLibrary.save_loaded_asset(skeleton, False)


async def _build_upper_body_layer(call_tool, blueprint, graph, source):
    _register_upper_body_slot()
    authoring = unreal.BFAnimationAuthoringLibrary
    anim_graph = unreal.find_object(None, graph['refPath'])
    save = authoring.add_save_cached_pose(anim_graph, LOCOMOTION_CACHE, unreal.Vector2D(-50.0, 0.0))
    base = authoring.add_use_cached_pose(anim_graph, save, unreal.Vector2D(150.0, 0.0)) if save else None
    if not save or not base:
        raise RuntimeError('could not add the locomotion cached pose')
    save_ref = {'refPath': save.get_path_name()}
    base_ref = {'refPath': base.get_path_name()}
    await _connect(call_tool, source, 0, save_ref, 0)

    guard, guard_graph = await _build_guard_state_machine(call_tool, graph, save)
    types = await call_tool(BLUEPRINT_TOOLS + 'FindNodeTypes', graph=graph, typeIdFilter='Layered')
    layered = await _create(call_tool, graph, next(t for t in types if t.startswith('Animation|') and 'perbone' in t.replace(' ', '').lower()), 450, 0)
    await _set_node(call_tool, layered, {'Node': {
        'LayerSetup': [{'BranchFilters': [{'BoneName': UPPER_BODY_ROOT_BONE, 'BlendDepth': 0}]}],
        'bMeshSpaceRotationBlend': True,
    }})
    pins = await _input_pins(call_tool, layered)
    await _connect(call_tool, base_ref, 0, layered, pins['BasePose'])
    await _connect(call_tool, guard, 0, layered, pins['BlendPoses_0'])
    await call_tool(BLUEPRINT_TOOLS + 'SetPinValue', pin=_pin(layered, pins['BlendWeights_0'], 'EGPD_Input'), value='1.0')

    upper_save = authoring.add_save_cached_pose(anim_graph, UPPER_BODY_CACHE, unreal.Vector2D(650.0, 0.0))
    upper_base = authoring.add_use_cached_pose(anim_graph, upper_save, unreal.Vector2D(850.0, 0.0)) if upper_save else None
    upper_source = authoring.add_use_cached_pose(anim_graph, upper_save, unreal.Vector2D(650.0, 250.0)) if upper_save else None
    if not upper_save or not upper_base or not upper_source:
        raise RuntimeError('could not add the upper body cached pose')
    await _connect(call_tool, layered, 0, {'refPath': upper_save.get_path_name()}, 0)
    flask = await _create(call_tool, graph, next(t for t in types if t.startswith('Animation|') and 'perbone' in t.replace(' ', '').lower()), 1050, 0)
    await _set_node(call_tool, flask, {'Node': {
        'LayerSetup': [{'BranchFilters': [{'BoneName': UPPER_BODY_ROOT_BONE, 'BlendDepth': FLASK_LAYER_BLEND_DEPTH}]}],
        'bMeshSpaceRotationBlend': FLASK_LAYER_MESH_SPACE_ROTATION,
    }})
    flask_pins = await _input_pins(call_tool, flask)
    await _connect(call_tool, {'refPath': upper_base.get_path_name()}, 0, flask, flask_pins['BasePose'])
    upper_slot = await _create(call_tool, graph, "Animation|Montage|Slot'DefaultSlot'", 850, 250)
    await _set_node(call_tool, upper_slot, {'Node': {'SlotName': UPPER_BODY_SLOT, 'bAlwaysUpdateSourcePose': True}})
    await _connect(call_tool, {'refPath': upper_source.get_path_name()}, 0, upper_slot, 0)
    await _connect(call_tool, upper_slot, 0, flask, flask_pins['BlendPoses_0'])
    await call_tool(BLUEPRINT_TOOLS + 'SetPinValue', pin=_pin(flask, flask_pins['BlendWeights_0'], 'EGPD_Input'), value='1.0')
    return flask, guard_graph


async def _insert_flask_chain_slot(call_tool, graph):
    # Replaces its own nodes on a second run.
    authoring = unreal.BFAnimationAuthoringLibrary
    anim_graph = unreal.load_object(None, graph['refPath'])

    async def nodes(class_name):
        return [n for n in await call_tool(BLUEPRINT_TOOLS + 'FindNodes', graph=graph) if class_name in n['refPath']]

    async def linked(node, direction, index=0):
        info = (await call_tool(BLUEPRINT_TOOLS + 'GetNodeInfos', nodes=[_node_path(node)]))[0]
        pins = next(pin for pin in info[direction] if pin['pinId']['indexId'] == index)['connectedPins']
        return pins[0] if pins else None

    def anim_node(node):
        return unreal.find_object(None, node['refPath']).get_editor_property('node')

    slot = next(n for n in await nodes('AnimGraphNode_Slot') if str(anim_node(n).get_editor_property('slot_name')) == UPPER_BODY_SLOT)
    target = await linked(slot, 'outputPins')
    if 'AnimGraphNode_BlendListByBool' in target['node']['refPath']:
        old = target['node']
        old_slot, old_getter = await linked(old, 'inputPins', 0), await linked(old, 'inputPins', 4)
        remove = [(await linked(old_slot['node'], 'inputPins'))['node'], old_slot['node'], old_getter['node'], old]
        target = await linked(old, 'outputPins')
        if 'AnimGraphNode_DeadBlending' in target['node']['refPath']:
            remove.append(target['node'])
            target = await linked(target['node'], 'outputPins')
        for node in remove:
            await call_tool(BLUEPRINT_TOOLS + 'DeleteNode', node=_node_path(node))
    else:
        await call_tool(BLUEPRINT_TOOLS + 'DisconnectPins', outputPin=_pin(slot, 0, 'EGPD_Output'), inputPin=target)

    save = next(unreal.find_object(None, n['refPath']) for n in await nodes('AnimGraphNode_SaveCachedPose')
                if str(unreal.find_object(None, n['refPath']).get_editor_property('cache_name')) == UPPER_BODY_CACHE)
    source = {'refPath': authoring.add_use_cached_pose(anim_graph, save, unreal.Vector2D(650.0, 450.0)).get_path_name()}
    chain_slot = _create_anim_node(graph, unreal.AnimGraphNode_Slot, 850, 450)
    await _set_node(call_tool, chain_slot, {'Node': {'SlotName': UPPER_BODY_CHAIN_SLOT, 'bAlwaysUpdateSourcePose': True}})
    await _connect(call_tool, source, 0, chain_slot, 0)
    motion = _create_anim_node(graph, unreal.AnimGraphNode_BlendListByBool, 950, 300)
    await _set_node(call_tool, motion, {'Node': {'TransitionType': 'Inertialization'}})
    found = await call_tool(BLUEPRINT_TOOLS + 'FindNodeReferences', graph=graph, query=FLASK_CHAIN_VARIABLE)
    reference = next(f['reference'] for f in found if f['reference'] == 'self.' + FLASK_CHAIN_VARIABLE)
    chaining = await call_tool(BLUEPRINT_TOOLS + 'CreateNode', graph=graph, reference=reference, pos={'x': 700, 'y': 600})
    await _connect(call_tool, chain_slot, 0, motion, 0)
    await _connect(call_tool, slot, 0, motion, 1)
    for blend_time_pin in (2, 3):
        await call_tool(BLUEPRINT_TOOLS + 'SetPinValue', pin=_pin(motion, blend_time_pin, 'EGPD_Input'), value=str(FLASK_CHAIN_BLEND_SECONDS))
    await _connect(call_tool, chaining, 0, motion, 4)
    dead_blending = _create_anim_node(graph, unreal.AnimGraphNode_DeadBlending, 1000, 450)
    await _connect(call_tool, motion, 0, dead_blending, 0)
    await call_tool(BLUEPRINT_TOOLS + 'ConnectPins', outputPin=_pin(dead_blending, 0, 'EGPD_Output'), inputPin=target)
    await _set_node(call_tool, target['node'], {'Node': {'bUpdateBasePoseFirst': True}})
    layer = anim_node(target['node'])
    for end in await nodes('AnimGraphNode_Inertialization'):
        await _set_node(call_tool, end, {'Node': {'bForwardRequestsThroughSkippedCachedPoseNodes': False}})
    info = (await call_tool(BLUEPRINT_TOOLS + 'GetNodeInfos', nodes=[_node_path(motion)]))[0]
    return {'transition': anim_node(motion).export_text(), 'inputs': [(pin['name'], pin.get('value'), [c['node']['refPath'].rsplit('.', 1)[-1] for c in pin['connectedPins']]) for pin in info['inputPins']],
            'output': target['node']['refPath'].rsplit('.', 1)[-1], 'layer': layer.export_text()[:600]}


async def insert_flask_chain_slot(call_tool):
    blueprint = unreal.load_asset(CLIP_FOLDER + '/' + ANIM_BLUEPRINT)
    report = await _insert_flask_chain_slot(call_tool, {'refPath': blueprint.get_path_name() + ':AnimGraph'})
    report['compiled'] = await call_tool(BLUEPRINT_TOOLS + 'CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()}, bWarningsAsErrors=True)
    report['saved'] = unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    return report


async def _insert_turn_in_place(call_tool, graph):
    # Replaces its own nodes on a second run.
    authoring = unreal.BFAnimationAuthoringLibrary

    async def source(node, index):
        info = (await call_tool(BLUEPRINT_TOOLS + 'GetNodeInfos', nodes=[_node_path(node)]))[0]
        pins = next(pin for pin in info['inputPins'] if pin['pinId']['indexId'] == index)['connectedPins']
        return pins[0] if pins else None

    strafe = None
    for node in await call_tool(BLUEPRINT_TOOLS + 'FindNodes', graph=graph):
        if 'AnimGraphNode_BlendListByBool' in node['refPath']:
            free = await source(node, 1)
            if free and 'AnimGraphNode_StateMachine' in free['node']['refPath']:
                strafe = node
    if not strafe:
        raise RuntimeError('found no blend of the locked-on and the free movement')
    standing = await source(strafe, 0)
    if 'AnimGraphNode_TwoWayBlend' in standing['node']['refPath']:
        old = standing['node']
        pins = await _input_pins(call_tool, old)
        standing = await source(old, pins['A'])
        for node in ((await source(old, pins['B']))['node'], (await source(old, pins['Alpha']))['node'], old):
            await call_tool(BLUEPRINT_TOOLS + 'DeleteNode', node=_node_path(node))
    else:
        await call_tool(BLUEPRINT_TOOLS + 'DisconnectPins', outputPin=standing, inputPin=_pin(strafe, 0, 'EGPD_Input'))

    turn = _create_anim_node(graph, unreal.AnimGraphNode_SequenceEvaluator, -650, 750)
    await _set_node(call_tool, turn, {'Node': {'Sequence': _clip(TURN_IN_PLACE_CLIPS['QuarterTurnLeft'][0]), 'bTeleportToExplicitTime': False, 'bShouldLoop': False}})
    evaluator = unreal.find_object(None, turn['refPath'])
    for name in ('Sequence', 'ExplicitTime'):
        if not authoring.set_node_property_always_dynamic(evaluator, name, True):
            raise RuntimeError('could not make %s always dynamic' % name)
    if not authoring.bind_node_function(evaluator, unreal.BFAnimNodeFunction.UPDATE, TURN_IN_PLACE_UPDATE):
        raise RuntimeError('could not bind ' + TURN_IN_PLACE_UPDATE)
    blend = _create_anim_node(graph, unreal.AnimGraphNode_TwoWayBlend, -350, 650)
    found = await call_tool(BLUEPRINT_TOOLS + 'FindNodeReferences', graph=graph, query=TURN_IN_PLACE_WEIGHT)
    reference = next(f['reference'] for f in found if f['reference'] == 'self.' + TURN_IN_PLACE_WEIGHT)
    weight = await call_tool(BLUEPRINT_TOOLS + 'CreateNode', graph=graph, reference=reference, pos={'x': -650, 'y': 950})
    pins = await _input_pins(call_tool, blend)
    await call_tool(BLUEPRINT_TOOLS + 'ConnectPins', outputPin=standing, inputPin=_pin(blend, pins['A'], 'EGPD_Input'))
    await _connect(call_tool, turn, 0, blend, pins['B'])
    await _connect(call_tool, weight, 0, blend, pins['Alpha'])
    await _connect(call_tool, blend, 0, strafe, 0)
    info = [(await call_tool(BLUEPRINT_TOOLS + 'GetNodeInfos', nodes=[_node_path(node)]))[0] for node in (blend, strafe)]
    return {'evaluator': evaluator.get_editor_property('node').export_text(),
            'inputs': [[(pin['name'], [c['node']['refPath'].rsplit('.', 1)[-1] for c in pin['connectedPins']]) for pin in node['inputPins']] for node in info]}


async def insert_turn_in_place(call_tool):
    blueprint = unreal.load_asset(CLIP_FOLDER + '/' + ANIM_BLUEPRINT)
    report = await _insert_turn_in_place(call_tool, {'refPath': blueprint.get_path_name() + ':AnimGraph'})
    report['compiled'] = await call_tool(BLUEPRINT_TOOLS + 'CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()}, bWarningsAsErrors=True)
    report['saved'] = unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    return report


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
    # Orientation Warping moves only the root in component space. Bones that Stride Warping already put in component space stay
    # behind, so the pose goes through local space in between.
    stride_to_local = _create_anim_node(graph, unreal.AnimGraphNode_ComponentToLocalSpace, -870, 220)
    stride_to_component = _create_anim_node(graph, unreal.AnimGraphNode_LocalToComponentSpace, -870, 300)
    await _connect(call_tool, stride, 0, stride_to_local, 0)
    await _connect(call_tool, stride_to_local, 0, stride_to_component, 0)
    await _connect(call_tool, stride_to_component, 0, orientation, 0)
    await _connect(call_tool, warp_angle, 0, orientation, ORIENTATION_ANGLE_PIN)
    await _connect(call_tool, orientation, 0, to_local, 0)

    strafe = await _create(call_tool, graph, 'Animation|Blends|BlendPosesbybool', -250, 0)
    is_strafing = await _create(call_tool, graph, 'Variables|Locomotion|GetIsStrafing', -450, 500)
    slot = await _create(call_tool, graph, "Animation|Montage|Slot'DefaultSlot'", 1300, 0)
    # A full body montage (guard hit) holds the slot at weight 1. Without this the layer under it stops updating, and the Guard
    # state machine restarts from Down when the montage blends out, replaying Guard_Begin under a raised guard.
    await _set_node(call_tool, slot, {'Node': {'bAlwaysUpdateSourcePose': True}})
    inertialization_types = await call_tool(BLUEPRINT_TOOLS + 'FindNodeTypes', graph=graph, typeIdFilter='Inertialization')
    inertialization = await _create(call_tool, graph, next(t for t in inertialization_types if t.startswith('Animation|') and t.endswith('Inertialization')), 1500, 0)
    await _connect(call_tool, to_local, 0, strafe, 0)
    await _connect(call_tool, machine, 0, strafe, 1)
    await _connect(call_tool, is_strafing, 0, strafe, 4)
    layered, guard_graph = await _build_upper_body_layer(call_tool, blueprint, graph, strafe)
    await _connect(call_tool, layered, 0, slot, 0)
    await _connect(call_tool, slot, 0, inertialization, 0)
    await _connect(call_tool, inertialization, 0, root, 0)
    await _insert_flask_chain_slot(call_tool, graph)
    await _insert_turn_in_place(call_tool, graph)
    for blend_time_pin in (2, 3):
        await call_tool(BLUEPRINT_TOOLS + 'SetPinValue', pin=_pin(strafe, blend_time_pin, 'EGPD_Input'), value=str(STRAFE_BLEND_SECONDS))

    compiled = await call_tool(BLUEPRINT_TOOLS + 'CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()}, bWarningsAsErrors=True)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    return {
        'compiled': compiled,
        'saved': saved,
        'state_machine': list(unreal.BFAnimationAuthoringLibrary.describe_state_machine(machine_graph)),
        'guard_state_machine': list(unreal.BFAnimationAuthoringLibrary.describe_state_machine(guard_graph)),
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
