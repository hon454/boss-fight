# Rebuilds the player camera asset and its rigs with UBFCameraAuthoringLibrary.
# Run in the editor with Tools\Editor.ps1 python:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())+'SourceArt/Authoring/CameraRigs/build_camera_rigs.py', encoding='utf-8').read())
#   await build_camera_rigs(call_tool)
# build_camera_rigs deletes the rigs and builds them again. To see first whether the assets still match this script, run
#   await compare_camera_rigs(call_tool)
# It builds the same objects in the transient package, compares every property and changes no asset.
import json
import os
import re

import unreal

CAMERA_FOLDER = '/Game/_BossFight/Player/Camera'
CAMERA_SETTINGS = '/Game/_BossFight/Player/Data/DA_Camera'
LOCK_ON_TARGETS = 'LockOnTargets'
NODE = '/Script/GameplayCameras.'
BF_NODE = '/Script/BossFight.'

# 2026-12-28: the closer camera that the user chose on 2026-12-15 (Q-119). It was 90 degrees with the lock-on boom at (-550, 0, 120), the
# framing at 0.45 and no damping. BFCameraViews.cpp keeps those values to show them again.
FIELD_OF_VIEW = 63.0
# How the camera follows the player's place. At a steady speed it stays 2 * speed / factor behind.
POSITION_DAMPING = 10.0
FREE_BOOM_OFFSET = {'x': -400.0, 'y': 0.0, 'z': 60.0}
LOCK_ON_BOOM_OFFSET = {'x': -480.0, 'y': 0.0, 'z': 80.0}
LOCK_ON_IDEAL_FRAMING = {'x': 0.5, 'y': 0.38}
LOCK_ON_DEAD_ZONE = {'Left': 0.02, 'Top': 0.02, 'Right': 0.02, 'Bottom': 0.02}
LOCK_ON_REFRAME_DAMPING = 15.0
LOCK_ON_REENGAGE_SECONDS = 0.1
LOCK_ON_LIMIT = {
    'FollowFraction': 0.6,
    'MaxPitchDegrees': 45.0,
    'MinPlayerVisibleFraction': 0.65,
    'YawDampingFactor': 3.0,
    'YawDampingFactorFar': 15.0,
    'MaxYawDegreesPerSecond': 180.0,
    'MaxYawDegreesPerSecondClose': 0.0,
    'YawReengageSeconds': 0.0,
    # A dragon that rears or flies strikes from above the picture (Q-122). The camera then swings down around the player and looks up further
    # with as much of the player on screen. The chest of a standing dragon is at 540 to 570, that of a rearing one at 960.
    'RaisedPointStartHeight': 800.0,
    'RaisedPointFullHeight': 950.0,
    'RaisedFollowFraction': 1.0,
    'RaisedMinPlayerVisibleFraction': 0.65,
    'RaisedMaxCameraElevationDegrees': 6.0,
    'RaisedDampingFactor': 2.0,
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
    asset = tools.create_asset(name, CAMERA_FOLDER, asset_class, factory())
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


async def _build_rig(call_tool, rig, boom_offset, with_framing):
    root = _node(rig, 'ArrayCameraNode')
    Lib.set_object_reference(rig, 'RootNode', root)

    fov = _node(root, 'FieldOfViewCameraNode', 'Children')
    attach = _node(root, 'AttachToPlayerPawnCameraNode', 'Children')
    # Before the boom, so a turn of the view does not change the distance.
    damping = _node(root, 'DampenPositionCameraNode', 'Children')
    boom = _node(root, 'BoomArmCameraNode', 'Children')
    collision = _node(root, 'CollisionPushCameraNode', 'Children')
    children = [fov, attach, damping, boom, collision]
    await _set(call_tool, fov, {'FieldOfView': {'Value': FIELD_OF_VIEW}})
    await _set(call_tool, damping, {
        'ForwardDampingFactor': {'Value': POSITION_DAMPING},
        'LateralDampingFactor': {'Value': POSITION_DAMPING},
        'VerticalDampingFactor': {'Value': POSITION_DAMPING},
        'DampenSpace': 'World',
    })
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


async def _build_camera(call_tool, camera, free_rig, lock_on_rig):
    director = Lib.new_instanced_object(camera, '/Script/BossFight.BFCameraDirector', 'None')
    Lib.set_object_reference(camera, 'CameraDirector', director)
    await _set(call_tool, director, {
        'FreeRig': {'refPath': free_rig.get_path_name()},
        'LockOnRig': {'refPath': lock_on_rig.get_path_name()},
        'LockOnTargetsParameterName': LOCK_ON_TARGETS,
    })
    Lib.build_camera_object(camera)
    return director


async def _build_all(call_tool, make):
    free_rig = make('CR_Free', unreal.CameraRigAsset, unreal.CameraRigAssetFactory)
    await _build_rig(call_tool, free_rig, FREE_BOOM_OFFSET, False)
    lock_on_rig = make('CR_LockOn', unreal.CameraRigAsset, unreal.CameraRigAssetFactory)
    await _build_rig(call_tool, lock_on_rig, LOCK_ON_BOOM_OFFSET, True)
    camera = make('CA_Player', unreal.CameraAsset, unreal.CameraAssetFactory)
    director = await _build_camera(call_tool, camera, free_rig, lock_on_rig)
    return free_rig, lock_on_rig, camera, director


async def build_camera_rigs(call_tool):
    settings = unreal.load_asset(CAMERA_SETTINGS) if unreal.EditorAssetLibrary.does_asset_exist(CAMERA_SETTINGS) else None
    if settings:
        await call_tool('EditorToolset.ObjectToolset.SetProperties', instance={'refPath': settings.get_path_name()}, values=json.dumps({'CameraAsset': None}))

    free_rig, lock_on_rig, camera, director = await _build_all(call_tool, _recreate)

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


def _export_text(obj, file_name):
    folder = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'context/out/build_camera_rigs'
    os.makedirs(folder, exist_ok=True)
    task = unreal.AssetExportTask()
    task.object = obj
    task.filename = folder + '/' + file_name
    task.exporter = unreal.ObjectExporterT3D()
    task.automated = True
    task.prompt = False
    task.replace_identical = True
    if not unreal.Exporter.run_asset_export_task(task):
        raise RuntimeError('could not export ' + obj.get_path_name())
    with open(task.filename, 'rb') as file:
        data = file.read()
    return data.decode('utf-16' if data[:2] in (b'\xff\xfe', b'\xfe\xff') else 'utf-8-sig')


def _number_by_appearance(text, pattern, label):
    seen = {}
    return re.sub(pattern, lambda match: '%s#%d' % (label, seen.setdefault(match.group(0), len(seen))), text)


def _read_properties(text):
    # Identifiers that every build makes anew are numbered by appearance, so equal references stay equal.
    text = _number_by_appearance(text, r'\b[0-9A-F]{32}\b', 'Guid')
    text = _number_by_appearance(text, r'(?<=DataID=\(Value=)\d+', 'DataID')
    text = _number_by_appearance(text, r'\bPropertyBag_[0-9a-f]+', 'PropertyBag')
    properties = {}
    stack = []
    for line in text.splitlines():
        line = line.strip()
        begin = re.match(r'Begin Object (?:Class=(\S+) )?Name="([^"]+)"', line)
        if begin:
            stack.append(begin.group(2))
            if begin.group(1):
                properties['.'.join(stack)] = begin.group(1)
        elif line == 'End Object':
            stack.pop()
        elif line:
            name, _, value = line.partition('=')
            properties['.'.join(stack + [name])] = value
    return properties


async def compare_camera_rigs(call_tool):
    built = {}

    def make(name, asset_class, _factory):
        built[name] = unreal.new_object(asset_class)
        return built[name]

    await _build_all(call_tool, make)

    differences = []
    for name in built:
        path = CAMERA_FOLDER + '/' + name
        asset = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
        if not asset:
            differences.append({'property': name, 'asset': 'missing', 'script': 'present'})
            continue
        # The export writes a full path between packages and a bare name inside one. Both become the asset name.
        asset_text = _export_text(asset, name + '_asset.txt')
        script_text = _export_text(built[name], name + '_script.txt')
        for other, obj in built.items():
            asset_text = asset_text.replace("'%s/%s.%s'" % (CAMERA_FOLDER, other, other), "'%s'" % other)
            script_text = re.sub(r'(?<![A-Za-z0-9])%s(?![0-9])' % re.escape(obj.get_name()), other, script_text)
        in_asset = _read_properties(asset_text)
        in_script = _read_properties(script_text)
        for key in sorted(in_asset.keys() | in_script.keys()):
            if in_asset.get(key) != in_script.get(key):
                differences.append({'property': key, 'asset': in_asset.get(key, 'class default'), 'script': in_script.get(key, 'class default')})

    settings = unreal.load_asset(CAMERA_SETTINGS) if unreal.EditorAssetLibrary.does_asset_exist(CAMERA_SETTINGS) else None
    if settings:
        camera = settings.get_editor_property('CameraAsset')
        camera_path = camera.get_path_name() if camera else 'None'
        expected = CAMERA_FOLDER + '/CA_Player.CA_Player'
        if camera_path != expected:
            differences.append({'property': 'DA_Camera.CameraAsset', 'asset': camera_path, 'script': expected})
    return {'match': not differences, 'differences': differences}
