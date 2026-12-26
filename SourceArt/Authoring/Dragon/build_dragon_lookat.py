# Builds the look-at trial of the 2026-12-10 night (S4): a Control Rig that aims the neck chain and the head,
# and the Control Rig node between the montage slot and the output pose of ABP_Dragon.
# Between attacks (spec Q-093) the neck bones turn only sideways from the clip's pose and the neck goes up at its root. The head aims in both ways.
# The decisions (limits, speeds, shares, what happens behind) live in UBFBossAnimInstance and its settings asset.
# Run in the editor with Tools\Editor.ps1 python from the workspace that should own the result:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon/build_dragon_lookat.py', encoding='utf-8').read())
#   result = build_lookat_control_rig()
#   result = await insert_lookat_node(call_tool)
#   result = await build_watch_settings(call_tool)
# build_watch_settings makes the values of the look between attacks (spec Q-093) and puts them in the WatchSettings slot of ABP_Dragon.
# Saves only the assets it builds, by path. Re-running rebuilds the rig graph and the node.
# A rerun puts the new node in the place of the old one. The nodes of build_dragon_eyelids.py and build_dragon_hit_reaction.py stay.
import json

import unreal

DRAGON_FOLDER = '/Game/_BossFight/Dragon'
CONTROL_RIG = 'CR_Dragon_LookAt'
ANIM_BLUEPRINT = DRAGON_FOLDER + '/ABP_Dragon'
SKELETON = '/Game/Fab/UltimateDragonBoss/Meshes/SK_Dragon_Skeleton'
MESH = '/Game/Fab/UltimateDragonBoss/Meshes/SK_Dragon'
# Root to tip. Each bone aims the head's forward direction at the target with its own weight.
CHAIN = ['Neck_01', 'Neck_02', 'Neck_03', 'Head']
WEIGHT_VARIABLES = ['W0', 'W1', 'W2', 'W3']
# Each neck bone's part of the yaw from the clip's head to the target, and the degrees the neck goes up at its root.
SIDEWAYS_VARIABLES = ['S0', 'S1', 'S2']
LIFT_VARIABLE = 'Lift'
# The anim instance values each rig variable reads. The blend in and out (LookAtAlpha) drives the node's own Alpha pin:
# a rig variable named Alpha would clash with that pin by name.
PIN_SOURCES = {'Target': 'LookAtTarget', 'W0': 'LookAtChainWeight0', 'W1': 'LookAtChainWeight1', 'W2': 'LookAtChainWeight2', 'W3': 'LookAtChainWeight3',
               'S0': 'LookAtSidewaysTurn0', 'S1': 'LookAtSidewaysTurn1', 'S2': 'LookAtSidewaysTurn2', LIFT_VARIABLE: 'LookAtNeckLift'}
NODE_ALPHA_SOURCE = 'LookAtAlpha'
BLUEPRINT_TOOLS = 'BlueprintToolsets.BlueprintToolset.'
VECTOR = '/Script/CoreUObject.Vector'
MATH = '/Script/RigVM.RigVMFunction_Math'


def _vector_text(v):
    return '(X=%.6f,Y=%.6f,Z=%.6f)' % (v.x, v.y, v.z)


def _control_rig():
    path = DRAGON_FOLDER + '/' + CONTROL_RIG
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    rig = unreal.ControlRigBlueprintFactory.create_new_control_rig_asset(desired_package_path=path)
    if not rig:
        raise RuntimeError('could not create ' + path)
    return rig


def _head_forward_axes(hierarchy):
    """Head forward = from Head to the midpoint of the nostrils, in the reference pose, in each chain bone's space."""
    def key(name):
        return unreal.RigElementKey(type=unreal.RigElementType.BONE, name=name)

    head = hierarchy.get_global_transform(key('Head'), True).translation
    nose_l = hierarchy.get_global_transform(key('Nose_l'), True).translation
    nose_r = hierarchy.get_global_transform(key('Nose_r'), True).translation
    forward = ((nose_l + nose_r) * 0.5 - head).normal()
    axes = {}
    for bone in CHAIN:
        rotation = hierarchy.get_global_transform(key(bone), True).rotation
        axes[bone] = rotation.unrotate_vector(forward).normal()
    return forward, axes


