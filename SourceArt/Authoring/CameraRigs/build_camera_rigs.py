# Rebuilds the player camera asset and its rigs with UBFCameraAuthoringLibrary.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/CameraRigs/build_camera_rigs.py', encoding='utf-8').read())
#   await build_camera_rigs(call_tool)
import json

import unreal

CAMERA_FOLDER = '/Game/_BossFight/Player/Camera'
CAMERA_SETTINGS = '/Game/_BossFight/Player/Data/DA_Camera'
LOCK_ON_TARGETS = 'LockOnTargets'
NODE = '/Script/GameplayCameras.'
BF_NODE = '/Script/BossFight.'

FIELD_OF_VIEW = 90.0
FREE_BOOM_OFFSET = {'x': -400.0, 'y': 0.0, 'z': 60.0}
LOCK_ON_BOOM_OFFSET = {'x': -550.0, 'y': 0.0, 'z': 120.0}
LOCK_ON_IDEAL_FRAMING = {'x': 0.5, 'y': 0.45}
LOCK_ON_DEAD_ZONE = {'Left': 0.02, 'Top': 0.02, 'Right': 0.02, 'Bottom': 0.02}
LOCK_ON_REFRAME_DAMPING = 3.0
LOCK_ON_REENGAGE_SECONDS = 0.1
LOCK_ON_LIMIT = {
    'FollowFraction': 0.6,
    'MaxPitchDegrees': 45.0,
    'MinPlayerVisibleFraction': 0.65,
    'YawDampingFactor': LOCK_ON_REFRAME_DAMPING,
    'MaxYawDegreesPerSecond': 0.0,
    'YawReengageSeconds': 0.0,
}
ENTER_BLEND_SECONDS = 0.6

NODE_TREE_GRAPH = 'NodeTree'
TRANSITIONS_GRAPH = 'Transitions'
GRAPH_COLUMN_WIDTH = 400
GRAPH_ROW_HEIGHT = 250

Lib = unreal.BFCameraAuthoringLibrary


def _recreate(name, asset_class, factory):
    path = CAMERA_FOLDER + '/' + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        if not unreal.EditorAssetLibrary.delete_asset(path):
            raise RuntimeError('could not delete ' + path)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    asset = tools.create_asset(name, CAMERA_FOLDER, asset_class, factory)
    if not asset:
        raise RuntimeError('could not create ' + path)
    return asset


def _node(outer, class_name, array_property='None', module=NODE):
    node = Lib.new_instanced_object(outer, module + class_name, array_property)
    if not node:
        raise RuntimeError('could not create ' + class_name)
    return node


def _place(obj, graph, column, row):
    if not Lib.set_graph_node_position(obj, graph, column * GRAPH_COLUMN_WIDTH, int(row * GRAPH_ROW_HEIGHT)):
        raise RuntimeError('could not place ' + obj.get_name())


async def _set(call_tool, obj, values):
    await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': obj.get_path_name()}, values=json.dumps(values))


async def _build_rig(call_tool, name, boom_offset, with_framing):
    rig = _recreate(name, unreal.CameraRigAsset, unreal.CameraRigAssetFactory())
    root = _node(rig, 'ArrayCameraNode')
    Lib.set_object_reference(rig, 'RootNode', root)

    fov = _node(root, 'FieldOfViewCameraNode', 'Children')
    attach = _node(root, 'AttachToPlayerPawnCameraNode', 'Children')
    boom = _node(root, 'BoomArmCameraNode', 'Children')
    collision = _node(root, 'CollisionPushCameraNode', 'Children')
    children = [fov, attach, boom, collision]
    await _set(call_tool, fov, {'FieldOfView': {'Value': FIELD_OF_VIEW}})
    await _set(call_tool, boom, {'BoomOffset': {'Value': boom_offset}})

    getter = None
    if with_framing:
        framing = _node(root, 'PanningFramingCameraNode', 'Children')
        children.append(framing)
        await _set(call_tool, framing, {
            'IdealFramingLocation': {'Value': LOCK_ON_IDEAL_FRAMING},
            'DeadZone': {'Value': LOCK_ON_DEAD_ZONE},
            'ReframeDampingFactor': {'Value': LOCK_ON_REFRAME_DAMPING},
            'ReengageTime': {'Value': LOCK_ON_REENGAGE_SECONDS},
        })
        getter = Lib.add_struct_array_data_parameter(rig, LOCK_ON_TARGETS, framing, 'TargetInfos', '/Script/GameplayCameras.CameraActorTargetInfo')
        if not getter:
            raise RuntimeError('could not add ' + LOCK_ON_TARGETS)
        limit = _node(root, 'BFLockOnLimitCameraNode', 'Children', BF_NODE)
        children.append(limit)
        await _set(call_tool, limit, LOCK_ON_LIMIT)
        getter_row = len(children) - 2

    _place(rig, NODE_TREE_GRAPH, 0, 0)
    _place(root, NODE_TREE_GRAPH, 1, 0)
    for row, child in enumerate(children):
        _place(child, NODE_TREE_GRAPH, 2, row)
    if getter:
        _place(getter, NODE_TREE_GRAPH, 1, getter_row)

    transition = _node(rig, 'CameraRigTransition', 'EnterTransitions')
    blend = _node(transition, 'SmoothBlendCameraNode')
    Lib.set_object_reference(transition, 'Blend', blend)
    await _set(call_tool, blend, {'BlendTime': {'Value': ENTER_BLEND_SECONDS}})
    _place(rig, TRANSITIONS_GRAPH, 0, 0)
    _place(transition, TRANSITIONS_GRAPH, 1, 0)
    _place(blend, TRANSITIONS_GRAPH, 2, 0)

    Lib.build_camera_object(rig)
    return rig


async def build_camera_rigs(call_tool):
    settings = unreal.load_asset(CAMERA_SETTINGS) if unreal.EditorAssetLibrary.does_asset_exist(CAMERA_SETTINGS) else None
    if settings:
        await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': settings.get_path_name()}, values=json.dumps({'CameraAsset': None}))

    free_rig = await _build_rig(call_tool, 'CR_Free', FREE_BOOM_OFFSET, False)
    lock_on_rig = await _build_rig(call_tool, 'CR_LockOn', LOCK_ON_BOOM_OFFSET, True)

    camera = _recreate('CA_Player', unreal.CameraAsset, unreal.CameraAssetFactory())
    director = Lib.new_instanced_object(camera, '/Script/BossFight.BFCameraDirector', 'None')
    Lib.set_object_reference(camera, 'CameraDirector', director)
    await _set(call_tool, director, {
        'FreeRig': {'refPath': free_rig.get_path_name()},
        'LockOnRig': {'refPath': lock_on_rig.get_path_name()},
        'LockOnTargetsParameterName': LOCK_ON_TARGETS,
    })
    Lib.build_camera_object(camera)

    if settings:
        await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': settings.get_path_name()}, values=json.dumps({'CameraAsset': {'refPath': camera.get_path_name()}}))

    saved = [unreal.EditorAssetLibrary.save_loaded_asset(asset, False) for asset in (free_rig, lock_on_rig, camera)]
    if settings:
        saved.append(unreal.EditorAssetLibrary.save_loaded_asset(settings, False))
    return {
        'saved': saved,
        'lock_on_parameter': Lib.has_parameter_definition(lock_on_rig, LOCK_ON_TARGETS),
        'director': director.get_path_name(),
    }
