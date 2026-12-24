# Builds the look-at trial of the 2026-12-10 night (S4): a Control Rig that aims the neck chain and the head,
# and the Control Rig node between the montage slot and the output pose of ABP_Dragon.
# The decisions (limits, speeds, shares, what happens behind) live in UBFBossAnimInstance and its settings asset.
# Run in the editor with Tools\Editor.ps1 python from the workspace that should own the result:
#   exec(open(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()) + 'SourceArt/Authoring/Dragon/build_dragon_lookat.py', encoding='utf-8').read())
#   result = build_lookat_control_rig()
#   result = await insert_lookat_node(call_tool)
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
# The anim instance values each rig variable reads. The blend in and out (LookAtAlpha) drives the node's own Alpha pin:
# a rig variable named Alpha would clash with that pin by name.
PIN_SOURCES = {'Target': 'LookAtTarget', 'W0': 'LookAtChainWeight0', 'W1': 'LookAtChainWeight1', 'W2': 'LookAtChainWeight2', 'W3': 'LookAtChainWeight3'}
NODE_ALPHA_SOURCE = 'LookAtAlpha'
BLUEPRINT_TOOLS = 'BlueprintToolsets.BlueprintToolset.'
VECTOR = '/Script/CoreUObject.Vector'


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
    for name in WEIGHT_VARIABLES:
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
    previous = 'BeginExecution.ExecutePin'
    for index, bone in enumerate(CHAIN):
        x = 400 + index * 450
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


def build_lookat_trial_settings():
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.BFBossLookAtSettings)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    made = {}
    for variant, overrides in TRIAL_VARIANTS.items():
        values = dict(TRIAL_BASE, **overrides)
        name = 'DA_Dragon_LookAt_' + variant
        path = TRIAL_FOLDER + '/' + name
        asset = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else tools.create_asset(name, TRIAL_FOLDER, unreal.BFBossLookAtSettings, factory)
        limits = asset.get_editor_property('limits')
        limits.set_editor_property('yaw_limit_degrees', values['yaw_limit'])
        limits.set_editor_property('pitch_up_limit_degrees', values['pitch_up_limit'])
        limits.set_editor_property('pitch_down_limit_degrees', values['pitch_down_limit'])
        limits.set_editor_property('beyond_limit', getattr(unreal.BFBossLookAtBeyondLimit, values['beyond']))
        asset.set_editor_property('limits', limits)
        asset.set_editor_property('follow_speed_degrees_per_second', values['follow_speed'])
        asset.set_editor_property('alpha_blend_seconds', values['alpha_blend'])
        asset.set_editor_property('pivot_bone', values['pivot'])
        asset.set_editor_property('target_offset', unreal.Vector(*values['target_offset']))
        asset.set_editor_property('aim_distance', values['aim_distance'])
        asset.set_editor_property('chain_shares', values['shares'])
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