def _add_neck_nodes(controller, head_forward, x):
    """Turns the neck sideways and lifts it at its root. Returns the pin to run next, and the x after the nodes."""
    def unit(name, struct, y, links=(), **defaults):
        controller.add_unit_node_from_struct_path(struct, 'Execute', unreal.Vector2D(x, y), name)
        for pin, value in defaults.items():
            if not controller.set_pin_default_value(name + '.' + pin.replace('__', '.'), value, True):
                raise RuntimeError('no value for %s.%s' % (name, pin))
        for source, pin in links:
            if not controller.add_link(source, name + '.' + pin):
                raise RuntimeError('no link from %s to %s.%s' % (source, name, pin))

    def bone_transform(name, bone, y):
        unit(name, '/Script/ControlRig.RigUnit_GetTransform', y, Item__Type='Bone', Item__Name=bone)

    level = _vector_text(unreal.Vector(1.0, 1.0, 0.0))
    # Read before any bone moves: the clip's own head and neck.
    bone_transform('ClipHead', CHAIN[-1], 700)
    bone_transform('ClipRoot', CHAIN[0], 900)
    x += 300
    unit('ClipForward', MATH + 'QuaternionRotateVector', 700, [('ClipHead.Transform.Rotation', 'Transform')], Vector=_vector_text(head_forward))
    unit('ToTarget', MATH + 'VectorSub', 500, [('TargetVar.Value', 'A'), ('ClipHead.Transform.Translation', 'B')])
    unit('AlongNeck', MATH + 'VectorSub', 900, [('ClipHead.Transform.Translation', 'A'), ('ClipRoot.Transform.Translation', 'B')])
    x += 300
    unit('ClipForwardLevel', MATH + 'VectorMul', 700, [('ClipForward.Result', 'A')], B=level)
    unit('ToTargetLevel', MATH + 'VectorMul', 500, [('ToTarget.Result', 'A')], B=level)
    unit('LiftAxis', MATH + 'VectorCross', 900, [('AlongNeck.Result', 'A')], B=_vector_text(unreal.Vector(0.0, 0.0, 1.0)))
    controller.add_variable_node(LIFT_VARIABLE, 'float', None, True, '', unreal.Vector2D(x - 200, 1100), 'LiftVar')
    unit('LiftRadians', MATH + 'FloatRad', 1100, [('LiftVar.Value', 'Value')])
    x += 300
    unit('WholeYaw', MATH + 'QuaternionFromTwoVectors', 600, [('ClipForwardLevel.Result', 'A'), ('ToTargetLevel.Result', 'B')])
    unit('LiftTurn', MATH + 'QuaternionFromAxisAndAngle', 900, [('LiftAxis.Result', 'Axis'), ('LiftRadians.Result', 'Angle')])
    x += 300
    previous = 'BeginExecution.ExecutePin'
    for index, bone in enumerate(CHAIN[:-1]):
        share, turn, now, turned = ('%s%d' % (name, index) for name in ('SidewaysVar', 'SidewaysTurn', 'NeckNow', 'NeckTurned'))
        controller.add_variable_node(SIDEWAYS_VARIABLES[index], 'float', None, True, '', unreal.Vector2D(x - 200, 500), share)
        unit(turn, MATH + 'QuaternionScaleV2', 500, [('WholeYaw.Result', 'Value'), (share + '.Value', 'Factor')])
        bone_transform(now, bone, 700)
        rotation = now + '.Transform.Rotation'
        if index == 0:
            unit('RootLifted', MATH + 'QuaternionMul', 900, [('LiftTurn.Result', 'A'), (rotation, 'B')])
            rotation = 'RootLifted.Result'
        x += 300
        unit(turned, MATH + 'QuaternionMul', 500, [(turn + '.Result', 'A'), (rotation, 'B')])
        x += 300
        unit('Turn_' + bone, '/Script/ControlRig.RigUnit_SetRotation', 0, [(previous, 'ExecutePin'), (turned + '.Result', 'Value')],
             Item__Type='Bone', Item__Name=bone, bPropagateToChildren='True')
        previous = 'Turn_' + bone + '.ExecutePin'
        x += 300
    return previous, x


def build_lookat_control_rig():
    rig = _control_rig()
    rig.set_preview_mesh(unreal.load_asset(MESH))
    hierarchy_controller = rig.get_hierarchy_controller()
    hierarchy = rig.hierarchy
    if not hierarchy.contains(unreal.RigElementKey(type=unreal.RigElementType.BONE, name='Head')):
        hierarchy_controller.import_bones_from_asset(SKELETON, 'None', True, False, False, False)

    existing = {str(v.name) for v in rig.get_member_variables()}
    if 'Alpha' in existing:
        rig.remove_member_variable('Alpha')
    if 'Target' not in existing:
        rig.add_member_variable('Target', VECTOR, True, False, '')
    for name in WEIGHT_VARIABLES + SIDEWAYS_VARIABLES + [LIFT_VARIABLE]:
        if name not in existing:
            rig.add_member_variable(name, 'float', True, False, '0.0')

    controller = rig.get_controller_by_name('RigVMModel')
    model = rig.get_model()
    for node in list(model.get_nodes()):
        if node.get_name() != 'BeginExecution':
            controller.remove_node_by_name(node.get_name(), False)
    if not model.find_node_by_name('BeginExecution'):
        controller.add_unit_node_from_struct_path('/Script/ControlRig.RigUnit_BeginExecution', 'Execute', unreal.Vector2D(0, 0), 'BeginExecution')

    forward, axes = _head_forward_axes(hierarchy)
    controller.add_variable_node('Target', 'FVector', None, True, '', unreal.Vector2D(0, 300), 'TargetVar')
    previous, aims_x = _add_neck_nodes(controller, axes[CHAIN[-1]], 300)
    for index, bone in enumerate(CHAIN):
        x = aims_x + index * 450
        weight_var = 'WeightVar%d' % index
        aim = 'Aim_' + bone
        controller.add_variable_node(WEIGHT_VARIABLES[index], 'float', None, True, '', unreal.Vector2D(x - 200, 500), weight_var)
        controller.add_unit_node_from_struct_path('/Script/ControlRig.RigUnit_AimItem', 'Execute', unreal.Vector2D(x, 0), aim)
        controller.set_pin_default_value(aim + '.Item.Type', 'Bone', False)
        controller.set_pin_default_value(aim + '.Item.Name', bone, False)
        controller.set_pin_default_value(aim + '.Primary.Axis', _vector_text(axes[bone]), True)
        controller.set_pin_default_value(aim + '.Primary.Kind', 'Location', False)
        controller.set_pin_default_value(aim + '.Primary.Weight', '1.0', False)
        controller.set_pin_default_value(aim + '.Secondary.Weight', '0.0', False)
        controller.add_link(previous, aim + '.ExecutePin')
        controller.add_link('TargetVar.Value', aim + '.Primary.Target')
        controller.add_link(weight_var + '.Value', aim + '.Weight')
        previous = aim + '.ExecutePin'

    unreal.BlueprintEditorLibrary.compile_blueprint(rig)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(rig, False)
    return {
        'status': str(rig.status),
        'saved': saved,
        'head_forward_component': _vector_text(forward),
        'axes': {bone: _vector_text(axis) for bone, axis in axes.items()},
        'links': len(model.get_links()),
    }


# Trial settings for the 2026-12-10 night: each variant differs from the base on one axis only. Not a decision.
TRIAL_FOLDER = DRAGON_FOLDER + '/Trial/LookAt'
TRIAL_BASE = {
    'yaw_limit': 70.0, 'pitch_up_limit': 25.0, 'pitch_down_limit': 35.0, 'beyond': 'HOLD_AT_LIMIT',
    'follow_speed': 120.0, 'alpha_blend': 0.3, 'pivot': 'Head', 'target_offset': (0.0, 0.0, 60.0), 'aim_distance': 3000.0,
    'shares': [0.15, 0.25, 0.25, 0.35],
}
TRIAL_VARIANTS = {
    'Base': {},
    'ShareHead': {'shares': [0.05, 0.1, 0.15, 0.7]},
    'ShareNeck': {'shares': [0.35, 0.3, 0.2, 0.15]},
    'Yaw45': {'yaw_limit': 45.0},
    'Yaw100': {'yaw_limit': 100.0},
    'Speed60': {'follow_speed': 60.0},
    'Speed360': {'follow_speed': 360.0},
    'Return': {'beyond': 'RETURN_FORWARD'},
}


# The look between attacks (spec Q-093). PIVOT, SHARES and AIM_DISTANCE are the fireball's (FIRE_LOOK_AT in build_dragon_patterns_phase1.py).
# The head turns 67 degrees at most: the yaw limit by the weight.
# The 200 deg/s of max_turn is the fireball's follow speed, the fastest look-at the user has approved.
# steady, close, far: the head's turn and the breathing move the Head bone 3 m sideways. A target that close to it pulled the head from side to side.
# With these values the head comes to rest for every place around the dragon. A smaller close or steady leaves places beside the head where it does not.
# head_close, head_far: the turned head can hang over a target outside close. The yaw trembled there.
# The Head bone goes at most 513 cm sideways, standing at the yaw limit (391 walking, 459 turning in place). With 100 and 200 the yaw does not tremble
# within that reach. In the model it trembles again from about 545 cm, and with 100 and 160 it trembles within the reach. Larger values aim worse at a target 2 m ahead of the head.
WATCH_FOLDER = DRAGON_FOLDER + '/Data'
WATCH_NAME = 'DA_Dragon_LookAt_Watch'
WATCH = {
    'yaw_limit': 75.0, 'pitch_up_limit': 20.0, 'pitch_down_limit': 20.0, 'beyond': 'HOLD_AT_LIMIT',
    'follow_speed': 120.0, 'alpha_blend': 0.6, 'alpha_blend_out': 0.2, 'pivot': 'Head', 'target_offset': (0.0, 0.0, 60.0), 'aim_distance': 3000.0,
    'shares': [0.15, 0.25, 0.25, 0.35], 'weight': 0.9, 'max_turn': 200.0, 'side_switch': 10.0, 'steady': 800.0, 'close': 500.0, 'far': 900.0, 'head_close': 100.0, 'head_far': 200.0, 'neck_lift': 5.0,
}


def _settings_asset(folder, name, settings_class):
    path = folder + '/' + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', settings_class)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, settings_class, factory)


def _set_look_at(asset, values):
    limits = asset.get_editor_property('limits')
    limits.set_editor_property('yaw_limit_degrees', values['yaw_limit'])
    limits.set_editor_property('pitch_up_limit_degrees', values['pitch_up_limit'])
    limits.set_editor_property('pitch_down_limit_degrees', values['pitch_down_limit'])
    limits.set_editor_property('beyond_limit', getattr(unreal.BFBossLookAtBeyondLimit, values['beyond']))
    asset.set_editor_property('limits', limits)
    asset.set_editor_property('follow_speed_degrees_per_second', values['follow_speed'])
    asset.set_editor_property('alpha_blend_seconds', values['alpha_blend'])
    asset.set_editor_property('alpha_blend_out_seconds', values.get('alpha_blend_out', 0.0))
    asset.set_editor_property('pivot_bone', values['pivot'])
    asset.set_editor_property('target_offset', unreal.Vector(*values['target_offset']))
    asset.set_editor_property('aim_distance', values['aim_distance'])
    asset.set_editor_property('chain_shares', values['shares'])


def set_watch(asset, **overrides):
    """Writes WATCH with the overrides. Used without a save to film the drafts of the look."""
    values = dict(WATCH, **overrides)
    _set_look_at(asset, values)
    asset.set_editor_property('weight', values['weight'])
    asset.set_editor_property('max_turn_degrees_per_second', values['max_turn'])
    asset.set_editor_property('side_switch_degrees', values['side_switch'])
    asset.set_editor_property('neck_lift_degrees', values['neck_lift'])
    asset.set_editor_property('steady_forward_distance', values['steady'])
    asset.set_editor_property('close_distance', values['close'])
    asset.set_editor_property('far_distance', values['far'])
    asset.set_editor_property('head_close_distance', values['head_close'])
    asset.set_editor_property('head_far_distance', values['head_far'])


async def build_watch_settings(call_tool):
    asset = _settings_asset(WATCH_FOLDER, WATCH_NAME, unreal.BFBossWatchSettings)
    set_watch(asset)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(asset, False)
    blueprint = unreal.load_asset(ANIM_BLUEPRINT)
    unreal.get_default_object(blueprint.generated_class()).set_editor_property('watch_settings', asset)
    compiled = await call_tool(BLUEPRINT_TOOLS + 'CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()}, bWarningsAsErrors=True)
    slot = unreal.get_default_object(blueprint.generated_class()).get_editor_property('watch_settings')
    if slot != asset:
        raise RuntimeError('ABP_Dragon lost its WatchSettings: %s' % slot)
    return {'asset': asset.get_path_name(), 'saved': saved, 'compiled': compiled, 'anim_blueprint_saved': unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)}


def build_lookat_trial_settings():
    made = {}
    for variant, overrides in TRIAL_VARIANTS.items():
        values = dict(TRIAL_BASE, **overrides)
        name = 'DA_Dragon_LookAt_' + variant
        asset = _settings_asset(TRIAL_FOLDER, name, unreal.BFBossLookAtSettings)
        _set_look_at(asset, values)
        made[variant] = {'path': asset.get_path_name(), 'saved': unreal.EditorAssetLibrary.save_loaded_asset(asset, False)}
    return made


def _pin(node_ref, index, direction):
    return {'node': {'refPath': node_ref}, 'indexId': index, 'direction': direction}


async def insert_lookat_node(call_tool):
    blueprint = unreal.load_asset(ANIM_BLUEPRINT)
    graph = {'refPath': blueprint.get_path_name() + ':AnimGraph'}
    nodes = await call_tool(BLUEPRINT_TOOLS + 'FindNodes', graph=graph)
    refs = [node['refPath'] for node in nodes]
    root = next((ref for ref in refs if 'AnimGraphNode_Root' in ref), None)
    slot = next((ref for ref in refs if 'AnimGraphNode_Slot' in ref), None)
    if not root or not slot:
        raise RuntimeError('ABP_Dragon needs the slot and the output pose; run build_dragon_base.py first')

    async def info(ref):
        return (await call_tool(BLUEPRINT_TOOLS + 'GetNodeInfos', nodes=[{'refPath': ref}]))[0]

    before, after = _pin(slot, 0, 'EGPD_Output'), _pin(root, 0, 'EGPD_Input')
    old_rig = next((ref for ref in refs if 'AnimGraphNode_ControlRig' in ref), None)
    if old_rig:
        # The new node takes the old one's place: what other scripts put before and after the rig stays.
        old = await info(old_rig)
        after = (old['outputPins'][0]['connectedPins'] or [after])[0]
        for pin in old['inputPins']:
            for linked in pin['connectedPins']:
                if pin['name'] == 'Source':
                    before = linked
                elif 'K2Node_VariableGet' in linked['node']['refPath']:
                    await call_tool(BLUEPRINT_TOOLS + 'DeleteNode', node={'refPath': linked['node']['refPath']})
        await call_tool(BLUEPRINT_TOOLS + 'DeleteNode', node={'refPath': old_rig})
    elif (await info(slot))['outputPins'][0]['connectedPins']:
        await call_tool(BLUEPRINT_TOOLS + 'DisconnectPins', outputPin=before, inputPin=after)
    graph_object = unreal.find_object(None, graph['refPath'])
    rig_node = unreal.BFAnimationAuthoringLibrary.add_anim_graph_node(graph_object, unreal.AnimGraphNode_ControlRig, unreal.Vector2D(50, 0)).get_path_name()
    rig = unreal.load_asset(DRAGON_FOLDER + '/' + CONTROL_RIG)
    node_object = unreal.find_object(None, rig_node)
    anim_node = node_object.get_editor_property('node')
    anim_node.import_text('(ControlRigAssetReference=(BlueprintRigClass="%s",ControlRigAsset=None))' % rig.generated_class().get_path_name())
    node_object.set_editor_property('node', anim_node)
    shown = unreal.BFAnimationAuthoringLibrary.set_custom_property_pins_visible(node_object, list(PIN_SOURCES.keys()), True)

    infos = await call_tool(BLUEPRINT_TOOLS + 'GetNodeInfos', nodes=[{'refPath': rig_node}])
    names = [pin['name'] for pin in infos[0]['inputPins']]
    if len(names) != len(set(names)):
        raise RuntimeError('two input pins share a name: %s' % names)
    inputs = {pin['name']: pin['pinId']['indexId'] for pin in infos[0]['inputPins']}
    await call_tool(BLUEPRINT_TOOLS + 'ConnectPins', outputPin=before, inputPin=_pin(rig_node, inputs['Source'], 'EGPD_Input'))
    await call_tool(BLUEPRINT_TOOLS + 'ConnectPins', outputPin=_pin(rig_node, 0, 'EGPD_Output'), inputPin=after)

    getters = {}
    for offset, (rig_variable, source) in enumerate(list(PIN_SOURCES.items()) + [('Alpha', NODE_ALPHA_SOURCE)]):
        found = await call_tool(BLUEPRINT_TOOLS + 'FindNodeReferences', graph=graph, query=source)
        reference = next((f['reference'] for f in found if f['reference'] == 'self.' + source), None)
        if not reference:
            raise RuntimeError('no getter for ' + source)
        getter = (await call_tool(BLUEPRINT_TOOLS + 'CreateNode', graph=graph, reference=reference, pos={'x': -250, 'y': 200 + offset * 60}))['refPath']
        await call_tool(BLUEPRINT_TOOLS + 'ConnectPins', outputPin=_pin(getter, 0, 'EGPD_Output'), inputPin=_pin(rig_node, inputs[rig_variable], 'EGPD_Input'))
        getters[rig_variable] = reference

    compiled = await call_tool(BLUEPRINT_TOOLS + 'CompileBlueprint', blueprint={'refPath': blueprint.get_path_name()}, bWarningsAsErrors=True)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(blueprint, False)
    return {'shown': shown, 'inputs': sorted(inputs.keys()), 'getters': getters, 'compiled': compiled, 'saved': saved}
